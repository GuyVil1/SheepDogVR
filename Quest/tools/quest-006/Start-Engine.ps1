param([ValidateRange(0,300)][int]$CaptureSeconds = 12, [switch]$Panel, [switch]$CaptureEyes, [switch]$Flat, [string]$Serial, [string]$AndroidSdk = "$env:LOCALAPPDATA\Android\Sdk")
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\..\quest-000\QuestDevice.ps1"
Select-QuestDevice $Serial
$out = (Resolve-Path "$PSScriptRoot\..\..\build-quest-008").Path
$run = [guid]::NewGuid().ToString('N')
Set-Content "$out\latest-run.txt" $run -Encoding ASCII
if (($Panel -and $Flat) -or ($CaptureEyes -and ($Panel -or $Flat))) { throw 'Choose one mode' }
$activity = if ($Flat) { 'FlatActivity' } else { 'EngineActivity' }
$category = if ($Flat) { 'com.oculus.intent.category.2D' } else { 'com.oculus.intent.category.VR' }
# Collect during launch, before the device's log buffer can rotate.
if ($CaptureSeconds) {
    if ($script:QuestSerial -notmatch '^[A-Za-z0-9._:-]+$') { throw 'Unexpected serial' }
    $arguments = @('-s',$script:QuestSerial,'logcat','-T','1','-v','threadtime',
        'SDW-Q006:V','SDL:V','SDL/APP:V','SDL/GPU:V','SDL/ERROR:V','AndroidRuntime:E','libc:F','*:S')
    $reader = Start-Process -FilePath $QuestAdb -ArgumentList $arguments -WindowStyle Hidden -PassThru -RedirectStandardOutput "$out\$run.tmp"
    Start-Sleep -Milliseconds 400
}
try {
$status = Invoke-QuestAdb @('shell','am','start','-S','-a','android.intent.action.MAIN',
    '-c',$category,'-n',"org.sheepdogvr.original/org.sheepdogvr.bootstrap.$activity",'--es','q006run',$run,'--ez','panel',$Panel.IsPresent.ToString().ToLowerInvariant(),'--ez','capture',$CaptureEyes.IsPresent.ToString().ToLowerInvariant())
$status
if (!($status -match 'Starting:') -or ($status -match 'Error:')) {throw 'Launch request failed. Collect logs.'}
if ($CaptureSeconds) {
    $deadline = (Get-Date).AddSeconds(30)
    do {
        Start-Sleep -Milliseconds 500
        $started = Select-String -LiteralPath "$out\$run.tmp" -Pattern "Activity start run=$run" -Quiet
    } until ($started -or (Get-Date) -ge $deadline)
    if (!$started) {throw 'Activity not observed. Check USB and headset focus.'}
    Start-Sleep -Seconds $CaptureSeconds
}
} finally {
    if ($CaptureSeconds) {
        if (!$reader.HasExited) { $reader.Kill() }
        $reader.WaitForExit()
        $reader.Dispose()
    }
}
if ($CaptureSeconds) { & "$PSScriptRoot\Get-EngineLogs.ps1" -Serial $script:QuestSerial }
