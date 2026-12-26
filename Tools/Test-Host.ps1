[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$GameDirectory,
    [Parameter(Mandatory)][string]$HdPackDirectory,
    [Parameter(Mandatory)][string]$OriginalsManifest,
    [Parameter(Mandatory)][string]$Csc,
    [Parameter(Mandatory)][string]$Python
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path "$PSScriptRoot\..").Path
$pc = "$root\PCVR"
$dir = Join-Path "$root\out\tests" ([guid]::NewGuid().ToString('N'))
$src = "$pc\tools\standalone"
$zip = Join-Path $root (Get-Content "$PSScriptRoot\versions.json" -Raw | ConvertFrom-Json).PCVR.source
$package = Join-Path (Split-Path $zip) 'SheepDogVR'
$checks = "$dir\checks.exe"
New-Item -ItemType Directory -Path "$dir\00_Tools","$dir\01_Originals","$dir\05_Temp" | Out-Null
Copy-Item "$PSScriptRoot\HD\*.py" "$dir\00_Tools"
Copy-Item -LiteralPath $OriginalsManifest -Destination "$dir\01_Originals\manifest.json"
& $Python -B "$dir\00_Tools\test_hd_pipeline.py"
if ($LASTEXITCODE) {throw 'HD tests failed'}
$refs = 'System.Windows.Forms','System.Drawing','System.Web.Extensions','System.Net.Http','System.IO.Compression','System.IO.Compression.FileSystem','Microsoft.CSharp' | ForEach-Object { "/r:$_.dll" }
& $Csc /nologo /target:exe /platform:x64 /codepage:65001 "/out:$checks" "/resource:$pc\assets\branding\sheepdogvr-cover.png,SheepDogVR.cover" /main:SheepDogVR.StandaloneChecks @refs "$src\*.cs"
if ($LASTEXITCODE) {throw 'Launcher checks compilation failed'}
& $checks --versions
if ($LASTEXITCODE) {throw 'Version tests failed'}
& $checks $package $zip $GameDirectory "$dir\launcher"
if ($LASTEXITCODE) {throw 'Launcher checks failed'}
& "$pc\tools\test_vr_options.ps1" -BuildDirectory "$pc\build-vr\Release" -GameDirectory $GameDirectory -HdPackDirectory $HdPackDirectory
& "$root\Quest\tools\quest-002\Test-Apk.ps1" -OriginalData -QuestXR -Stereo -Gameplay -CompareNative
