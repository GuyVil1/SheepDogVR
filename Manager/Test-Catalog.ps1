[CmdletBinding()]
param(
    [string]$Version='1.1.1',
    [switch]$Download,
    [string]$Csc = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\Roslyn\csc.exe"
)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot\..").Path
$dir=New-Item -ItemType Directory -Path "$root\out\manager-tests\$([guid]::NewGuid().ToString('N'))"
$probe=Join-Path $dir.FullName 'CatalogProbe.exe'
# Hosting the Manager inside PowerShell would inherit PowerShell's TLS defaults.
& $Csc /nologo /target:exe /platform:x64 "/out:$probe" "$PSScriptRoot\tests\CatalogProbe.cs"
if($LASTEXITCODE){throw 'Catalog probe compilation failed'}
$opts=@("$root\out\Manager\$Version\SheepDogVR-Manager.exe",$dir.FullName)
if($Download){$opts+='--download'}
& $probe @opts
if($LASTEXITCODE){throw 'Standalone HTTPS catalog check failed'}
