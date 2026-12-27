#requires -Version 5.1
param([Parameter(Mandatory)][string]$Build,[Parameter(Mandatory)][string]$GameDir)
$ErrorActionPreference='Stop'
. "$PSScriptRoot\Check-Inputs.ps1"
$src="$root\PCVR\tools\standalone"
$brand="$root\PCVR\assets\branding"
$test="$root\out\Classic\tests-$([guid]::NewGuid().ToString('N').Substring(0,8))"
New-Item -ItemType Directory -Path $test|Out-Null
$refs='System.Windows.Forms','System.Drawing','System.Web.Extensions','System.Net.Http','System.IO.Compression','System.IO.Compression.FileSystem','Microsoft.CSharp'|ForEach-Object { "/r:$_.dll" }
& $csc /nologo /target:exe /main:SheepDogVR.StandaloneChecks /platform:x64 /optimize+ /codepage:65001 /define:CLASSIC_PACKS "/out:$test\Checks.exe" "/resource:$brand\sheepdogvr-cover.png,SheepDogVR.cover" @refs "$src\SheepDogVR.cs" "$src\LocalGame.cs" "$src\Releases.cs" "$src\StandaloneChecks.cs"
if($LASTEXITCODE){throw 'Test harness build failed'}
& "$test\Checks.exe" --versions
if($LASTEXITCODE){throw 'Version checks failed'}
& "$test\Checks.exe" "$Build\PCVR" "$Build\SheepDogVR-Windows-x64.zip" $GameDir "$test\fixture"
if($LASTEXITCODE){throw 'Standalone checks failed'}
Write-Host "PCVR passed: $test"
