#requires -Version 5.1
[CmdletBinding()]
param(
 [Parameter(Mandatory)][string]$GameDir,
 [string]$AndroidSdk="$env:LOCALAPPDATA\Android\Sdk",
 [string]$Serial,
 [string]$Packs="$PSScriptRoot\packs",
 [switch]$PacksOnly,
 [switch]$GenerateHD,
 [switch]$PrepareOnly
)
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
$apk='SheepDogVR-0.0.9-classic.4-arm64.apk'
if(!$checked[$apk]){throw 'APK missing'}
$GameDir=(Resolve-Path -LiteralPath $GameDir).Path
$id=[guid]::NewGuid().ToString('N')
$result=Join-Path $env:TEMP "sdw-packs-$id.json"
$verb=if($GenerateHD){'generate'}else{'resolve'}
& "$root\runtime\python\python.exe" -I -B "$root\runtime\upscale\catalog.py" $verb --game $GameDir --root $Packs --target quest --out $result
if($LASTEXITCODE){throw 'Validation des packs impossible'}
$catalog=Get-Content -LiteralPath $result -Raw -Encoding UTF8 | ConvertFrom-Json
Write-Host "Audio: $($catalog.audio.state) / Textures: $($catalog.textures.state). Journal : $result"
if($PrepareOnly){return}
. "$root\tools\quest-000\QuestDevice.ps1"
Select-QuestDevice $Serial
$device=$script:QuestSerial
if($device -notmatch '^[A-Za-z0-9._:-]+$'){throw 'Unexpected serial'}
$package='org.sheepdogvr.original'
function Invoke-ClassicShell([string]$Line) {
 Invoke-QuestAdb @('shell',"run-as $package sh -c '$Line'")
}
function Confirm-GameStopped {
 $state=Invoke-QuestAdb @('shell',"pidof $package || true")
 if($state){throw 'Fermez SheepDogVR dans le casque.'}
}
Confirm-GameStopped
if(!$PacksOnly){
 $reply=Invoke-QuestAdb @('install','-r',"$root\$apk")
 if(($reply -join ' ') -notmatch '\bSuccess\b'){throw "Installation refusée. Ne pas désinstaller. $reply"}
}
$base=@(Invoke-QuestAdb @('shell','pm','path',$package))[0] -replace '^package:',''
if($base -notmatch '^/data/app/[A-Za-z0-9_~./+=-]+/base\.apk$'){throw 'Unexpected installed package'}
$sum=Invoke-QuestAdb @('shell','sha256sum',$base)
if(($sum -split '\s+')[0] -ne $checked[$apk]){throw 'APK différent : vérifier la version. Ne pas rétrograder.'}
Confirm-GameStopped
Invoke-ClassicShell 'mkdir -p files/packs/audio files/packs/textures files/packs/enhanced'
if(!$PacksOnly){
 & "$root\tools\quest-003\Transfer-OriginalData.ps1" -GameDir $GameDir -AndroidSdk $AndroidSdk -Serial $device
}
foreach($type in 'audio','textures'){
 $item=$catalog.$type
 $live=if($type -eq 'audio'){'files/Audio'}else{'files/hd-v0.1'}
 $backup="files/packs/$type/backup-$id"
 $stage="files/incoming-$type-$id"
 $managed=Invoke-ClassicShell "if test -f $live/pack.json; then echo yes; else echo no; fi"
 if($item.state -ne 'ready'){
  if($item.state -eq 'absent' -and $managed -eq 'no'){continue}
  Confirm-GameStopped
  Invoke-ClassicShell "if test -d $live; then mv $live $backup; fi"
  Write-Host "$type : originales. Ancien contenu éventuel conservé dans $backup."
  continue
 }
 $meta=Join-Path $item.path 'pack.json'
 $sha=(Get-FileHash -LiteralPath $meta).Hash
 if($managed -eq 'yes'){
  $previous=Invoke-ClassicShell "sha256sum $live/pack.json"
  if(($previous -split '\s+')[0] -eq $sha){
   $list=@(Invoke-ClassicShell "cd $live && find . -type f -print0 | xargs -0 sha256sum")
   $expected=(Get-Content -LiteralPath $meta -Raw -Encoding UTF8|ConvertFrom-Json).files.PSObject.Properties
   $seen=[Collections.Generic.Dictionary[string,string]]::new([StringComparer]::Ordinal)
   foreach($row in $list){
    if($row -cmatch '^([a-f0-9]{64})\s+\./(.+)$'){$seen.Add($Matches[2],$Matches[1])}
   }
   if($seen.Count -eq @($expected).Count+1 -and !($expected|Where-Object {$seen[$_.Name] -ne $_.Value.sha256})){
    Write-Host "$type : déjà vérifié.";continue
   }
  }
 }
 if($type -eq 'audio'){
  & "$root\tools\quest-009\Transfer-Audio.ps1" -AudioRoot $item.path -AndroidSdk $AndroidSdk -Serial $device -ClassicStage $stage
 }else{
  & "$root\tools\quest-008\Transfer-HD.ps1" -ClassicPack $item.path -AndroidSdk $AndroidSdk -Serial $device -ClassicStage $stage
 }
 $tmp="/data/local/tmp/sdw-classic-$id-$type.json"
 try{
  Invoke-QuestAdb @('push',$meta,$tmp)
  Invoke-QuestAdb @('shell',"cat $tmp | run-as $package sh -c 'cat > $stage/pack.json'")
 }finally{
  Invoke-QuestAdb @('shell','rm','-f','--',$tmp)
 }
 $remoteHash=Invoke-ClassicShell "sha256sum $stage/pack.json"
 if(($remoteHash -split '\s+')[0] -ne $sha){throw 'Erreur de transfert du manifeste'}
 Confirm-GameStopped
 Invoke-ClassicShell "if test -e $live; then mv $live $backup && (mv $stage $live || { mv $backup $live; exit 1; }); else mv $stage $live; fi"
 Write-Host "$type : activé, sauvegarde précédente éventuelle dans $backup."
}
Write-Host 'Quest : installation vérifiée. Ouvrir SheepDogVR dans Sources inconnues.'
