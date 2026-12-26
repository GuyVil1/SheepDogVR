[CmdletBinding()]
param([Parameter(Mandatory)][ValidateSet('Quest','PCVR')][string]$Edition)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path "$PSScriptRoot\..").Path
$versions = Get-Content "$PSScriptRoot\versions.json" -Raw | ConvertFrom-Json
$v = $versions.$Edition
$Edition = $v.edition
$dest = Join-Path $root "out\$Edition\$($v.version)"
$src = Join-Path $root $v.source
$hash = (Get-FileHash -LiteralPath $src -Algorithm SHA256).Hash
if (Test-Path -LiteralPath $dest) {throw "Keep existing output intact. Archive $dest before repeating."}
New-Item -ItemType Directory -Path $dest | Out-Null
$out = Join-Path $dest $v.file
Copy-Item -LiteralPath $src -Destination $out
if ((Get-FileHash -LiteralPath $out).Hash -ne $hash) {throw 'Copy verification failed'}
[ordered]@{
    schema = 1
    edition = $Edition
    version = $v.version
    architecture = $v.architecture
    baseline = $v.baseline
    file = $v.file
    bytes = (Get-Item -LiteralPath $out).Length
    sha256 = $hash
} | ConvertTo-Json | Set-Content "$dest\manifest.json" -Encoding ASCII
"$hash *$($v.file)" | Set-Content "$dest\SHA256SUMS.txt" -Encoding ASCII
Get-Content "$dest\manifest.json"
