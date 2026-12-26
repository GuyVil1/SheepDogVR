param([string]$SdkRoot = $env:SDW_SDK_ROOT, [switch]$Offline)
$ErrorActionPreference = 'Stop'
$old = $env:SDW_SDK_ROOT
try {
    if (!$SdkRoot) { $SdkRoot = Join-Path $env:LOCALAPPDATA 'SheepDogVR-SDK' }
    $env:SDW_SDK_ROOT = [IO.Path]::GetFullPath($SdkRoot)
    $tools = "$PSScriptRoot\..\Quest\tools"
    & "$tools\quest-000\Build-HelloXR.ps1" -Offline:$Offline
    & "$tools\quest-006\Build-Apk.ps1" -Offline:$Offline
    & "$PSScriptRoot\Export-Edition.ps1" Quest
} finally {
    $env:SDW_SDK_ROOT = $old
}
