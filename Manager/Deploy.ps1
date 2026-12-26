param(
    [ValidateSet('Detect','Install','Repair','Play')][string]$Action,
    [string]$AndroidSdk, [string]$Apk, [string]$Game, [string]$Pack,
    [string]$Serial
)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\quest-000\QuestDevice.ps1"
Select-QuestDevice $Serial
if ($script:QuestSerial -notmatch '^[A-Za-z0-9._:-]+$') {throw 'Unexpected device name'}
$device = $script:QuestSerial
$package = 'org.sheepdogvr.original'
$installed = Invoke-QuestAdb @('shell','pm','list','packages',$package)
$present = $installed -contains "package:$package"
if ($Action -eq 'Detect') {
    if (!$present) { Write-Output 'NOT_INSTALLED'; return }
    Invoke-QuestAdb @('shell','dumpsys','package',$package) | Select-String 'versionName=' | ForEach-Object {$_.Line.Trim()}
    return
}
if ($Action -eq 'Play') {
    if (!$present) { throw 'APK absent' }
    $result = Invoke-QuestAdb @('shell','am','start','-W','-a','android.intent.action.MAIN','-c','com.oculus.intent.category.VR','-n',"$package/org.sheepdogvr.bootstrap.EngineActivity")
    if ($result -match 'Error:|Exception' -or !($result -match 'Status: ok')) {throw "Launch failed $result"}
    return
}
if ($present -and (Invoke-QuestAdb @('shell',"pidof $package || true"))) {throw 'Close the game in the headset first'}
Write-Output 'APK'
$status = Invoke-QuestAdb @('install','-r',$Apk)
if (!($status -match '^Success')) {throw "Install failed $status"}
$path = @(Invoke-QuestAdb @('shell','pm','path',$package))[0] -replace '^package:',''
if ($path -notmatch '^/data/app/[A-Za-z0-9+=_./~-]+/base\.apk$') {throw 'APK path unavailable'}
$actual = Invoke-QuestAdb @('shell','sha256sum',$path)
if (($actual -split '\s+')[0] -ne (Get-FileHash -LiteralPath $Apk).Hash) {throw 'APK SHA-256 mismatch'}
$common = @{AndroidSdk=$AndroidSdk; Serial=$device; Repair=($Action -eq 'Repair')}
Write-Output 'ORIGINAL'
& "$PSScriptRoot\quest-003\Transfer-OriginalData.ps1" -GameDir $Game @common
Write-Output 'HD'
& "$PSScriptRoot\quest-008\Transfer-HD.ps1" -GeneratedPack $Pack -Recipe "$PSScriptRoot\runtime\upscale\hd-v01-recipe.json" @common
Write-Output 'VERIFIED'
