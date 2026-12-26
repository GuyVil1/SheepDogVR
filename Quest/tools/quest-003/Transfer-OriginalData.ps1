[CmdletBinding(SupportsShouldProcess)]
param(
    [Parameter(Mandatory)][string]$GameDir,
    [string]$Serial,
    [string]$AndroidSdk = "$env:LOCALAPPDATA\Android\Sdk",
    [switch]$Repair,
    [switch]$VerifyOnly
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
. "$PSScriptRoot\..\quest-000\QuestDevice.ps1"
$package = 'org.sheepdogvr.original'
$source = (Get-Item -LiteralPath $GameDir).FullName.TrimEnd('\')
$rules = @{
    References = '.bsc','.bsm','.bsv'
    Levels = '.bvs','.dav','.mlt','.snd','.war','.h','.soundindex','.textindex'
    Voices = @('.wav')
    Musics = @('.wav')
    Bonus = @('.sdw')
}
$hashes = [Collections.Generic.Dictionary[string,string]]::new([StringComparer]::Ordinal)
$bytes = 0L
foreach ($folder in $rules.Keys) {
    $base = Get-Item -LiteralPath (Join-Path $source $folder)
    if ($base.Name -cne $folder -or ($base.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        throw "Unexpected folder or link: $folder"
    }
    foreach ($item in Get-ChildItem -LiteralPath $base.FullName -Recurse -Force) {
        if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) {throw 'Links not allowed in original data'}
        if ($item.PSIsContainer) {continue}
        $path = $item.FullName.Substring($source.Length+1).Replace('\','/')
        if ($item.Extension -notin $rules[$folder] -or $path -match '[\r\n]') {throw "Unexpected file: $path"}
        $hashes.Add($path,(Get-FileHash -LiteralPath $item.FullName).Hash)
        $bytes += $item.Length
    }
}
foreach ($key in 'References/GREET_txt.BSM','References/MusicVoice.BSV') {
    if (!$hashes.ContainsKey($key)) {throw "Missing $key"}
}
Write-Host "Original data: $($hashes.Count) files, $bytes bytes"
Select-QuestDevice $Serial
if ($script:QuestSerial -notmatch '^[A-Za-z0-9._:-]+$') { throw 'Unexpected ADB serial format' }

function Invoke-PrivateShell([string]$Command) {
    Invoke-QuestAdb @('shell',"run-as $package sh -c '$Command'")
}
function Test-PrivateTree([string]$Tree) {
    $rows = @(Invoke-PrivateShell "cd $Tree && find . -type f -print0 | xargs -0 sha256sum")
    if ($rows.Count -ne $hashes.Count) {throw "File count mismatch: $($rows.Count)"}
    $seen = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach ($row in $rows) {
        if ($row -notmatch '^([0-9a-f]{64})\s+\./(.+)$') {throw 'Invalid SHA-256 response'}
        $key = $Matches[2]
        if (!$seen.Add($key) -or !$hashes.ContainsKey($key) -or $hashes[$key] -ne $Matches[1]) {
            throw "Unexpected name, case or SHA-256: $key"
        }
    }
    Write-Host "Verified $($seen.Count) exact paths and SHA-256 hashes"
}

$exists = Invoke-PrivateShell 'if test -d files/original; then echo yes; else echo no; fi'
if ($exists -eq 'yes') {
    try { Test-PrivateTree 'files/original'; return }
    catch { if (!$Repair -or $VerifyOnly) {throw} }
}
if ($VerifyOnly) {throw 'No original data installed'}
if (!$PSCmdlet.ShouldProcess($package,'Stream original data to private storage and verify')) {return}
$stage = 'files/incoming-' + [guid]::NewGuid().ToString('N')
Invoke-PrivateShell "mkdir -p files && mkdir $stage"
# adb push uses the sync protocol. Only the shell can read this temporary directory.
$remote = '/data/local/tmp/sdw-q003-' + [guid]::NewGuid().ToString('N')
Invoke-QuestAdb @('shell',"mkdir -m 700 $remote")
try {
    $completed=0
    foreach ($folder in $rules.Keys) {
        Invoke-QuestAdb @('push','-Z',(Join-Path $source $folder),"$remote/")
        $completed++
        Write-Host "TRANSFER $(15+10*$completed)"
    }
    # Keep binary data on-device. run-as enters the debug app's private directory.
    Invoke-QuestAdb @('shell',"cd $remote && tar -cf - References Levels Voices Musics Bonus | run-as $package tar -xf - -C $stage")
    Write-Host 'TRANSFER 72'
    Test-PrivateTree $stage
    if ($Repair) {
        $old = "files/backup-$([guid]::NewGuid().ToString('N'))"
        Invoke-PrivateShell "if test -e files/original; then mv files/original $old && (mv $stage files/original || { mv $old files/original; exit 1; }); else mv $stage files/original; fi"
    } else {
        Invoke-PrivateShell "test ! -e files/original && mv $stage files/original"
    }
    Write-Host 'Original data activated in files/original'
} finally {
    if ($remote -cmatch '^/data/local/tmp/sdw-q003-[a-f0-9]{32}$') {
        Invoke-QuestAdb @('shell',"test ! -L $remote && test -d $remote && rm -r -- $remote")
    }
}
