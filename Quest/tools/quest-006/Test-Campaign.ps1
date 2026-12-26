param(
    [ValidateSet('polish-original','polish-pack','polish-restore','music-bus','music-live','seed-restart-slot','quality-restart','xr-new','xr-load','intro-victory','level-select-seed','level-select-cancel','level-select','transition-chain','new-game-1-cancel-empty','new-game-2-refuse','new-game-2-cancel-overwrite','new-game-2-create','new-game-2-load','new-game-3-create','new-game-1-create')]
    [string[]]$Cases = @('intro-victory','new-game-2-refuse','new-game-2-cancel-overwrite','transition-chain'),
    [string]$Serial, [string]$AndroidSdk = "$env:LOCALAPPDATA\Android\Sdk"
)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\..\quest-000\QuestDevice.ps1"
Select-QuestDevice $Serial
if ($script:QuestSerial -notmatch '^[A-Za-z0-9._:-]+$') {throw 'Invalid serial'}
$package = 'org.sheepdogvr.original'
$id = [guid]::NewGuid().ToString('N')
$dir = "files/q006-tests/$id"
$out = "$PSScriptRoot\..\..\build-quest-008\tests\$id"
New-Item -ItemType Directory -Force $out | Out-Null
Invoke-QuestAdb @('shell','run-as',$package,'mkdir','-p',$dir)
foreach ($mode in $Cases) {
    $expected = switch ($mode) { 'quality-restart' {2} 'intro-victory' {2} 'level-select' {3} default {1} }
    Invoke-QuestAdb @('shell','run-as',$package,'touch',"$dir/$mode")
    $tmp = "$out\$mode.tmp"
    $reader = Start-Process -FilePath $QuestAdb -ArgumentList @('-s',$script:QuestSerial,'logcat','-T','1','-v','threadtime',
        'SDW-Q006:V','SDL/APP:V','AndroidRuntime:E','libc:F','*:S') -WindowStyle Hidden -PassThru -RedirectStandardOutput $tmp
    try {
        Start-Sleep -Milliseconds 400
        Invoke-QuestAdb @('shell','input','keyevent','KEYCODE_WAKEUP')
        $result = Invoke-QuestAdb @('shell','am','start','-S','-a','android.intent.action.MAIN','-c','com.oculus.intent.category.VR','-n',
            "$package/org.sheepdogvr.bootstrap.EngineActivity",'--es','q006run',$id,'--es','testProfile',$id,'--es','testMode',$mode)
        if (!($result -match 'Starting:') -or ($result -match 'Error:')) {throw "Start failed $mode"}
        $deadline = (Get-Date).AddSeconds(30)
        do {
            Start-Sleep -Milliseconds 500
            $started = Select-String -LiteralPath $tmp -Pattern "Activity start run=$id" -Quiet
        } until ($started -or (Get-Date) -ge $deadline)
        if (!$started) {throw "Activity not observed. Check USB and headset focus. Trace $tmp"}
        if ($mode -like 'xr-*') { Start-Sleep -Seconds 16 }
        elseif ($mode -eq "music-live") { Start-Sleep -Seconds 17 }
        else { Start-Sleep -Seconds (2 + 3 * $expected) }
    } finally {
        if (!$reader.HasExited) { $reader.Kill() }
        $reader.WaitForExit()
        $reader.Dispose()
        Invoke-QuestAdb @('shell','run-as',$package,'rm',"$dir/$mode")
    }
    $lines = @(Get-Content $tmp)
    $ids = @{}
    $log = @(foreach ($line in $lines) {
        if ($line -match "^\S+\s+\S+\s+(\d+).*SDW-Q006: Activity start run=$id") { $ids[$Matches[1]] = 1 }
        if ($line -match '^\S+\s+\S+\s+(\d+)\s+' -and $ids.ContainsKey($Matches[1])) { $line }
    })
    $log | Set-Content "$out\$mode.log" -Encoding UTF8
    Remove-Item -LiteralPath $tmp
    $log | Select-String 'Q009 |POLISH-004|isolated test|self-test|VR resume|VR level test|transition test|Native return|RC6 restart|Game systems initialized|Fatal signal|FATAL EXCEPTION' | ForEach-Object Line
    if ($mode -like 'xr-*') {
        $log | Select-String 'Quest scene=|Quest test virtual|Quest projection|error|failed' | ForEach-Object Line
        if (!($log -match 'RC6 isolated test') -or !($log -match 'Quest test virtual A tick=270') -or
            ($log -match 'Fatal signal|FATAL EXCEPTION|GPU rendering suspended|xrEndFrame failed')) {throw "XR test failed $out"}
        if ($mode -eq 'xr-new' -and !($log -match 'Quest scene=-2 views=2 CRT=1 end=0')) {throw "Intro CRT missing $out"}
        if ($mode -eq 'xr-load' -and !($log -match 'VR resume: hub confirmed')) {throw "Hub not confirmed $out"}
        continue
    }
    if ($ids.Count -ne $expected -or @($log -match "self-test $mode(?: restore)? result=PASS").Count -ne $expected -or
        !($log -match 'Native return=0$') -or ($log -match 'Fatal signal|FATAL EXCEPTION|result=FAIL')) {
        throw "$mode failed or incomplete, inspect $out"
    }
}
