#requires -Version 5.1
[CmdletBinding()]
param(
    [switch]$Build,
    [switch]$Offline,
    [switch]$Install,
    [switch]$TransferAudio,
    [switch]$TestWithPack,
    [switch]$Launch,
    [ValidateRange(0,300)][int]$CaptureSeconds=0,
    [string]$SdkRoot=$env:SDW_SDK_ROOT,
    [string]$AudioRoot="$env:LOCALAPPDATA\SheepDogVR-Audio\Audio",
    [string]$Serial
)
$ErrorActionPreference='Stop'
$tools=(Resolve-Path "$PSScriptRoot\..").Path
$quest=(Resolve-Path "$tools\..").Path
$apk="$quest\build-quest-008\SheepDogVR-Q009-opening.apk"
if ($Build) {
    $old=$env:SDW_SDK_ROOT
    if (!$SdkRoot) {$SdkRoot=Join-Path $env:LOCALAPPDATA 'SheepDogVR-SDK'}
    try {
        $env:SDW_SDK_ROOT=(Resolve-Path -LiteralPath $SdkRoot).Path
        if (!(Test-Path "$quest\build-quest-000\arm64\src\loader\libopenxr_loader.so")) {
            & "$tools\quest-000\Build-HelloXR.ps1" -Offline:$Offline
        }
        & "$tools\quest-006\Build-Apk.ps1" -Offline:$Offline
    } finally { $env:SDW_SDK_ROOT=$old }
}
if ($Build -or $Install) {
    $hash=(Get-FileHash -LiteralPath $apk -Algorithm SHA256).Hash
    if ($hash -ne (Get-Content -LiteralPath "$apk.sha256" -Raw).Trim()){throw 'APK SHA-256 mismatch'}
    Write-Host "$apk SHA-256 $hash"
}
if ($Install) {
    # Install-Engine uses install -r only. Never uninstall or clear app data.
    & "$tools\quest-006\Install-Engine.ps1" -Serial $Serial
}
if ($TransferAudio) {
    & "$PSScriptRoot\Transfer-Audio.ps1" -AudioRoot $AudioRoot -Serial $Serial
}
if ($TestWithPack) {
    & "$tools\quest-006\Test-Campaign.ps1" -Serial $Serial -Cases @(
        'polish-original','polish-pack','polish-restore','music-bus','music-live',
        'level-select-seed','transition-chain','quality-restart'
    )
}
if ($Launch) {
    & "$tools\quest-006\Start-Engine.ps1" -Serial $Serial -CaptureSeconds $CaptureSeconds
}
