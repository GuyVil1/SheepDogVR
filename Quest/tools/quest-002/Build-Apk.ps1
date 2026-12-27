param(
    [switch]$Gameplay, [switch]$Stereo, [switch]$QuestXR, [switch]$OriginalData,
    [string]$AndroidSdk = "$env:LOCALAPPDATA\Android\Sdk",
    [string]$Jdk = "$env:ProgramFiles\Android\Android Studio\jbr",
    [string]$ToolsRoot = "$(if ($env:SDW_SDK_ROOT) {$env:SDW_SDK_ROOT} else {Join-Path $env:LOCALAPPDATA SheepDogVR-SDK})\QUEST-000",
    [string]$NativeTools = "$(if ($env:SDW_SDK_ROOT) {$env:SDW_SDK_ROOT} else {Join-Path $env:LOCALAPPDATA SheepDogVR-SDK})\QUEST-001",
    [switch]$Rebuild,
    [switch]$Offline
)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path "$PSScriptRoot\..\..").Path
$out = "$repo\build-quest-002"
if ($OriginalData) { $out = "$repo\build-quest-003" }
if ($QuestXR) {
    $out = "$repo\build-quest-004"
    $loader = "$repo\build-quest-000\arm64\src\loader\libopenxr_loader.so"
    if (!(Test-Path $loader)) { throw 'Run tools/quest-000/Build-HelloXR.ps1 first' }
}
if ($Stereo) { $out = "$repo\build-quest-005" }
if ($Gameplay) { $out = "$repo\build-quest-008" }
$pack = "$out\app"
$gradle = "$ToolsRoot\gradle-9.3.1\bin\gradle.bat"
if (!(Test-Path $gradle)) { throw 'Gradle 9.3.1 required (QUEST-000)' }
if ($Offline -and !(Test-Path "$NativeTools\SDL-817e5aa.tar.gz")) { throw 'Missing SDL archive' }
& "$repo\tools\quest-001\Build-Engine.ps1" -Bootstrap -Gameplay:$Gameplay -Stereo:$Stereo -QuestXR:$QuestXR -OriginalData:$OriginalData -Sdk $AndroidSdk -ToolsRoot $NativeTools -Rebuild:$Rebuild

$licenses = "$pack\src\main\assets\licenses"
New-Item -ItemType Directory -Force $licenses | Out-Null
Copy-Item "$PSScriptRoot\app\*" -Destination $pack -Recurse -Force
Copy-Item "$out\native\SDL\LICENSE.txt" "$licenses\SDL.txt"
Copy-Item "$repo\src\jpeg\README" "$licenses\IJG.txt"
Copy-Item "$repo\LICENSE","$repo\NOTICE.md","$AndroidSdk\ndk\27.1.12297006\NOTICE.toolchain" -Destination $licenses
if ($QuestXR) {
    Copy-Item $loader "$out\native\verified\arm64-v8a"
    Copy-Item "$repo\build-quest-000\xr-1.1.65\LICENSE" "$licenses\OpenXR.txt"
    Copy-Item "$repo\tools\quest-004\AndroidManifest.xml" "$pack\src\main"
    Copy-Item "$repo\tools\quest-004\FlatActivity.java" "$pack\src\main\java\org\sheepdogvr\bootstrap"
}
if ($Gameplay) { Copy-Item "$repo\tools\quest-006\AndroidManifest.xml" "$pack\src\main" }
if ($Gameplay) {
    . "$repo\..\Tools\Opening.ps1"
    Copy-OpeningAudio "$pack\src\main\assets\Audio\Opening"
}
$vars = @{
    JAVA_HOME=$Jdk
    ANDROID_HOME=$AndroidSdk
    ANDROID_USER_HOME="$ToolsRoot\android-user"
    GRADLE_USER_HOME="$ToolsRoot\gradle-home"
}
$before = @{}
try {
    foreach ($key in $vars.Keys) {
        $before[$key] = [Environment]::GetEnvironmentVariable($key)
        [Environment]::SetEnvironmentVariable($key,$vars[$key])
    }
    $options = @('-p',$pack,'--no-daemon','--console=plain','assembleDebug')
    if ($Offline) { $options += '--offline' }
    if ($OriginalData) { $options += '-PoriginalData=true' }
    if ($QuestXR) { $options += '-PquestXR=true' }
    if ($Stereo) { $options += '-Pstereo=true' }
    if ($Gameplay) { $options += '-Pgameplay=true' }
    & $gradle @options
    if ($LASTEXITCODE) { throw 'Gradle assembleDebug failed' }
} finally {
    foreach ($key in $before.Keys) { [Environment]::SetEnvironmentVariable($key,$before[$key]) }
}
$apk = "$pack\build\outputs\apk\debug\SheepDogVR-debug.apk"
& "$PSScriptRoot\Test-Apk.ps1" -Apk $apk -AndroidSdk $AndroidSdk -Jdk $Jdk -CompareNative -Gameplay:$Gameplay -Stereo:$Stereo -QuestXR:$QuestXR -OriginalData:$OriginalData
$target = "$out\SheepDogVR-Q002.apk"
if ($OriginalData) { $target = "$out\SheepDogVR-Q003.apk" }
if ($QuestXR) { $target = "$out\SheepDogVR-Q004.apk" }
if ($Stereo) { $target = "$out\SheepDogVR-Q005.apk" }
if ($Gameplay) { $target = "$out\SheepDogVR-Q009-opening.apk" }
Copy-Item -LiteralPath $apk -Destination $target
$hash = (Get-FileHash $target).Hash
Set-Content "$target.sha256" $hash -Encoding ASCII
Write-Host "$target SHA-256 $hash"
