#requires -Version 5.1
[CmdletBinding()]
param(
 [Parameter(Mandatory)][ValidateSet('audio','textures')][string]$Type,
 [Parameter(Mandatory)][ValidatePattern('^[a-z0-9][a-z0-9-]{0,47}$')][string]$Id,
 [Parameter(Mandatory)][ValidatePattern('^[0-9]{1,5}\.[0-9]{1,5}\.[0-9]{1,5}$')][string]$Version,
 [Parameter(Mandatory)][string]$Origin,
 [Parameter(Mandatory)][string]$Author,
 [Parameter(Mandatory)][string]$License,
 [string]$GameDir,
 [string]$Packs
)
$ErrorActionPreference='Stop'
if(!$Packs){
 $Packs=if(Test-Path -LiteralPath "$PSScriptRoot\SheepDogVR.exe"){"$env:LOCALAPPDATA\SheepDogVR\windows-test\packs"}else{"$PSScriptRoot\packs"}
}
$folder=Join-Path $Packs "$Type\$Id\$Version"
$options=@('create','--root',$folder,'--origin',$Origin,'--author',$Author,'--license',$License)
if($GameDir){$options+=@('--game',$GameDir)}
& "$PSScriptRoot\runtime\python\python.exe" -I -B "$PSScriptRoot\runtime\upscale\catalog.py" @options
if($LASTEXITCODE){throw "Manifest creation failed: $folder"}
