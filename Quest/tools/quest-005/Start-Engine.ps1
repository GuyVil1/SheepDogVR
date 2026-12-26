param([ValidateRange(0,300)][int]$CaptureSeconds = 12, [switch]$Panel, [switch]$CaptureEyes, [switch]$Flat, [string]$Serial, [string]$AndroidSdk = "$env:LOCALAPPDATA\Android\Sdk")
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\..\quest-000\QuestDevice.ps1"
Select-QuestDevice $Serial
$out = (Resolve-Path "$PSScriptRoot\..\..\build-quest-005").Path
$run = [guid]::NewGuid().ToString('N')
Set-Content "$out\latest-run.txt" $run -Encoding ASCII
if (($Panel -and $Flat) -or ($CaptureEyes -and ($Panel -or $Flat))) { throw 'Choose one mode' }
$activity = if ($Flat) { 'FlatActivity' } else { 'EngineActivity' }
$category = if ($Flat) { 'com.oculus.intent.category.2D' } else { 'com.oculus.intent.category.VR' }
# Collect during launch, before the device's log buffer can rotate.
if ($CaptureSeconds) {
    if ($script:QuestSerial -notmatch '^[A-Za-z0-9._:-]+$') { throw 'Unexpected serial' }
    $arguments = @('-s',$script:QuestSerial,'logcat','-T','1','-v','threadtime',
        'SDW-Q005:V','SDL:V','SDL/APP:V','SDL/GPU:V','SDL/ERROR:V','AndroidRuntime:E','libc:F','*:S')
    $reader = Start-Process -FilePath $QuestAdb -ArgumentList $arguments -WindowStyle Hidden -PassThru -RedirectStandardOutput "$out\$run.tmp"
    Start-Sleep -Milliseconds 400
}
try {
$status = Invoke-QuestAdb @('shell','am','start','-S','-W','-a','android.intent.action.MAIN',
    '-c',$category,'-n',"org.sheepdogvr.original/org.sheepdogvr.bootstrap.$activity",'--es','q005run',$run,'--ez','panel',$Panel.IsPresent.ToString().ToLowerInvariant(),'--ez','capture',$CaptureEyes.IsPresent.ToString().ToLowerInvariant())
$status
if (!($status -match '^Status:\s+ok')) {throw 'Launch not confirmed. Collect logs.'}
if ($CaptureSeconds) { Start-Sleep -Seconds $CaptureSeconds }
} finally {
    if ($CaptureSeconds) {
        if (!$reader.HasExited) { $reader.Kill() }
        $reader.WaitForExit()
        $reader.Dispose()
    }
}
if ($CaptureSeconds) { & "$PSScriptRoot\Get-EngineLogs.ps1" -Serial $script:QuestSerial }
