param(
    [string]$AndroidSdk = "$env:LOCALAPPDATA\Android\Sdk",
    [string]$Serial,
    [switch]$Manual
)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\..\quest-000\QuestDevice.ps1"
Select-QuestDevice $Serial
$out = (Resolve-Path "$PSScriptRoot\..\..\build-quest-003").Path
$run = if ($Manual) { 'manual' } else { (Get-Content "$out\latest-run.txt" -Raw).Trim() }
if ($run -notmatch '^(manual|[a-f0-9]{32})$') { throw 'Invalid run ID' }
$lines = @(Invoke-QuestAdb @('logcat','-d','-v','threadtime','SDW-Q003:V','SDL:V','SDL/APP:V','SDL/ERROR:V','SDL/GPU:V','SDL/VIDEO:V','SDL/AUDIO:V','DEBUG:F','AndroidRuntime:E','libc:F','*:S'))
$start = -1
for ($i=0; $i -lt $lines.Count; $i++) {
    if ($lines[$i] -match "^\S+\s+\S+\s+(\d+)\s+\d+\s+I\s+SDW-Q003\s*:\s+Activity start run=$run\s*$") {
        $start = $i
        $processId = $Matches[1]
    }
}
if ($start -lt 0) {
    $lines | Select-String 'org\.sheepdogvr\.original|SDW-Q003' | Select-Object -Last 12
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
$trace | Select-String 'SDW-Q003|Read MLT|SDL GPU|Vulkan|FATAL|Fatal signal|UnsatisfiedLinkError|SheepD3D:' | ForEach-Object Line
if ($trace -match 'FATAL EXCEPTION|Fatal signal|UnsatisfiedLinkError') { throw 'Crash or load failure' }
if (!($trace -match 'Catalog loaded References/GREET_txt.BSM')) { throw 'No catalog success in trace' }
if (!($trace -match 'Render_CreateDevice OK')) { Write-Warning 'GPU creation not confirmed. Inspect last stage.' }
if ($trace -match 'Game_Main returned [1-9]') { Write-Warning 'Engine returned an error. Inspect preceding messages.' }
