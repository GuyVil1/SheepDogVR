param([string]$Serial, [string]$AndroidSdk = "$env:LOCALAPPDATA\Android\Sdk")
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\..\quest-000\QuestDevice.ps1"
Select-QuestDevice $Serial
$out = (Resolve-Path "$PSScriptRoot\..\..\build-quest-003").Path
$run = [guid]::NewGuid().ToString('N')
Set-Content "$out\latest-run.txt" $run -Encoding ASCII
$status = Invoke-QuestAdb @('shell','am','start','-W','-a','android.intent.action.MAIN',
    '-c','android.intent.category.LAUNCHER','-n','org.sheepdogvr.original/org.sheepdogvr.bootstrap.EngineActivity','--es','q003run',$run)
$status
if (!($status -match '^Status:\s+ok')) {throw 'Launch not confirmed. Collect logs.'}
