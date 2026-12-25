#requires -Version 5.1
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string] $WindowsArchive,
    [Parameter(Mandatory = $true)][string] $ModelArchive,
    [Parameter(Mandatory = $true)][string] $OpenMpDll,
    [Parameter(Mandatory = $true)][string] $Destination
)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem

function Require-Sha256([string] $Path, [string] $Expected) {
    if ((Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash -ne $Expected) {
        throw "Empreinte invalide pour le composant Anime : $Path"
    }
}

function Copy-Entry([IO.Compression.ZipArchive] $Archive, [string] $Name, [string] $Target, [string] $Hash) {
    $entry = $Archive.GetEntry($Name)
    if ($null -eq $entry) { throw "Fichier absent de l'archive Anime : $Name" }
    [IO.Compression.ZipFileExtensions]::ExtractToFile($entry, $Target, $false)
    Require-Sha256 $Target $Hash
}

$windowsZip = (Resolve-Path -LiteralPath $WindowsArchive).ProviderPath
$modelZip = (Resolve-Path -LiteralPath $ModelArchive).ProviderPath
$openMp = (Resolve-Path -LiteralPath $OpenMpDll).ProviderPath
$openMpHash = '55aba23cdcd6484fbb06f4155b8ca75adfce7a881f10afd0c49457165e677164'
Require-Sha256 $windowsZip '1bbbdb12d470af80b035c773682e144c6c2f6ece9210832a289af0a48ce3fa9a'
Require-Sha256 $modelZip 'abc02804e17982a3be33675e4d471e91ea374e65b70167abc09e31acb412802d'
Require-Sha256 $openMp $openMpHash

if (Test-Path -LiteralPath $Destination) { throw "Dossier Anime deja existant : $Destination" }
$models = Join-Path $Destination 'models'
New-Item -ItemType Directory -Path $models -Force | Out-Null
$recipe = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'hd-v01-recipe.json') -Raw | ConvertFrom-Json

$archive = [IO.Compression.ZipFile]::OpenRead($windowsZip)
try {
    $exe = 'realesrgan-ncnn-vulkan.exe'
    Copy-Entry $archive "realesrgan-ncnn-vulkan-v0.2.0-windows/$exe" (Join-Path $Destination $exe) $recipe.engine_sha256
} finally { $archive.Dispose() }

$archive = [IO.Compression.ZipFile]::OpenRead($modelZip)
try {
    foreach ($weight in $recipe.model_files.PSObject.Properties) {
        Copy-Entry $archive ('models/' + $weight.Name) (Join-Path $models $weight.Name) $weight.Value
    }
} finally { $archive.Dispose() }

Copy-Item -LiteralPath $openMp -Destination (Join-Path $Destination 'vcomp140.dll')
