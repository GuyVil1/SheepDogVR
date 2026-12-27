#requires -Version 5.1
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string] $BuildDirectory,
    [Parameter(Mandatory = $true)][string] $Python,
    [Parameter(Mandatory = $true)][string] $Csc,
    [Parameter(Mandatory = $true)][string] $AnimeWindowsArchive,
    [Parameter(Mandatory = $true)][string] $AnimeModelArchive,
    [Parameter(Mandatory = $true)][string] $OpenMpDll,
    [string] $SdlSource,
    [string] $ImguiSource,
    [ValidatePattern('^v\d+\.\d+\.\d+(-rc\.\d+)?$')][string] $Version = 'v0.3.4'
)

$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\..')).ProviderPath
$build = (Resolve-Path -LiteralPath $BuildDirectory).ProviderPath
$drop = Join-Path $repo ("dist\SheepDogVR-Windows-$Version-test")
$stage = Join-Path $drop 'SheepDogVR'
$zip = Join-Path $drop 'SheepDogVR-Windows-x64.zip'
if (Test-Path -LiteralPath $drop) { throw "Dossier de livraison deja existant : $drop" }
$cache = Get-Content -LiteralPath (Join-Path $build 'CMakeCache.txt')
foreach ($required in 'SDW_ENABLE_VR:BOOL=ON', 'SDW_STANDALONE_WINDOWS_PACKAGE:BOOL=ON', "SDW_VERSION:STRING=$Version", 'SDW_REPOSITORY:STRING=') {
    if ($required -notin $cache) { throw "Configuration CMake attendue : $required" }
}
$commit = (& git -C $repo rev-parse --verify HEAD).Trim()
if ($LASTEXITCODE) { throw 'HEAD introuvable' }
$marker = (& git -C $repo rev-parse --short=12 HEAD).Trim()
$engine = Join-Path $build 'Release\SheepD3D.exe'
$supervisor = Join-Path $build 'Release\SheepLauncher.exe'
$bytes = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($engine))
if (-not $bytes.Contains("`0$marker`0") -or -not $bytes.Contains("`0$Version`0")) { throw 'Moteur Release obsolete' }
if (-not [IO.File]::Exists($supervisor)) { throw 'Superviseur Release absent' }

if (!$SdlSource) { $SdlSource = Join-Path $build '_deps/sdl3-src' }
if (!$ImguiSource) { $ImguiSource = Join-Path $build '_deps/imgui-src' }
$runtime = Join-Path $stage 'runtime'
. "$repo\..\Tools\Opening.ps1"
Copy-OpeningAudio (Join-Path $runtime 'Audio\Opening')
$worker = Join-Path $runtime 'upscale'
$licenses = Join-Path $stage 'licenses'
New-Item -ItemType Directory -Path $worker, $licenses -Force | Out-Null
$references = @('System.Windows.Forms.dll', 'System.Drawing.dll', 'System.Web.Extensions.dll', 'System.Net.Http.dll',
    'System.IO.Compression.dll', 'System.IO.Compression.FileSystem.dll', 'Microsoft.CSharp.dll') | ForEach-Object { "/r:$_" }
$source = @('SheepDogVR.cs', 'LocalGame.cs', 'Releases.cs') | ForEach-Object { Join-Path $PSScriptRoot $_ }
$branding = Join-Path $repo 'assets/branding'
$icon = Join-Path $branding 'sheepdogvr.ico'
$cover = Join-Path $branding 'sheepdogvr-cover.png'
& $Csc /nologo /target:winexe /platform:x64 /optimize+ /codepage:65001 ("/out:" + (Join-Path $stage 'SheepDogVR.exe')) `
    ("/win32icon:$icon") ("/resource:$cover,SheepDogVR.cover") @references @source
if ($LASTEXITCODE) { throw 'Compilation du lanceur SheepDogVR impossible' }

Copy-Item -LiteralPath $engine, $supervisor, (Join-Path $PSScriptRoot 'vr-defaults.txt') -Destination $runtime
$pipeline = @('upscale.py', 'hd_atlases.py', 'hd-v01-recipe.json') | ForEach-Object { Join-Path $PSScriptRoot $_ }
Copy-Item -LiteralPath ($pipeline + @((Join-Path $repo 'tools/retexture.py'), (Join-Path $repo 'tools/war_meshes.py'))) -Destination $worker
Copy-Item -LiteralPath (Join-Path $repo 'docs/standalone-windows.md') -Destination (Join-Path $stage 'README.md')
Copy-Item -LiteralPath (Join-Path $repo 'LICENSE'), (Join-Path $repo 'NOTICE.md') -Destination $licenses
Copy-Item -LiteralPath (Join-Path $repo 'src/jpeg/README') -Destination (Join-Path $licenses 'IJG.txt')
Copy-Item -LiteralPath (Join-Path $SdlSource 'LICENSE.txt') -Destination (Join-Path $licenses 'SDL3.txt')
Copy-Item -LiteralPath (Join-Path $SdlSource 'src/hidapi/LICENSE-bsd.txt') -Destination (Join-Path $licenses 'HIDAPI.txt')
Copy-Item -LiteralPath (Join-Path $ImguiSource 'LICENSE.txt') -Destination (Join-Path $licenses 'ImGui.txt')
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'anime-notices') -Destination (Join-Path $licenses 'anime') -Recurse
& (Join-Path $PSScriptRoot 'stage-anime.ps1') -WindowsArchive $AnimeWindowsArchive -ModelArchive $AnimeModelArchive `
    -OpenMpDll $OpenMpDll -Destination (Join-Path $runtime 'anime')

$pythonStage = Join-Path $PSScriptRoot 'stage-python.py'
$embedded = Join-Path $runtime 'python'
& $Python -B $pythonStage stage $embedded
if ($LASTEXITCODE) { throw 'Creation de Python portable impossible' }
& (Join-Path $embedded 'python.exe') -I -B -c 'import upscale; import PIL; print(PIL.__version__)'
if ($LASTEXITCODE) { throw 'Python portable ne trouve pas les modules requis' }

[ordered]@{ Version = $Version; Channel = 'test local'; Commit = $commit; PackSchema = 1 } |
    ConvertTo-Json | Set-Content -LiteralPath (Join-Path $stage 'package.json') -Encoding ASCII
Get-ChildItem -LiteralPath $stage -File -Recurse | Sort-Object FullName | ForEach-Object {
    $relative = $_.FullName.Substring($stage.Length + 1).Replace('\', '/')
    '{0} *{1}' -f (Get-FileHash -LiteralPath $_.FullName).Hash.ToLowerInvariant(), $relative
} | Set-Content -LiteralPath (Join-Path $stage 'package.sha256') -Encoding ASCII
& $Python -B $pythonStage zip $stage $zip
if ($LASTEXITCODE) { throw 'Creation du ZIP impossible' }
$checksums = foreach ($file in $zip, (Join-Path $stage 'SheepDogVR.exe'), (Join-Path $runtime 'SheepD3D.exe'), (Join-Path $runtime 'SheepLauncher.exe')) {
    '{0} *{1}' -f (Get-FileHash -LiteralPath $file).Hash.ToLowerInvariant(), $file.Substring($drop.Length + 1).Replace('\', '/')
}
$checksums | Set-Content -LiteralPath (Join-Path $drop 'SHA256SUMS.txt') -Encoding ASCII
Write-Host $zip
