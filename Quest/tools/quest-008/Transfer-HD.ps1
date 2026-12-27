[CmdletBinding(SupportsShouldProcess)]
param(
    [Parameter(Mandatory,ParameterSetName="Reference")][string]$PackRoot,
    [Parameter(Mandatory,ParameterSetName="Generated")][string]$GeneratedPack,
    [Parameter(Mandatory,ParameterSetName="Generated")][string]$Recipe,
    [Parameter(Mandatory,ParameterSetName="Classic")][string]$ClassicPack,
    [Parameter(Mandatory,ParameterSetName="Classic")][ValidatePattern('^files/incoming-textures-[a-f0-9]{32}$')][string]$ClassicStage,
    [switch]$Repair,
    [switch]$VerifyOnly,
    [string]$Serial, [string]$AndroidSdk = "$env:LOCALAPPDATA\Android\Sdk"
)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\..\quest-000\QuestDevice.ps1"
$hashes = [Collections.Generic.Dictionary[string,string]]::new([StringComparer]::Ordinal)
if ($ClassicPack) {
    if($Repair -or $VerifyOnly){throw 'Use a fresh staging directory'}
    $source = (Resolve-Path -LiteralPath $ClassicPack).Path
    $manifest = Get-Content -LiteralPath (Join-Path $source 'pack.json') -Raw -Encoding UTF8 | ConvertFrom-Json
    if($manifest.schema -ne 2 -or $manifest.type -ne 'textures'){throw 'Expected Classic texture manifest'}
    foreach($entry in $manifest.files.PSObject.Properties){
        if($entry.Name -cnotmatch '^retexture/[A-Za-z0-9-]+/page_[0-9]{2}\.png$' -or
           $entry.Value.sha256 -cnotmatch '^[a-f0-9]{64}$'){throw 'Unexpected atlas'}
        $hashes.Add($entry.Name,$entry.Value.sha256)
    }
} elseif ($GeneratedPack) {
    $source = (Resolve-Path -LiteralPath $GeneratedPack).Path
    $plan = Get-Content -Raw -Encoding UTF8 -LiteralPath $Recipe | ConvertFrom-Json
    $metadata = Get-Content -Raw -LiteralPath "$source\pack.json" | ConvertFrom-Json
    if ($metadata.method -ne 'anime-hdv01-x4' -or $metadata.source_key -ne $plan.source_key) {throw 'Wrong pack'}
    foreach ($entry in $plan.atlases.PSObject.Properties) {
        if ($entry.Name -cnotmatch '^retexture/[A-Za-z0-9-]+/page_[0-9]{2}\.png$') {throw 'Unexpected atlas path'}
        $hashes.Add($entry.Name,$entry.Value)
    }
} else {
    $manifest = Join-Path $PackRoot 'manifests\HD-v0.1.json'
    $source = Join-Path $PackRoot 'candidates\HD-v0.1'
    if ((Get-FileHash -LiteralPath $manifest).Hash -ne '95E9C7CCC68B394DB46A62DE358A939934623731260338936C7D7378791CC114') {
        throw 'Expected the approved HD-v0.1 manifest'
    }
    $approved = Get-Content -Raw -Encoding UTF8 -LiteralPath $manifest | ConvertFrom-Json
    foreach ($entry in $approved.files.PSObject.Properties) {
        if ($entry.Value.role -ne 'atlas') { continue }
        if ($entry.Name -cnotmatch '^retexture/[A-Za-z0-9-]+/page_[0-9]{2}\.png$') { throw 'Unexpected atlas path' }
        $hashes.Add($entry.Name, $entry.Value.sha256)
    }
}
if ($hashes.Count -ne 289) { throw 'Incomplete manifest' }
$tree = Join-Path $source 'retexture'
$files = @(Get-ChildItem -LiteralPath $tree -File -Force -Recurse)
if ($files.Count -ne $hashes.Count) { throw 'Unexpected local file count' }
foreach ($file in $files) {
    $name = $file.FullName.Substring((Resolve-Path $source).Path.Length + 1).Replace('\','/')
    if (!$hashes.ContainsKey($name) -or (Get-FileHash -LiteralPath $file.FullName).Hash -ne $hashes[$name]) {
        throw "Local content mismatch $name"
    }
}
Write-Host "HD-v0.1, $($files.Count) PNGs, $(($files | Measure-Object Length -Sum).Sum) bytes"
Select-QuestDevice $Serial
$package = 'org.sheepdogvr.original'
$target = if($ClassicStage){$ClassicStage}else{'files/hd-v0.1'}
function Invoke-HdPrivateShell([string]$Command) {
    Invoke-QuestAdb @('shell',"run-as $package sh -c '$Command'")
}
function Test-HdAtlasTree([string]$Directory) {
    $lines = @(Invoke-HdPrivateShell "cd $Directory && find retexture -type f -print0 | xargs -0 sha256sum")
    $seen = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach ($line in $lines) {
        if ($line -notmatch '^([a-f0-9]{64})\s+(.+)$') { throw 'Invalid checksum response' }
        $name = $Matches[2]
        if (!$seen.Add($name) -or !$hashes.ContainsKey($name) -or $hashes[$name] -ne $Matches[1]) {
            throw "Device content mismatch $name"
        }
    }
    if ($seen.Count -ne $hashes.Count) { throw 'Incomplete device tree' }
    Write-Host "Verified $($seen.Count) exact paths and SHA-256 hashes"
}
if ((Invoke-HdPrivateShell "if test -e $target; then echo yes; else echo no; fi") -eq 'yes') {
    try { Test-HdAtlasTree $target; return }
    catch { if (!$Repair -or $VerifyOnly) {throw} }
}
if ($VerifyOnly) { throw 'HD pack absent' }
if (!$PSCmdlet.ShouldProcess($package,'Install verified HD-v0.1 PNGs in private storage')) { return }
$id = [guid]::NewGuid().ToString('N')
$stage = "files/incoming-hd-$id"
$remote = "/data/local/tmp/sdw-q008-$id"
Invoke-HdPrivateShell "mkdir -p files && mkdir $stage"
Invoke-QuestAdb @('shell',"mkdir -m 700 $remote")
try {
    Invoke-QuestAdb @('push','-Z',$tree,"$remote/")
    Invoke-QuestAdb @('shell',"cd $remote && tar -cf - retexture | run-as $package tar -xf - -C $stage")
    Write-Host 'TRANSFER 94'
    Test-HdAtlasTree $stage
    if ($Repair) {
        $old = "files/backup-$([guid]::NewGuid().ToString('N'))"
        Invoke-HdPrivateShell "if test -e files/hd-v0.1; then mv files/hd-v0.1 $old && (mv $stage files/hd-v0.1 || { mv $old files/hd-v0.1; exit 1; }); else mv $stage files/hd-v0.1; fi"
    } else {
        Invoke-HdPrivateShell "test ! -e $target && mv $stage $target"
    }
    Write-Host 'HD-v0.1 activated in private storage'
} finally {
    if ($remote -cmatch '^/data/local/tmp/sdw-q008-[a-f0-9]{32}$') {
        Invoke-QuestAdb @('shell',"test ! -L $remote && test -d $remote && rm -r -- $remote")
    }
}
