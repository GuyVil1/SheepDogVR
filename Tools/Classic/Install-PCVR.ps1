#requires -Version 5.1
[CmdletBinding()]
param([string]$Destination="$env:LOCALAPPDATA\SheepDogVR\Classic", [switch]$Launch)
$ErrorActionPreference='Stop'
$root=$PSScriptRoot
$checked=@{}
foreach($line in Get-Content -LiteralPath "$root\package.sha256"){
 if($line -cnotmatch '^([a-f0-9]{64}) \*([A-Za-z0-9_./ -]+)$'){throw 'Invalid package manifest'}
 $hash=$Matches[1];$name=$Matches[2]
 if($name -match '(^/|(^|/)\.\.(/|$))' -or $checked.ContainsKey($name)){throw 'Invalid path'}
 $path=Join-Path $root $name
 if((Get-FileHash -LiteralPath $path).Hash -ne $hash){throw "Invalid file: $name"}
 $checked[$name]=$hash
}
if(!$checked['runtime/upscale/catalog.py'] -or !$checked['runtime/python/python.exe']){throw 'Missing Classic tools'}
if(!$checked['SheepDogVR.exe'] -or !$checked['runtime/SheepD3D.exe']){throw 'Missing PCVR binaries'}
if(Get-Process -Name SheepDogVR,SheepD3D,SheepLauncher -ErrorAction SilentlyContinue){throw 'Fermez le jeu et le lanceur.'}
$destination=[IO.Path]::GetFullPath($Destination)
$id=$checked['SheepDogVR.exe'].Substring(0,12)
$target=Join-Path $destination "PCVR-$id"
if(Test-Path -LiteralPath $target){
 foreach($name in $checked.Keys){
  if((Get-FileHash -LiteralPath (Join-Path $target $name)).Hash -ne $checked[$name]){throw "Installation differente, conservée. Choisir un autre dossier : $target"}
 }
}else{
 $stage=Join-Path $destination ("incoming-"+[guid]::NewGuid().ToString('N'))
 New-Item -ItemType Directory -Path $stage -Force|Out-Null
 foreach($name in $checked.Keys){
  $file=Join-Path $stage $name
  [IO.Directory]::CreateDirectory((Split-Path -Parent $file))|Out-Null
  Copy-Item -LiteralPath (Join-Path $root $name) -Destination $file
  if((Get-FileHash -LiteralPath $file).Hash -ne $checked[$name]){throw "Copy failed: $name"}
 }
 Copy-Item -LiteralPath "$root\package.sha256" -Destination $stage
 [IO.Directory]::Move($stage,$target)
}
foreach($type in 'audio','textures','enhanced'){
 [IO.Directory]::CreateDirectory("$env:LOCALAPPDATA\SheepDogVR\windows-test\packs\$type")|Out-Null
}
Write-Host "PCVR : $target\SheepDogVR.exe"
if($Launch){Start-Process -FilePath "$target\SheepDogVR.exe" -WorkingDirectory $target}
