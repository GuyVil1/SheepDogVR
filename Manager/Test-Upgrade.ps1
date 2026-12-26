param([switch]$Online)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot\..").Path
$dir=(New-Item -ItemType Directory "$root\out\manager-tests\$([guid]::NewGuid().ToString('N'))").FullName
$app="$root\out\Manager\1.1.0"
$exe="$dir\SheepDogVR-Manager.exe"
$old="$root\out\Manager\1.0.1\SheepDogVR-Manager.exe"
Copy-Item $old $exe
$assembly=[Reflection.Assembly]::LoadFile($exe)
$type=$assembly.GetType('SheepDogVR.Engine',$true)
$engine=[Activator]::CreateInstance($type,[object[]]@("$dir\state","$dir\profile",$dir))
$engine.Language($true)
if($Online){
    $engine.Check()
} else {
    $entry=[Activator]::CreateInstance($assembly.GetType('SheepDogVR.Engine+Entry'))
    $entry.tag_name='manager-v1.1.0'
    $raw=[IO.File]::ReadAllBytes("$app\catalog.json")
    $record=Get-Content "$app\catalog.json" -Raw | ConvertFrom-Json
    $entry.assets=@(foreach($name in 'PCVR','Quest','Manager'){
        $asset=[Activator]::CreateInstance($assembly.GetType('SheepDogVR.Engine+Asset'))
        $asset.name=$record.$name.file
        $asset.size=$record.$name.bytes
        $asset.digest="sha256:"+$record.$name.sha256.ToLowerInvariant()
        $asset
    })
    $engine.ApplyCatalog($entry,$raw)
    Copy-Item "$app\SheepDogVR-Manager.exe" "$dir\state\$($record.Manager.sha256)-SheepDogVR-Manager.exe"
}
if(!$engine.HasUpdate){throw 'Update not detected'}
$engine.Upgrade()
if((Get-FileHash $exe).Hash -ne (Get-FileHash "$app\SheepDogVR-Manager.exe").Hash){throw 'Upgrade hash'}
if((Get-FileHash "$exe.*.bak").Hash -ne (Get-FileHash $old).Hash){throw 'Rollback hash'}
if((Get-Content "$dir\state\language" -Raw) -ne 'en'){throw 'Preferences'}
"PASS Manager 1.0.1 -> 1.1.0 online=$Online, previous binary and preferences retained"
