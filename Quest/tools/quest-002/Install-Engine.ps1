[CmdletBinding(SupportsShouldProcess)]
param(
    [string]$AndroidSdk = "$env:LOCALAPPDATA\Android\Sdk",
    [string]$Jdk = "$env:ProgramFiles\Android\Android Studio\jbr",
    [string]$Serial
)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\..\quest-000\QuestDevice.ps1"
$package = 'org.sheepdogvr.bootstrap'
$out = (Resolve-Path "$PSScriptRoot\..\..\build-quest-002").Path
$apk = "$out\SheepDogVR-Q002.apk"
& "$PSScriptRoot\Test-Apk.ps1" -AndroidSdk $AndroidSdk -Jdk $Jdk -Apk $apk
Select-QuestDevice $Serial
if (!$PSCmdlet.ShouldProcess('Selected Quest', "Install and start $package")) { return }
$result = Invoke-QuestAdb @('install','-r',$apk)
if ($result -notcontains 'Success') { throw "Install failed: $result" }
$installed = Invoke-QuestAdb @('shell','pm','path',$package)
if (!($installed -match '^package:')) {throw 'Package not installed'}
$run = [guid]::NewGuid().ToString('N')
Write-Host "Installed $package, run=$run"
Set-Content "$out\latest-run.txt" $run -Encoding ASCII
$status = Invoke-QuestAdb @('shell','am','start','-W','-a','android.intent.action.MAIN',
    '-c','android.intent.category.LAUNCHER','-n',"$package/.EngineActivity",'--es','q002run',$run)
$status
if (!($status -match '^Status:\s+ok')) {throw 'Launch not confirmed. Collect logs.'}
