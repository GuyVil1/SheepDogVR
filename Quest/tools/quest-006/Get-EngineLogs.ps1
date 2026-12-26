param(
    [string]$AndroidSdk = "$env:LOCALAPPDATA\Android\Sdk",
    [string]$Serial,
    [switch]$Manual
)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\..\quest-000\QuestDevice.ps1"
Select-QuestDevice $Serial
$out = (Resolve-Path "$PSScriptRoot\..\..\build-quest-008").Path
$run = if ($Manual) { 'manual' } else { (Get-Content "$out\latest-run.txt" -Raw).Trim() }
if ($run -notmatch '^(manual|[a-f0-9]{32})$') { throw 'Invalid run ID' }
$lines = @(Invoke-QuestAdb @('logcat','-d','-v','threadtime','SDW-Q006:V','SDL:V','SDL/APP:V','SDL/ERROR:V','SDL/GPU:V','SDL/VIDEO:V','SDL/AUDIO:V','DEBUG:F','AndroidRuntime:E','libc:F','*:S'))
if (!$Manual -and (Test-Path -LiteralPath "$out\$run.tmp")) {
    $capture = @(Get-Content -LiteralPath "$out\$run.tmp")
    if ($capture -match "Activity start run=$run") {
        $lines = $capture
    }
    Remove-Item -LiteralPath "$out\$run.tmp"
} elseif (!$Manual -and (Test-Path "$out\logs\$run.log") -and !($lines -match "Activity start run=$run")) {
    $lines = @(Get-Content "$out\logs\$run.log")
}
$start = -1
for ($i=0; $i -lt $lines.Count; $i++) {
    if ($lines[$i] -match "^\S+\s+\S+\s+(\d+)\s+\d+\s+I\s+SDW-Q006\s*:\s+Activity start run=$run\s*$") {
        $start = $i
        $processId = $Matches[1]
    }
}
if ($start -lt 0) {
    $lines | Select-String 'org\.sheepdogvr\.original|SDW-Q006' | Select-Object -Last 12
    throw "No matching activity start for $run. Check headset focus, wake state and USB."
}
$trace = @(foreach ($line in $lines[$start..($lines.Count-1)]) {
    if ($line -match "^\S+\s+\S+\s+$processId\s+") {
        if ($line -match 'Activity start run=' -and $line -notmatch "run=$run") {break}
        $line
    }
})
New-Item -ItemType Directory -Force "$out\logs" | Out-Null
$trace | Set-Content "$out\logs\$run.log" -Encoding UTF8
$trace | Select-String 'POLISH-|Q009 |Q008 |Q007 MSAA|HD atlas|texture override|Touch OpenXR|Touch: profile|VR resume|VR restart|VR startup|Quest |Session state|Created swapchain|OpenXR runtime|native world:|SDW-Q006|Read MLT|SDL GPU|Vulkan|FATAL|Fatal signal|UnsatisfiedLinkError|SheepD3D:' | ForEach-Object Line
if ($trace -match 'FATAL EXCEPTION|Fatal signal|UnsatisfiedLinkError|XR ERROR') {throw 'Native or XR failure'}
if ($trace -match 'Stereo RC6') {
    foreach ($step in 'Game_Main entered','Game systems initialized','OpenXR runtime','Session state changed: 5','Created swapchain 0','Created swapchain 1','Quest XYZ SPIR-V','Oculus Touch actions attached','Quest projection focused=1 views=2 pairs=[1-9].*result=0') {
        if (!($trace -match $step)) {throw "Missing evidence: $step"}
    }
    if ($trace -match 'GPU rendering suspended|xrEndFrame failed') {throw 'Stereo failure'}
} elseif ($trace -match 'Android 2D XR disabled') {
    if (!($trace -match 'first 120 frames')) {throw 'No 2D frame evidence yet'}
} else {
    if ($trace -match 'XR panel enabled') {
        foreach ($marker in 'Game_Main entered','XR engine source','Game systems initialized','first 120 frames: [1-9]') {
            if (!($trace -match $marker)) {throw "Missing engine evidence: $marker"}
        }
    } elseif (!($trace -match 'XR bootstrap only')) {throw 'No XR mode identified'}
    foreach ($step in 'XR instance','XR system','XR session created','XR swapchain','XR state=READY','XR state=FOCUSED','XR frame loop started','XR loop focused=1') {
        if (!($trace -match $step)) {throw "Missing evidence: $step"}
    }
    $rates = @()
    foreach ($line in $trace) {
        if ($line -match 'XR state=') { $rates = @() }
        if ($line -match 'XR loop focused=1 .*fps=([0-9.]+)') {
            $rates += [double]::Parse($Matches[1], [Globalization.CultureInfo]::InvariantCulture)
        }
    }
    if ($rates.Count -lt 3) {throw 'Need at least three consecutive focused samples. Keep headset awake.'}
    $stats = $rates | Measure-Object -Minimum -Maximum
    Write-Host "Focused quad submissions ($($stats.Count) intervals): $($stats.Minimum) to $($stats.Maximum) fps"
    if ($stats.Minimum -lt 60) { throw 'Below 60 quad submissions per second' }
}
