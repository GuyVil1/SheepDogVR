#requires -Version 5.1
[CmdletBinding()]
param(
    [string] $GameDirectory,
    [ValidateRange(0.0, 1.0)][double] $SheepOpacity = 0.5,
    [ValidateRange(1.0, 3.0)][double] $GadgetScale = 1.5,
    [switch] $DisableElasticBandFix,
    [switch] $DisableGadgetScale,
    [switch] $DisableCarriedOpacity,
    [switch] $DisableLevelPause
)

$ErrorActionPreference = 'Stop'
$runtime = Join-Path $PSScriptRoot 'runtime'
$launcher = Join-Path $runtime 'SheepLauncher.exe'
$defaults = Join-Path $runtime 'vr-defaults.txt'
if (-not (Test-Path -LiteralPath $launcher -PathType Leaf)) { throw "Lanceur absent : $launcher" }
if (-not (Test-Path -LiteralPath $defaults -PathType Leaf)) { throw "Configuration absente : $defaults" }

foreach ($line in Get-Content -LiteralPath $defaults) {
    if ([string]::IsNullOrWhiteSpace($line) -or $line.TrimStart().StartsWith('#')) { continue }
    $pair = $line -split '=', 2
    if ($pair.Length -eq 2) { [Environment]::SetEnvironmentVariable($pair[0], $pair[1], 'Process') }
}

$profile = Join-Path $env:LOCALAPPDATA 'SheepDogVR\windows-test\save-data'
$logs = Join-Path (Split-Path -Parent $profile) 'logs'
New-Item -ItemType Directory -Path $profile, $logs -Force | Out-Null
$env:SDW_SAVE_DIR = $profile
$env:SDW_DIAGNOSTIC_DIR = $logs
$env:SDW_VR_RESUME_PATH = Join-Path $logs 'resume.dat'
$env:SDW_VR_ELASTIC_BAND_FIX = if ($DisableElasticBandFix) { '0' } else { '1' }
$env:SDW_VR_GADGET_WORLD_SCALE_FIX = if ($DisableGadgetScale) { '0' } else { '1' }
$env:SDW_VR_GADGET_WORLD_SCALE = $GadgetScale.ToString([Globalization.CultureInfo]::InvariantCulture)
$env:SDW_VR_CARRIED_SHEEP_OPACITY_FIX = if ($DisableCarriedOpacity) { '0' } else { '1' }
$env:SDW_VR_CARRIED_SHEEP_OPACITY = $SheepOpacity.ToString([Globalization.CultureInfo]::InvariantCulture)
$env:SDW_VR_LEVEL_PAUSE_PANEL = if ($DisableLevelPause) { '0' } else { '1' }
$env:SDW_LAUNCHER_VR = '1'
$env:SDW_LAUNCHER_RENDERER = 'd3d12'
if (-not [string]::IsNullOrWhiteSpace($GameDirectory)) {
    if (-not (Test-Path -LiteralPath $GameDirectory -PathType Container)) { throw "Jeu introuvable : $GameDirectory" }
    $env:SDW_GAME_DIR = (Resolve-Path -LiteralPath $GameDirectory).ProviderPath
}

if ([string]::IsNullOrWhiteSpace($env:SDL_OPENXR_LIBRARY) -or
    -not (Test-Path -LiteralPath $env:SDL_OPENXR_LIBRARY -PathType Leaf)) {
    $runtimeJson = $env:XR_RUNTIME_JSON
    if ([string]::IsNullOrWhiteSpace($runtimeJson)) {
        $runtimeJson = (Get-ItemProperty -LiteralPath 'HKLM:\SOFTWARE\Khronos\OpenXR\1' -ErrorAction Stop).ActiveRuntime
    }
    $loader = Join-Path (Split-Path -Parent $runtimeJson) 'bin\win64\openxr_loader.dll'
    if (-not (Test-Path -LiteralPath $loader -PathType Leaf)) {
        throw 'Chargeur OpenXR x64 introuvable. Démarrez Quest Link/SteamVR et activez son runtime OpenXR.'
    }
    $env:SDL_OPENXR_LIBRARY = $loader
}

Write-Host "Version: $((Get-Content (Join-Path $PSScriptRoot 'package.json') -Raw | ConvertFrom-Json).Version)"
Write-Host "Sauvegardes: $profile"
Write-Host "Journaux: $logs"
Write-Host "Opacité mouton porté: $(if ($DisableCarriedOpacity) { 'désactivée' } else { $SheepOpacity })"
Write-Host "Échelle gadgets: $(if ($DisableGadgetScale) { 'désactivée' } else { $GadgetScale })"
Write-Host "Pause VR niveaux: $(if ($DisableLevelPause) { 'désactivée' } else { 'activée' })"
$process = Start-Process -FilePath $launcher -ArgumentList '--standalone-launch' -WorkingDirectory $runtime -Wait -PassThru
if ($process.ExitCode -ne 0) { throw "SheepLauncher a quitté avec le code $($process.ExitCode)." }
