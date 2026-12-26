param(
    [string]$AndroidSdk = "$env:LOCALAPPDATA\Android\Sdk",
    [string]$Serial,
    [switch]$Manual
)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\..\quest-000\QuestDevice.ps1"
Select-QuestDevice $Serial
$out = (Resolve-Path "$PSScriptRoot\..\..\build-quest-002").Path
$run = if ($Manual) { 'manual' } else { (Get-Content "$out\latest-run.txt" -Raw).Trim() }
if ($run -notmatch '^(manual|[a-f0-9]{32})$') { throw 'Invalid run ID' }
$lines = @(Invoke-QuestAdb @('logcat','-d','-v','threadtime','SDW-Q002:V','SDL:V','AndroidRuntime:E','libc:F','*:S'))
$start = -1
for ($i=0; $i -lt $lines.Count; $i++) {
    if ($lines[$i] -match "^\S+\s+\S+\s+(\d+)\s+\d+\s+I\s+SDW-Q002\s*:\s+Activity start run=$run\s*$") {
        $start = $i
        $processId = $Matches[1]
    }
}
if ($start -lt 0) {
    $lines | Select-String 'org\.sheepdogvr\.bootstrap|SDW-Q002' | Select-Object -Last 12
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
$trace | Select-String 'SDW-Q002|FATAL|Fatal signal|UnsatisfiedLinkError' | ForEach-Object Line
$expected = @('Libraries loaded','Dispatch SDL_main','SDL_main entered','Private storage read/write/delete OK',
    'Game_Main entered','Options and paths initialized','Original data missing or invalid: References/GREET_txt.BSM',
    'Game_Main returned 2','Native return=2','Activity destroyed')
$step = 0
foreach ($line in $trace) {
    if ($step -lt $expected.Count -and $line.Contains("SDW-Q002") -and $line.Contains($expected[$step])) { $step++ }
}
if ($trace -match 'FATAL EXCEPTION|Fatal signal|UnsatisfiedLinkError') { throw 'Crash or load failure' }
if ($step -lt $expected.Count) { throw "Trace incomplete. Expected: $($expected[$step])" }
Write-Host 'Game_Main executed and returned after missing data. Activity destroyed.'
