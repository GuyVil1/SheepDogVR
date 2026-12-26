param(
    [ValidateSet('Detect','Install','Repair','Play','Backup','Restore','KeepData','Remove')][string]$Action,
    [string]$AndroidSdk, [string]$Apk, [string]$Game, [string]$Pack,
    [string]$SaveFile, [string]$Serial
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
if ($Action -in 'Remove','KeepData') {
    if (!$present) {throw 'APK absent'}
    if ($Action -eq 'KeepData') {
        $removed=Invoke-QuestAdb @('shell','pm','uninstall','-k',$package)
    } else {
        $removed=Invoke-QuestAdb @('uninstall',$package)
    }
    if (!($removed -match '^Success')) {throw "Uninstall failed $removed"}
    return
}
if ($Action -in 'Backup','Restore') {
    if (!$present -or !$SaveFile) {throw 'Missing game or save path'}
    # Build the apostrophe inside the private shell. No user path enters its command.
    $dir='dir="files/Infogrames/Sheep, Dog$(printf "\047")n Wolf DX7"; '
    function Invoke-SaveShell([string]$Line) {
        Invoke-QuestAdb @('shell',"run-as $package sh -c '$dir$Line'")
    }
    if ($Action -eq 'Backup') {
        $content=Invoke-SaveShell 'cd "$dir" && base64 Progress.dat'
        $bytes=[Convert]::FromBase64String(($content -join ''))
        [IO.File]::WriteAllBytes($SaveFile,$bytes)
        $check=Invoke-SaveShell 'cd "$dir" && sha256sum Progress.dat'
        if (($check -split '\s+')[0] -ne (Get-FileHash -LiteralPath $SaveFile).Hash) {throw 'Save SHA-256'}
        return
    }
    $id=[guid]::NewGuid().ToString('N')
    $remote="/data/local/tmp/sdw-restore-$id"
    $hash=(Get-FileHash -LiteralPath $SaveFile).Hash.ToLowerInvariant()
    Invoke-QuestAdb @('shell',"mkdir -m 700 $remote")
    try {
        Invoke-QuestAdb @('push',$SaveFile,"$remote/progress")
        Invoke-SaveShell 'mkdir -p "$dir"'
        $script='cd "$dir" && cat > incoming-ID && test "$(sha256sum incoming-ID | cut -d " " -f 1)" = "HASH" && (test ! -f Progress.dat || cp Progress.dat backup-ID) && mv incoming-ID Progress.dat'
        $script=$script.Replace('ID',$id).Replace('HASH',$hash)
        Invoke-QuestAdb @('shell',"cat $remote/progress | run-as $package sh -c '$dir$script'")
    } finally {
        Invoke-QuestAdb @('shell',"rm -f $remote/progress && rmdir $remote")
    }
    return
}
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
