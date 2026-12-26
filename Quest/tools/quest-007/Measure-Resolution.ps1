param(
    [ValidateSet(75,100)][int[]]$Scales = @(75,100),
    [ValidateSet(0,2,4)][int[]]$Msaa,
    [ValidateSet('sd','hd')][string[]]$Atlas,
    [ValidateSet(1,2)][int]$Level = 1,
    [ValidateRange(10,60)][int]$Seconds = 12,
    [string]$Serial, [string]$AndroidSdk = "$env:LOCALAPPDATA\Android\Sdk"
)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\..\quest-000\QuestDevice.ps1"
Select-QuestDevice $Serial
if ($script:QuestSerial -notmatch '^[A-Za-z0-9._:-]+$') { throw 'Invalid serial' }
$package = 'org.sheepdogvr.original'
$kgsl = '/sys/class/kgsl/kgsl-3d0'
$out = "$PSScriptRoot\..\..\build-quest-008\metrics"
New-Item -ItemType Directory -Force $out | Out-Null
$textures = $PSBoundParameters.ContainsKey('Atlas')
if ($textures -and $PSBoundParameters.ContainsKey('Msaa')) { throw 'Atlas comparison requires fixed 4x MSAA' }
$world = $textures -or $PSBoundParameters.ContainsKey('Msaa')
if ($world -and $PSBoundParameters.ContainsKey('Scales')) { throw 'MSAA comparison requires fixed 100% resolution' }
$version = if ($textures) { '8-hd\.1' } elseif ($world) { '(7-msaa\.2|8-hd\.1)' } else { '(7-resolution\.1|7-msaa\.2|8-hd\.1)' }
if (!(Invoke-QuestAdb @('shell','dumpsys','package',$package) | Select-String "versionName=0\.0\.$version$")) {
    throw 'Unexpected APK version'
}
$values = if ($textures) { $Atlas } elseif ($world) { $Msaa } else { $Scales }
foreach ($value in $values) {
    $id = [guid]::NewGuid().ToString('N')
    $dir = "files/q006-tests/$id"
    $scale = if ($world) { 100 } else { $value }
    $scene = if ($textures) { $Level } elseif ($world) { 1 } else { -1 }
    $mode = if ($textures) { "atlas-$($value.ToLowerInvariant())-$Level" } elseif ($world) { "msaa-$value" } else { "scale-$scale" }
    $count = if ($textures) { 4 } elseif ($world -and $value) { $value } else { 1 }
    $loadMs = $null
    $pages = 0
    $log = "$out\$id.log"
    Invoke-QuestAdb @('shell','run-as',$package,'mkdir','-p',$dir)
    Invoke-QuestAdb @('shell','run-as',$package,'touch',"$dir/$mode")
    $reader = $null
    try {
        $reader = Start-Process -FilePath $QuestAdb -ArgumentList @('-s',$script:QuestSerial,'logcat','-T','1','-v','threadtime',
            'SDW-Q006:V','SDL/APP:V','AndroidRuntime:E','libc:F','*:S') -WindowStyle Hidden -PassThru -RedirectStandardOutput $log
        Start-Sleep -Milliseconds 500
        Invoke-QuestAdb @('shell','input','keyevent','KEYCODE_WAKEUP')
        Invoke-QuestAdb @('shell','am','start','-S','-a','android.intent.action.MAIN','-c','com.oculus.intent.category.VR',
            '-n',"$package/org.sheepdogvr.bootstrap.EngineActivity",'--es','q006run',$id,'--es','testProfile',$id,'--es','testMode',$mode) | Out-Null
        $deadline = (Get-Date).AddSeconds(80)
        $focused = 'Quest projection focused=1 views=2 pairs=[1-9]\d* fps=([0-9.]+) result=0'
        do {
            Start-Sleep -Milliseconds 500
            $lines = @(Get-Content $log)
            if ($lines -match 'Fatal signal|FATAL EXCEPTION|HD atlas upload failed|GPU rendering suspended') { throw "Engine error, see $log" }
        } until ((@($lines -match $focused).Count -ge 2 -and (!$world -or ($lines -match 'Q007 world passes='))) -or (Get-Date) -ge $deadline)
        foreach ($marker in "Activity start run=$id","RC6 isolated test $mode","VR resolution scale: $scale%","Quest scene=$scene ",$focused) {
            if (!($lines -match $marker)) { throw "Missing $marker. Wear headset and check $log" }
        }
        $lines | Select-String 'Q007 (eye=|MSAA|world passes=)|Quest scene=' | ForEach-Object Line
        if ($world) {
            $pass = "Q007 world passes=\d+ samples=$count size=1680x1760"
            if (!($lines -match $pass) -or ($lines -match 'MSAA .*failed|GPU rendering suspended|fallback=black')) {
                throw "Requested sample count unavailable or world pass failed. Check $log"
            }
        }
        if ($textures) {
            $hd = [int]($value -eq 'hd')
            $expected = if (!$hd) { 0 } elseif ($scene -eq 1) { 11 } else { 13 }
            $load = @($lines -match "Q008 load hd=$hd fallback=0 ms=[0-9.]+ level=.*Lvl-0$scene")
            if ($load.Count -ne 1 -or $load[0] -notmatch ' ms=([0-9.]+) ' -or
                !($lines -match "Q008 HD available=1 selected=$hd active=$hd")) { throw "Incomplete load $log" }
            $loadMs = [double]::Parse($Matches[1], [cultureinfo]::InvariantCulture)
            $pages = @($lines | ForEach-Object {
                if ($_ -match "texture override .*/retexture/Lvl-0$scene/(page_\d+\.png) \(4x\)") { $Matches[1] }
            } | Sort-Object -Unique).Count
            if ($pages -ne $expected -or ($lines -match 'HD atlas unavailable') -or
                ($hd -and !($lines -match 'HD atlas staging completed before scene draw pages=[1-9]'))) {
                throw "Expected $expected x4 pages and GPU uploads, got $pages. Inspect $log"
            }
        }
        $start = $lines.Count
        # Both KGSL counters are cumulative microseconds for the entire device.
        $samples = @(Invoke-QuestAdb @('shell',"cat $kgsl/gpubusy_accum; for i in `$(seq 1 $Seconds); do sleep 1; cat $kgsl/devfreq/cur_freq; done; cat $kgsl/gpubusy_accum"))
        $mem = @(Invoke-QuestAdb @('shell','dumpsys','meminfo',$package))
        $mem | Set-Content "$out\$id.mem"
        $samples | Set-Content "$out\$id.kgsl"
        $period = @(Get-Content $log | Select-Object -Skip $start)
        $rates = @($period | ForEach-Object { if ($_ -match $focused) { [double]::Parse($Matches[1],[cultureinfo]::InvariantCulture) } })
        if ($rates.Count -lt [math]::Floor($Seconds / 2) - 1 -or
            ($period -match "Quest scene=(?!$scene )|Quest projection focused=0|Fatal signal|FATAL EXCEPTION|xrEndFrame failed|Session state changed: [^5]|fallback=black") -or
            ($world -and (!($period -match $pass) -or ($period -match 'CRT=1')))) {
            throw "Unstable scene or focus. Discard sample $log"
        }
        if ($samples.Count -ne $Seconds+2 -or $samples[0] -notmatch '^\s*(\d+)\s+(\d+)\s*$') { throw 'Missing KGSL counters' }
        $busy = [long]$Matches[1]
        $total = [long]$Matches[2]
        if ($samples[-1] -notmatch '^\s*(\d+)\s+(\d+)\s*$') { throw 'Missing final counters' }
        $busy = [long]$Matches[1] - $busy
        $total = [long]$Matches[2] - $total
        if ($total -le 0 -or $busy -lt 0 -or $busy -gt $total) { throw 'Invalid counter delta' }
        if (($mem -join ' ') -notmatch 'TOTAL PSS:\s+(\d+)\s+TOTAL RSS:\s+(\d+)') { throw 'Missing PSS' }
        $pss = [long]$Matches[1]
        if (($mem -join ' ') -notmatch 'Graphics:\s+(\d+)') { throw 'Missing graphics memory' }
        $result = [pscustomobject]@{
            Mode = $mode
            LoadMs = $loadMs
            Pages4x = $pages
            Scene = $scene
            Samples = $count
            Scale = $scale
            GraphicsMiB = [math]::Round([long]$Matches[1]/1024,2)
            PssMiB = [math]::Round($pss/1024,2)
            DeviceGpuBusyPct = [math]::Round(100*$busy/$total,2)
            MeanMHz = [math]::Round(($samples[1..$Seconds] | Measure-Object -Average).Average/1e6,1)
            MeanPairsPerSec = [math]::Round(($rates | Measure-Object -Average).Average,2)
        }
        $result | Export-Csv "$out\$id.csv" -NoTypeInformation
        $result | Format-List
    } finally {
        if ($reader) {
            if (!$reader.HasExited) { $reader.Kill() }
            $reader.WaitForExit()
            $reader.Dispose()
        }
        # Never leave the player in a disposable save directory after a run.
        if ((Test-Path $log) -and (Select-String -Quiet -Path $log -Pattern "Activity start run=$id")) {
            Invoke-QuestAdb @('shell','am','force-stop',$package)
        }
        Invoke-QuestAdb @('shell','run-as',$package,'rm',"$dir/$mode")
    }
}
