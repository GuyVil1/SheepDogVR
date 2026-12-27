[CmdletBinding()]
param([string]$GitHub='gh')
$ErrorActionPreference='Stop'
$repo='GuyVil1/SheepDogVR'
$root=(Resolve-Path "$PSScriptRoot\..").Path
$version='1.1.1'
$tag="manager-v$version"
$dir="$root\out\Manager\$version"
& "$PSScriptRoot\Audit.ps1" -Version $version
$commit=git -C $root rev-parse HEAD
if ($LASTEXITCODE -or (git -C $root status --porcelain)){throw 'Expected clean checkout'}
$public=git -C $root ls-remote origin refs/heads/main
if ($LASTEXITCODE -or ($public -split '\s+')[0] -ne $commit){throw 'Publish approved source first'}
$info=& $GitHub api "repos/$repo" | ConvertFrom-Json
if($LASTEXITCODE -or !$info.private -or $info.full_name -ne $repo){throw 'Expected the private SheepDogVR repository'}
$ref=git -C $root ls-remote origin "refs/tags/$tag^{}"
if($LASTEXITCODE -or !$ref -or ($ref -split '\s+')[0] -ne $commit){throw 'Verify the annotated release tag first'}
$assets=Get-ChildItem $dir -File | ForEach-Object FullName
& $GitHub release create $tag @assets --repo $repo --verify-tag --latest=true --title "SheepDogVR Manager $version" --notes-file "$PSScriptRoot\Release.md"
if($LASTEXITCODE){throw 'Release creation failed'}
$reply=& $GitHub release view $tag --repo $repo --json assets,url | ConvertFrom-Json
if($LASTEXITCODE -or $reply.assets.Count -ne $assets.Count){throw 'Release verification failed'}
foreach($asset in $reply.assets){
    if($asset.name -notin (Get-ChildItem $dir -Name) -or $asset.digest -ne "sha256:$((Get-FileHash "$dir\$($asset.name)").Hash)"){throw "Remote SHA-256 $($asset.name)"}
}
Write-Host $reply.url
