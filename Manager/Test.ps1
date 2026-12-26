param([Parameter(Mandatory)][string]$GameDirectory,[string]$ResumeFolder,[string]$Pack)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot\..").Path
$appDir="$root\out\Manager\1.1.0"
$temp="$root\out\manager-tests\$([guid]::NewGuid().ToString('N'))"
$profile="$temp\windows-test"
$assembly=[Reflection.Assembly]::LoadFile("$appDir\SheepDogVR-Manager.exe")
$type=$assembly.GetType('SheepDogVR.Engine',$true)
$engine=[Activator]::CreateInstance($type,[object[]]@("$temp\state",$profile,$appDir))
function Assert-Result($ok,[string]$name){if(!$ok){throw $name}; Write-Host "PASS $name"}
$entry=[Activator]::CreateInstance($assembly.GetType('SheepDogVR.Engine+Entry'))
$entry.tag_name='manager-v1.1.0'
$raw=[IO.File]::ReadAllBytes("$appDir\catalog.json")
$record=Get-Content "$appDir\catalog.json" -Raw | ConvertFrom-Json
$entry.assets=@(foreach($name in 'PCVR','Quest','Manager'){
    $asset=[Activator]::CreateInstance($assembly.GetType('SheepDogVR.Engine+Asset'))
    $asset.name=$record.$name.file
    $asset.size=$record.$name.bytes
    $asset.digest="sha256:"+$record.$name.sha256.ToLowerInvariant()
    $asset
})
$engine.ApplyCatalog($entry,$raw)
Assert-Result (!$engine.HasUpdate) 'verified release catalog'
$entry.assets[1].size++
$rejected=$false
try{$engine.ApplyCatalog($entry,$raw)}catch{$rejected=$true}
Assert-Result $rejected 'reject altered catalog'
Assert-Result ($engine.Pc -eq '' -and !$engine.english) 'clean profile FR'
$engine.Language($true)
Assert-Result ($engine.L('fr','en') -eq 'en') 'English'
Assert-Result ($type::Newer('1.1.0','1.0.0')) 'Manager upgrade'
Assert-Result (!$type::Newer('v1.1.6-rc.5','v1.1.6-rc.6')) 'No PC downgrade'
$apk=$engine.Acquire('Quest')
Assert-Result ($engine.catalog['Quest'].Valid($apk) -and $engine.Pc -eq '') 'APK without PCVR'
$bad="$temp\damaged"
Set-Content $bad 'bad'
Assert-Result (!$engine.catalog['Quest'].Valid($bad)) 'reject corrupt APK'
$invalid=$false
try{$engine.Import($temp)}catch{$invalid=$true}
Assert-Result ($invalid -and !$engine.Source) 'reject missing data'
$accent="Jeux $([char]0xE9)t$([char]0xE9)"
$engine.SelectLocation('PCVR',"$temp\$accent\Windows")
$engine.SelectLocation('Original',"$temp\$accent\Sources")
$engine.SelectLocation('HD',"$temp\$accent\Anime")
$rejected=$false
try{$engine.Writable($temp,[long]::MaxValue)}catch{$rejected=$true}
Assert-Result $rejected 'low space rejection'
$rejected=$false
try{$engine.SelectLocation('PCVR',$bad)}catch{$rejected=$true}
Assert-Result $rejected 'invalid destination'
$key=$engine.Import($GameDirectory)
Assert-Result ((Test-Path "$($engine.Source)\References\GREET_txt.BSM") -and !(Test-Path "$($engine.Source)\Progress.dat")) 'private import'
if($ResumeFolder){Copy-Item -LiteralPath $ResumeFolder -Destination $engine.Location('HD') -Recurse}
if($Pack){Copy-Item -LiteralPath $Pack -Destination $engine.Pack($key) -Recurse}
$hd=$engine.Prepare($false)
Assert-Result ($engine.ValidateHD($hd,$key) -and !$engine.Pc) '289 SHA-256 without PCVR'
Write-Host "HD $hd"
$engine.WindowsInstall($false)
Assert-Result ($engine.PcVersion -eq 'v1.1.6-rc.6') 'PCVR installed'
Assert-Result ($engine.Pc.StartsWith("$temp\$accent\Windows")) 'accented destination'
$first=$engine.Pc
$engine.SelectLocation('PCVR',"$temp\PCVR moved")
$engine.SelectLocation('Original',"$temp\import moved")
$engine.SelectLocation('HD',"$temp\cache moved")
$hd=$engine.Pack($key)
Assert-Result (!(Test-Path $first) -and $engine.Pc.StartsWith("$temp\PCVR moved") -and $engine.Imported -and $engine.ValidateHD($hd,$key)) 'relocated PCVR, original and HD'
$original=$engine.Pc
New-Item -ItemType Directory -Force "$profile\save-data" | Out-Null
$sample=[byte[]](83,68,87,75,1,0,0,0,1,0,0,0,1,0,0,0,65,3,0,0,0,1,0,0,0,42)
[IO.File]::WriteAllBytes($engine.ProgressFile,$sample)
$backup=$engine.Backup($false)
$sample[-1]=41
[IO.File]::WriteAllBytes($engine.ProgressFile,$sample)
$engine.Restore($false,$backup)
Assert-Result ([IO.File]::ReadAllBytes($engine.ProgressFile)[-1] -eq 42) 'three-slot progress file restored'
Set-Content "$original\runtime\SheepD3D.exe" 'broken'
$engine.WindowsInstall($true)
Assert-Result ($engine.Pc -ne $original -and $engine.PcVersion -eq 'v1.1.6-rc.6') 'repair and retain previous folder'
Assert-Result ([IO.File]::ReadAllBytes($engine.ProgressFile)[-1] -eq 42 -and $engine.ValidateHD($hd,$key) -and $engine.catalog['Quest'].Valid($apk)) 'save HD and other edition preserved'
$again=[Activator]::CreateInstance($type,[object[]]@("$temp\state",$profile,$appDir))
Assert-Result ($again.Pc -eq $engine.Pc -and $again.english) 'offline restart'
$window=[Activator]::CreateInstance($assembly.GetType('SheepDogVR.Window'),[object[]]@($again))
Assert-Result ($window.Controls.Count -ge 15) 'Windows UI'
$window.Dispose()
Assert-Result ($engine.Pc.StartsWith("$temp\PCVR moved") -and $again.Location('HD') -eq "$temp\cache moved") 'repair keeps custom paths'
$engine.Diagnostics("$temp\health.txt","offline")
Assert-Result (!(Select-String -LiteralPath "$temp\health.txt" -SimpleMatch $temp)) 'diagnostic excludes local path'
$engine.Uninstall($false,$true)
Assert-Result (!$engine.Pc -and (Test-Path $engine.ProgressFile) -and $engine.HdReady) 'uninstall retains profile'
$engine.WindowsInstall($false)
$engine.Uninstall($false,$false)
Assert-Result (!(Test-Path $engine.ProgressFile) -and (Test-Path $backup) -and $engine.Imported -and $engine.HdReady) 'uninstall with save removal and shared data intact'
if($Pack){Assert-Result (!(Get-ChildItem "$profile\logs" -Filter anime.log -Recurse)) 'no unnecessary generation'}
Write-Host "PASS $temp"
