param([string]$Serial, [string]$AndroidSdk = "$env:LOCALAPPDATA\Android\Sdk")
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\..\quest-000\QuestDevice.ps1"
Select-QuestDevice $Serial
if ($script:QuestSerial -notmatch '^[A-Za-z0-9._:-]+$') { throw 'Unexpected serial' }
$root = (Resolve-Path "$PSScriptRoot\..\..\build-quest-005").Path
$run = (Get-Content "$root\latest-run.txt" -Raw).Trim()
if ($run -notmatch '^[0-9a-f]{32}$') {throw 'Invalid run'}
$trace = Get-Content "$root\logs\$run.log"
$out = "$root\captures\$run"
New-Item -ItemType Directory -Force $out | Out-Null
foreach ($eye in 0,1) {
    if (!($trace -match "Quest capture eye=$eye frame=180 OK")) {throw "Missing capture $eye in latest launch"}
    $name = "eye$eye.png"
    $expected = Invoke-QuestAdb @('shell','run-as','org.sheepdogvr.original','sha256sum',"files/$name")
    $proc = New-Object System.Diagnostics.Process
    $proc.StartInfo.FileName = $QuestAdb
    $proc.StartInfo.Arguments = "-s $script:QuestSerial exec-out run-as org.sheepdogvr.original cat files/$name"
    $proc.StartInfo.UseShellExecute = $false
    $proc.StartInfo.CreateNoWindow = $true
    $proc.StartInfo.RedirectStandardOutput = $true
    $stream = [IO.File]::Create("$out\$name")
    try {
        [void]$proc.Start()
        $proc.StandardOutput.BaseStream.CopyTo($stream)
        $proc.WaitForExit()
        if ($proc.ExitCode) {throw 'ADB read failed'}
    } finally { $stream.Dispose(); $proc.Dispose() }
    $hash = (Get-FileHash "$out\$name").Hash
    if ($hash -ne ($expected -split '\s+')[0]) {throw "Hash mismatch: $name"}
    Write-Host "$out\$name SHA-256 $hash"
}
