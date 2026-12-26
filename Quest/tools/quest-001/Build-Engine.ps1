param(
    [switch]$Gameplay, [switch]$Stereo, [switch]$QuestXR, [switch]$OriginalData,
    [switch]$Bootstrap,
    [switch]$Rebuild,
    [string]$Sdk = "$env:LOCALAPPDATA\Android\Sdk",
    [string]$ToolsRoot = "$(if ($env:SDW_SDK_ROOT) {$env:SDW_SDK_ROOT} else {Join-Path $env:LOCALAPPDATA SheepDogVR-SDK})\QUEST-001",
    [string]$VS = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake',
    [string]$Python = "$env:LOCALAPPDATA\Python\pythoncore-3.15-64\python.exe"
)
$ErrorActionPreference='Stop'
$repo=(Resolve-Path "$PSScriptRoot\..\..").Path
$b="$repo\build-quest-001"
if ($Bootstrap) { $b="$repo\build-quest-002\native" }
if ($OriginalData) { $b="$repo\build-quest-003\native" }
if ($QuestXR) { $b="$repo\build-quest-004\native" }
if ($Stereo) { $b="$repo\build-quest-005\native" }
if ($Gameplay) { $b="$repo\build-quest-008\native" }
$ndk="$Sdk\ndk\27.1.12297006"
$cmake="$VS\CMake\bin\cmake.exe"
$archive="$ToolsRoot\SDL-817e5aa.tar.gz"
New-Item -ItemType Directory -Force $b,$ToolsRoot | Out-Null
if (!(Test-Path -LiteralPath $archive)) {
    curl.exe -fsSL --retry 2 -o $archive https://codeload.github.com/libsdl-org/SDL/tar.gz/817e5aa174d66b3c88259efd140c743a703e7a35
    if ($LASTEXITCODE) {throw 'SDL download failed'}
}
if ((Get-FileHash $archive).Hash -ne 'DC1419E903C7ED04B54E064C8A470FB73CD0A178FF423FE20D71E458F74FCD25') {throw 'Invalid SDL archive'}
if (!(Test-Path "$b\SDL\CMakeLists.txt")) {
    New-Item -ItemType Directory -Force "$b\SDL" | Out-Null
    tar.exe -xf $archive --strip-components 1 -C "$b\SDL"
    if ($LASTEXITCODE) {throw 'SDL extraction failed'}
}
$config = @('-S',$repo,'-B',$b,'-G','Ninja','-Wno-deprecated',
    "-DCMAKE_MAKE_PROGRAM=$VS\Ninja\ninja.exe",
    "-DCMAKE_TOOLCHAIN_FILE=$ndk\build\cmake\android.toolchain.cmake",
    "-DPython3_EXECUTABLE=$Python", "-DFETCHCONTENT_SOURCE_DIR_SDL3=$b\SDL",
    '-DANDROID_ABI=arm64-v8a','-DANDROID_PLATFORM=android-29',
    '-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON','-DANDROID_STL=c++_shared',
    '-DCMAKE_BUILD_TYPE=Debug','-DCMAKE_EXPORT_COMPILE_COMMANDS=ON','-DSDW_ENABLE_VR=OFF')
if ($OriginalData) { $config += '-DSDW_ANDROID_ORIGINAL=ON' }
if ($QuestXR) { $config += '-DSDW_QUEST_XR=ON' }
if ($Stereo) {
    $config = $config -replace 'CMAKE_BUILD_TYPE=Debug','CMAKE_BUILD_TYPE=RelWithDebInfo'
    $config += '-DSDW_ENABLE_VR=ON'
}
if ($Gameplay) { $config += '-DSDW_QUEST_GAMEPLAY=ON' }
& $cmake @config > "$b\configure.log"
if ($LASTEXITCODE) {throw 'CMake configure failed'}
$build = @('--build',$b,'--target','SheepD3D','--parallel','8')
if ($Rebuild) { $build += '--clean-first' }
& $cmake @build -- -k 0 > "$b\build.log"
if ($LASTEXITCODE) {Get-Content "$b\build.log" -Tail 10; throw "Build failed, see $b\build.log"}
& "$PSScriptRoot\Test-Engine.ps1" -Sdk $Sdk -Bootstrap:$Bootstrap -Gameplay:$Gameplay -Stereo:$Stereo -QuestXR:$QuestXR -OriginalData:$OriginalData
