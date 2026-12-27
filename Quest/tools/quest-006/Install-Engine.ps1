[CmdletBinding(SupportsShouldProcess)]
param([string]$Serial, [string]$AndroidSdk = "$env:LOCALAPPDATA\Android\Sdk")
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\..\quest-000\QuestDevice.ps1"
& "$PSScriptRoot\..\quest-002\Test-Apk.ps1" -OriginalData -QuestXR -Stereo -Gameplay -AndroidSdk $AndroidSdk
Select-QuestDevice $Serial
$apk = (Resolve-Path "$PSScriptRoot\..\..\build-quest-008\SheepDogVR-Q009-opening.apk").Path
if (!$PSCmdlet.ShouldProcess('Selected Quest','Install org.sheepdogvr.original')) { return }
$result = Invoke-QuestAdb @('install','-r',$apk)
if ($result -notcontains 'Success') { throw "Install failed: $result" }
$installed = Invoke-QuestAdb @('shell','pm','path','org.sheepdogvr.original')
if (!($installed -match '^package:')) {throw 'Package not installed'}
Invoke-QuestAdb @('shell','run-as','org.sheepdogvr.original','mkdir','-p','files')
Write-Host 'Q009 installed. Private storage available.'
