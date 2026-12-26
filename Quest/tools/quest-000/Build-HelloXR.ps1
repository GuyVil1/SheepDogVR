[CmdletBinding()]
param(
    [string]$ToolsRoot = "$(if ($env:SDW_SDK_ROOT) {$env:SDW_SDK_ROOT} else {Join-Path $env:LOCALAPPDATA SheepDogVR-SDK})\QUEST-000",
    [string]$AndroidSdk = "$env:LOCALAPPDATA\Android\Sdk",
    [string]$Jdk = "$env:ProgramFiles\Android\Android Studio\jbr",
    [string]$CMakeRoot = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake',
    [string]$Python = "$env:LOCALAPPDATA\Python\pythoncore-3.15-64\python.exe",
    [switch]$Offline
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
function Invoke-CheckedTool([string]$File, [string[]]$Arguments) {
    & $File @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$File failed ($LASTEXITCODE)" }
}
function Get-VerifiedArchive($Name, $Url, $Expected) {
    $file = Join-Path $ToolsRoot $Name
    if (!(Test-Path -LiteralPath $file)) {
        if ($Offline) { throw "Missing $file" }
        $temp = "$file.download"
        Invoke-CheckedTool curl.exe @('-fsSL','--retry','2','--max-time','360','-o',$temp,$Url)
        if ((Get-FileHash -LiteralPath $temp).Hash -ne $Expected) { throw "Invalid SHA-256 for $Name" }
        Move-Item -LiteralPath $temp -Destination $file
    }
    if ((Get-FileHash -LiteralPath $file).Hash -ne $Expected) { throw "Invalid SHA-256 for $Name" }
    return $file
}

$repo = (Resolve-Path "$PSScriptRoot\..\..").Path
$out = "$repo\build-quest-000"
$src = "$out\xr-1.1.65"
$sample = "$src\src\tests\hello_xr"
$native = "$out\arm64"
$pack = "$out\pack"
$main = "$pack\src\main"
$libs = "$main\jniLibs\arm64-v8a"
$ndk = "$AndroidSdk\ndk\27.1.12297006"
$llvm = "$ndk\toolchains\llvm\prebuilt\windows-x86_64"
$shader = "$ndk\shader-tools\windows-x86_64"
$cmake = "$CMakeRoot\CMake\bin\cmake.exe"
$ninja = "$CMakeRoot\Ninja\ninja.exe"
$gradle = "$ToolsRoot\gradle-9.3.1\bin\gradle.bat"
$buildTools = "$AndroidSdk\build-tools\36.0.0"
foreach ($path in @($cmake,$ninja,$Python,"$Jdk\bin\java.exe","$AndroidSdk\platforms\android-36\android.jar",
    "$buildTools\aapt2.exe","$ndk\build\cmake\android.toolchain.cmake","$shader\glslc.exe","$shader\spirv-val.exe")) {
    if (!(Test-Path -LiteralPath $path -PathType Leaf)) { throw "Missing $path" }
}
New-Item -ItemType Directory -Force -Path $ToolsRoot,$src,$libs,"$main\res\values","$main\assets\licenses" | Out-Null
$tar = Get-VerifiedArchive 'OpenXR-SDK-Source-1.1.65.tar.gz' 'https://codeload.github.com/KhronosGroup/OpenXR-SDK-Source/tar.gz/refs/tags/release-1.1.65' '24594e93e43c93f734c55f6f857ed3950583f087636c36e1548ca7759bdbf329'
$zip = Get-VerifiedArchive 'gradle-9.3.1-bin.zip' 'https://services.gradle.org/distributions/gradle-9.3.1-bin.zip' 'b266d5ff6b90eada6dc3b20cb090e3731302e553a27c5d3e4df1f0d76beaff06'
if (!(Test-Path -LiteralPath $gradle)) { Invoke-CheckedTool tar.exe @('-xf',$zip,'-C',$ToolsRoot) }
Invoke-CheckedTool tar.exe @('-xf',$tar,'--strip-components','1','-C',$src)

# NDK r27 removed pollAll. Patch only the disposable, pinned extraction.
$cpp = "$sample\main.cpp"
$code = [IO.File]::ReadAllText($cpp)
if ([regex]::Matches($code,'ALooper_pollAll\(').Count -ne 1) { throw 'Unexpected Khronos event loop' }
$code = $code.Replace('ALooper_pollAll(', '/* QUEST-000 NDK r27 */ ALooper_pollOnce(')
# Expose the actual selection after any debug.xr overrides and successful swapchain creation.
$marker = 'program->CreateSwapchains();'
$index = $code.IndexOf($marker,[StringComparison]::Ordinal)
if ($index -lt 0) { throw 'Unexpected Khronos session setup' }
$message = 'Log::Write(Log::Level::Info, "QUEST-000 swapchains ready, graphics=" + options->GraphicsPlugin + ", views=" + options->ViewConfiguration);'
[IO.File]::WriteAllText($cpp,$code.Insert($index + $marker.Length,"`n        $message"))
$logger = "$sample\logger.cpp"
$code = [IO.File]::ReadAllText($logger)
[IO.File]::WriteAllText($logger,$code.Replace('ALOGV("%s", out.str().c_str());','/* QUEST-000 logcat */ ALOGI("%s", out.str().c_str());'))

$vars = @{
    JAVA_HOME=$Jdk
    ANDROID_HOME=$AndroidSdk
    ANDROID_USER_HOME="$ToolsRoot\android-user"
    GRADLE_USER_HOME="$ToolsRoot\gradle-home"
    PYTHONDONTWRITEBYTECODE='1'
}
$previous = @{}
try {
    foreach ($key in $vars.Keys) {
        $previous[$key] = [Environment]::GetEnvironmentVariable($key)
        [Environment]::SetEnvironmentVariable($key,$vars[$key])
    }
    Invoke-CheckedTool $cmake @('-S',$src,'-B',$native,'-G','Ninja','-Wno-deprecated',
        "-DCMAKE_MAKE_PROGRAM=$ninja","-DCMAKE_TOOLCHAIN_FILE=$ndk\build\cmake\android.toolchain.cmake",
        "-DPython3_EXECUTABLE=$Python", "-DGLSL_COMPILER=$shader\glslc.exe",
        '-DANDROID_ABI=arm64-v8a','-DANDROID_PLATFORM=android-29','-DANDROID_STL=c++_shared',
        '-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON','-DCMAKE_BUILD_TYPE=RelWithDebInfo',
        '-DBUILD_API_LAYERS=OFF','-DBUILD_TESTS=ON','-DBUILD_LOADER=ON','-DBUILD_CONFORMANCE_TESTS=OFF',
        '-DBUILD_ALL_EXTENSIONS=ON','-DHELLOXR_DEFAULT_GRAPHICS_PLUGIN=Vulkan')
    Invoke-CheckedTool $cmake @('--build',$native,'--target','hello_xr','--parallel','5')
    foreach ($stage in 'vert','frag') {
        # The CMake target embeds SPIR-V as C words. Validate those exact words.
        $words = [IO.File]::ReadAllText("$native\src\tests\hello_xr\$stage.spv")
        $writer = [IO.BinaryWriter]::new([IO.File]::Create("$out\$stage.spv"))
        try {
            foreach ($word in [regex]::Matches($words,'0x[0-9a-fA-F]+')) {
                $writer.Write([Convert]::ToUInt32($word.Value,16))
            }
        } finally { $writer.Dispose() }
        Invoke-CheckedTool "$shader\spirv-val.exe" @('--target-env','vulkan1.0',"$out\$stage.spv")
    }

    Copy-Item "$PSScriptRoot\packaging\*" -Destination $pack
    foreach ($file in @("$native\src\tests\hello_xr\libhello_xr.so","$native\src\loader\libopenxr_loader.so",
        "$llvm\sysroot\usr\lib\aarch64-linux-android\libc++_shared.so")) {
        $library = Join-Path $libs (Split-Path $file -Leaf)
        Invoke-CheckedTool "$llvm\bin\llvm-strip.exe" @('--strip-unneeded','-o',$library,$file)
        $elf = Invoke-CheckedTool "$llvm\bin\llvm-readelf.exe" @('-h','-d','-l','--dyn-syms',$library)
        if (!($elf -match 'Machine:\s+AArch64') -or ($elf -match '^\s+LOAD ' -notmatch '0x4000\s*$')) {
            throw "Unexpected architecture or page alignment in $library"
        }
        if ($library -like '*\libhello_xr.so') {
            foreach ($symbol in 'ANativeActivity_onCreate','libvulkan.so','libopenxr_loader.so') {
                if (!($elf -like "*$symbol*")) { throw "Missing $symbol in $library" }
            }
        }
    }
    Copy-Item "$sample\android_resources\vulkan\*","$sample\android_resources\drawable" -Destination "$main\res" -Recurse -Force
    Copy-Item "$sample\android_resources\values\*.xml" -Destination "$main\res\values"
    Set-Content "$main\res\values\strings.xml" '<resources><string name="app_name">Hello XR (Vulkan) Q000</string></resources>' -Encoding UTF8
    Copy-Item "$src\LICENSES\*.txt","$ndk\NOTICE","$ndk\NOTICE.toolchain" -Destination "$main\assets\licenses"
    foreach ($dep in 'jnipp','jsoncpp') {
        Copy-Item "$src\src\external\$dep\LICENSE" -Destination "$main\assets\licenses\$dep.txt"
    }
    Set-Content "$main\assets\licenses\origin.txt" 'Khronos OpenXR-SDK-Source 1.1.65, Copyright (c) 2017-2026 The Khronos Group Inc. QUEST-000 changes the Android looper, logcat diagnostics and packaging for Quest.' -Encoding ASCII

    # Retain Khronos loader queries, permissions and NativeActivity setup.
    [xml]$manifest = Get-Content -LiteralPath "$sample\AndroidManifest.xml" -Raw -Encoding UTF8
    $ns = 'http://schemas.android.com/apk/res/android'
    $app = $manifest.manifest.application
    $tracking = $manifest.SelectSingleNode("//uses-feature[@*[local-name()='name']='android.hardware.vr.headtracking']")
    [void]$tracking.SetAttribute('required',$ns,'true')
    $meta = $manifest.CreateElement('meta-data')
    [void]$meta.SetAttribute('name',$ns,'com.oculus.supportedDevices')
    [void]$meta.SetAttribute('value',$ns,'quest3|quest3s')
    [void]$app.AppendChild($meta)
    $category = $manifest.CreateElement('category')
    [void]$category.SetAttribute('name',$ns,'com.oculus.intent.category.VR')
    [void]$app.activity.'intent-filter'.AppendChild($category)
    $manifest.Save("$main\AndroidManifest.xml")

    $gradleArgs = @('-p',$pack,'--no-daemon','--console=plain','assembleDebug')
    if ($Offline) { $gradleArgs += '--offline' }
    Invoke-CheckedTool $gradle $gradleArgs
    $apk = "$pack\build\outputs\apk\debug\HelloXR-debug.apk"
    Invoke-CheckedTool "$Jdk\bin\java.exe" @('--enable-native-access=ALL-UNNAMED','-jar',"$buildTools\lib\apksigner.jar",'verify','--verbose',$apk)
    Invoke-CheckedTool "$buildTools\zipalign.exe" @('-c','-P','16','4',$apk)
    $badging = Invoke-CheckedTool "$buildTools\aapt2.exe" @('dump','badging',$apk)
    if ($badging[0] -notlike "package: name='org.khronos.openxr.hello_xr.vulkan.quest000' *" -or
        $badging -notcontains "native-code: 'arm64-v8a'") { throw 'Unexpected package or ABI' }
    $target = "$out\HelloXR-Quest-000.apk"
    Copy-Item -LiteralPath $apk -Destination $target
    $hash = (Get-FileHash -LiteralPath $target).Hash
    Set-Content -LiteralPath "$target.sha256" -Value $hash -Encoding ASCII
    Write-Host "APK $target`nSHA-256 $hash"
} finally {
    foreach ($key in $previous.Keys) { [Environment]::SetEnvironmentVariable($key,$previous[$key]) }
}
