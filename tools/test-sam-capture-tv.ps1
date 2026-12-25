#requires -Version 5.1
[CmdletBinding()]
param(
    [string] $BuildDirectory,
    [string] $StandaloneProfile = (Join-Path $env:LOCALAPPDATA 'SheepDogVR\windows-test'),
    [string] $OpenXrLoader,
    [string] $HdPackDirectory,
    [ValidateSet(0, 1)][int] $CaptureTv = 1,
    [ValidateSet(0, 1)][int] $PerfumeSmoke,
    [switch] $CheckOnly
)

$ErrorActionPreference = 'Stop'
if (-not $BuildDirectory) { $BuildDirectory = $PSScriptRoot }
if (Get-Process SheepD3D,SheepLauncher -ErrorAction SilentlyContinue) {
    throw 'Fermez normalement la session SheepDogVR avant de preparer ce test.'
}
$build = (Resolve-Path -LiteralPath $BuildDirectory).ProviderPath
$installed = (Resolve-Path -LiteralPath $StandaloneProfile).ProviderPath
$original = Join-Path $installed 'save-data'
$profile = Join-Path $build 'test-save-data'
$launcher = Join-Path $build 'SheepLauncher.exe'
$defaults = Join-Path $build 'vr-defaults.txt'
foreach ($file in $launcher, (Join-Path $build 'SheepD3D.exe'), $defaults, (Join-Path $original 'Progress.dat')) {
    if (-not (Test-Path -LiteralPath $file -PathType Leaf)) { throw "Fichier requis introuvable - $file" }
}
$settings = Get-Content -LiteralPath (Join-Path $installed 'launcher.json') -Raw -Encoding UTF8 | ConvertFrom-Json
if ([string]::IsNullOrWhiteSpace($settings.GameDirectory) -or
    -not (Test-Path -LiteralPath (Join-Path $settings.GameDirectory 'Levels') -PathType Container)) {
    throw 'Le profil installe ne pointe pas vers une copie PC du jeu.'
}
$gameDirectory = (Resolve-Path -LiteralPath $settings.GameDirectory).ProviderPath
if (-not $OpenXrLoader) { $OpenXrLoader = $settings.OpenXrLoader }
if (-not $OpenXrLoader) {
    $runtime = $env:XR_RUNTIME_JSON
    if (-not $runtime) {
        $runtime = (Get-ItemProperty -LiteralPath 'HKLM:\SOFTWARE\Khronos\OpenXR\1' -Name ActiveRuntime -ErrorAction SilentlyContinue).ActiveRuntime
    }
    if ($runtime -and [IO.Path]::IsPathRooted($runtime)) {
        $OpenXrLoader = Join-Path (Split-Path -Parent $runtime) 'bin\win64\openxr_loader.dll'
    }
}
if (-not $OpenXrLoader -or -not (Test-Path -LiteralPath $OpenXrLoader -PathType Leaf)) {
    throw 'Chargeur OpenXR x64 introuvable. Configurez SteamVR dans le lanceur installe ou passez -OpenXrLoader.'
}
$OpenXrLoader = (Resolve-Path -LiteralPath $OpenXrLoader).ProviderPath

if ($HdPackDirectory) {
    $HdPackDirectory = (Resolve-Path -LiteralPath $HdPackDirectory).ProviderPath
    if (-not (Test-Path -LiteralPath (Join-Path $HdPackDirectory 'retexture') -PathType Container)) {
        throw 'Ce pack Upscale ne contient pas de dossier retexture.'
    }
} else {
    $method = $settings.TexturePackMethod
    if ($method -notin 'anime-hdv01-x4','reference-hdv01','local-cpu-x4') { $method = 'anime-hdv01-x4' }
    $methodDir = if ($method -eq 'local-cpu-x4') { 'cpu' } else { $method }
    $packRoot = Join-Path $installed 'packs'
    if (Get-ChildItem -LiteralPath $packRoot -Directory -Filter "upscale-v1-$methodDir-*" -ErrorAction SilentlyContinue) {
        # Match the standalone launcher's source signature before sharing a pack read-only.
        $scenes = @('Wheel','Scene','Intro','Fend','Ending') + @(0..17 | ForEach-Object { 'Lvl-{0:00}' -f $_ })
        $signature = New-Object Text.StringBuilder
        foreach ($scene in $scenes) {
            foreach ($extension in '.DAV','.WAR') {
                $relative = Join-Path $scene ($scene + $extension)
                $file = Join-Path (Join-Path $gameDirectory 'Levels') $relative
                $hash = (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash.ToLowerInvariant()
                [void]$signature.AppendLine("$relative $hash")
            }
        }
        $sha = [Security.Cryptography.SHA256]::Create()
        try { $key = [BitConverter]::ToString($sha.ComputeHash([Text.Encoding]::ASCII.GetBytes($signature.ToString()))).Replace('-','').ToLowerInvariant() }
        finally { $sha.Dispose() }
        $candidate = Join-Path $packRoot "upscale-v1-$methodDir-$key"
        $manifest = Join-Path $candidate 'pack.json'
        if ((Test-Path -LiteralPath $manifest -PathType Leaf) -and
            (Test-Path -LiteralPath (Join-Path $candidate 'retexture') -PathType Container)) {
            $metadata = Get-Content -LiteralPath $manifest -Raw -Encoding UTF8 | ConvertFrom-Json
            if ($metadata.schema -eq 1 -and $metadata.method -ceq $method -and
                ($metadata.source_key -ceq $key -or ($method -eq 'local-cpu-x4' -and -not $metadata.source_key))) {
                $HdPackDirectory = $candidate
            }
        }
    }
}

if (Test-Path -LiteralPath $profile) {
    $existing = Get-Item -LiteralPath $profile
    if (-not $existing.PSIsContainer -or ($existing.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
        -not (Test-Path -LiteralPath (Join-Path $profile 'Progress.dat') -PathType Leaf)) {
        throw 'La copie de sauvegarde du test est invalide.'
    }
} else {
    $stage = Join-Path $build ('profile-copy-' + [Guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory -Path $stage | Out-Null
    foreach ($name in 'Progress.dat','CfgGame.dat','Config.dat','VrOptions.dat','_app.dat') {
        $from = Join-Path $original $name
        if (-not (Test-Path -LiteralPath $from -PathType Leaf)) { continue }
        $hash = (Get-FileHash -LiteralPath $from).Hash
        $to = Join-Path $stage $name
        Copy-Item -LiteralPath $from -Destination $to
        if ((Get-FileHash -LiteralPath $to).Hash -ne $hash -or (Get-FileHash -LiteralPath $from).Hash -ne $hash) {
            throw 'Le profil installe a change pendant sa copie.'
        }
    }
    Move-Item -LiteralPath $stage -Destination $profile
}
Write-Host "Profil de test $profile"
Write-Host "Sam actif, presentation TV $CaptureTv"
if ($PSBoundParameters.ContainsKey('PerfumeSmoke')) { Write-Host "Fumee du parfum en VR $PerfumeSmoke" }
if ($HdPackDirectory) { Write-Host 'Pack installe disponible pour le choix Upscale enregistre.' }
else { Write-Host 'Textures originales disponibles. Aucun pack Upscale correspondant dans le profil installe.' }
if ($CheckOnly) { return }

$logs = Join-Path $build ('session-' + (Get-Date -Format 'yyyyMMdd-HHmmss') + '-' + [Guid]::NewGuid().ToString('N').Substring(0, 8))
New-Item -ItemType Directory -Path $logs | Out-Null
$start = New-Object System.Diagnostics.ProcessStartInfo
$start.FileName = $launcher
$start.WorkingDirectory = $build
$start.Arguments = '--standalone-launch'
$start.UseShellExecute = $false
$start.CreateNoWindow = $true
$start.RedirectStandardOutput = $true
$start.RedirectStandardError = $true
$child = $start.EnvironmentVariables
foreach ($key in @($child.Keys)) {
    if ($key -like 'SDW_*') { $child.Remove($key) }
}
foreach ($line in Get-Content -LiteralPath $defaults) {
    $pair = $line.Split('=', 2)
    if ($pair.Count -eq 2) { $child[$pair[0]] = $pair[1] }
}
$child['SDL_OPENXR_LIBRARY'] = $OpenXrLoader
$child['SDW_GAME_DIR'] = $gameDirectory
$child['SDW_SAVE_DIR'] = $profile
$child['SDW_VR_RESUME_PATH'] = Join-Path $logs 'resume.dat'
$child['SDW_DIAGNOSTIC_DIR'] = $logs
$child['SDW_VR_SAM_CAPTURE_TV'] = [string]$CaptureTv
if ($PSBoundParameters.ContainsKey('PerfumeSmoke')) { $child['SDW_VR_LEVEL2_PERFUME_SMOKE_FIX'] = [string]$PerfumeSmoke }
$child['SDW_VR_CHEAT_SAM_NEUTRALIZED'] = '0'
$child['SDW_VR_TEST_SAM_NO_VISION'] = '0'
if ($HdPackDirectory) { $child['SDW_VR_HD_PACK_DIR'] = $HdPackDirectory }
Write-Host "Journaux $logs"
$process = [Diagnostics.Process]::Start($start)
try {
    $stdout = $process.StandardOutput.ReadToEndAsync()
    $stderr = $process.StandardError.ReadToEndAsync()
    $process.WaitForExit()
    [IO.File]::WriteAllText((Join-Path $logs 'launcher.stdout.log'), $stdout.Result)
    [IO.File]::WriteAllText((Join-Path $logs 'launcher.stderr.log'), $stderr.Result)
    if ($process.ExitCode -ne 0) { throw "Le lanceur s'est termine avec le code $($process.ExitCode). Voir $logs" }
} finally { $process.Dispose() }
