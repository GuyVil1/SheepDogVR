# Host-only transport test. Never contacts a device.
param([Parameter(Mandatory)][string]$Fixture)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot\..").Path
$base=(Resolve-Path "$root\out\manager-tests").Path+'\'
if (!(Resolve-Path -LiteralPath $Fixture).Path.StartsWith($base,[StringComparison]::OrdinalIgnoreCase)){throw 'Use a disposable test folder'}
$core=(Get-ChildItem "$Fixture\state\core-*" -Directory)[0].FullName
$stage="$Fixture\simulation-$([guid]::NewGuid().ToString('N'))"
Copy-Item $core $stage -Recurse
$game=Get-Content "$Fixture\state\source.txt" -Raw
$pack=(Get-ChildItem "$(Get-Content "$Fixture\state\HD.location" -Raw)\upscale*" -Directory | Where-Object Name -NotMatch '\.old-' | Select-Object -First 1).FullName
$apk=(Get-ChildItem "$Fixture\state\*.apk" -File)[0].FullName
$mockApk=(Get-FileHash $apk).Hash
$mockOriginal=@(foreach($f in Get-ChildItem $game -File -Recurse){
    "$( (Get-FileHash -LiteralPath $f.FullName).Hash )  ./$($f.FullName.Substring($game.Length+1).Replace('\','/'))"
})
$mockHd=@(foreach($f in Get-ChildItem "$pack\retexture" -File -Recurse){
    "$( (Get-FileHash -LiteralPath $f.FullName).Hash )  $($f.FullName.Substring($pack.Length+1).Replace('\','/'))"
})
$trace=[Collections.Generic.List[string]]::new()
$fake=@'
function Select-QuestDevice($s){$script:QuestSerial='fixture'}
function Invoke-QuestAdb([string[]]$Arguments){
    $line=$Arguments -join ' '
    $trace.Add($line)
    switch -Wildcard ($line) {
        'shell pm uninstall -k *' {return 'Success'}
        'uninstall *' {return 'Success'}
        '*base64 Progress.dat*' {return 'U0RXS0FCQw=='}
        '*sha256sum Progress.dat*' {return $mockSave}
        'install -r *' {return 'Success'}
        'shell pm path *' {return 'package:/data/app/~~example/org.sheepdogvr.original-ab/base.apk'}
        'shell sha256sum *' {return "$mockApk  /data/app/fixture/base.apk"}
        '*if test -d files/original*' {return $exists}
        '*if test -e files/hd-v0.1*then echo*' {return $exists}
        '*cd files/original && find*' {return 'invalid'}
        '*cd files/hd-v0.1 && find*' {return 'invalid'}
        '*find retexture *' {return $mockHd}
        '*find . *' {return $mockOriginal}
        'shell am start *' {return 'Status: ok'}
        'shell pm list packages *' {return 'package:org.sheepdogvr.original'}
        'shell dumpsys *' {return 'versionName=0.0.9-polish.3'}
    }
}
'@
[IO.File]::WriteAllText("$stage\quest-000\QuestDevice.ps1",$fake)
$params=@{AndroidSdk=$stage;Apk=$apk;Game=$game;Pack=$pack}
$exists='no'
& "$stage\Deploy.ps1" -Action Detect @params
& "$stage\Deploy.ps1" -Action Install @params
if(!($trace -like '*mv *files/original*') -or !($trace -like '*mv *files/hd-v0.1*')){throw 'Missing activation'}
& "$stage\Deploy.ps1" -Action Play @params
$exists='yes'
$trace.Clear()
& "$stage\Deploy.ps1" -Action Repair @params
if(@($trace -like '*backup-*').Count -ne 2){throw 'Backup expected'}
$exists='no'
$trace.Clear()
$mockHd[0]='invalid'
$failed=$false
try{& "$stage\Deploy.ps1" -Action Install @params}catch{if($_ -match 'Invalid checksum response'){$failed=$true}else{throw}}
if(!$failed -or ($trace -like '*mv *files/hd-v0.1*')){throw 'HD mismatch not contained'}
if($trace -like '*uninstall*'){throw 'Automatic uninstall'}
$testSave="$stage\save.dat"
[IO.File]::WriteAllBytes("$stage\expected",[Convert]::FromBase64String('U0RXS0FCQw=='))
$mockSave=(Get-FileHash "$stage\expected").Hash
& "$stage\Deploy.ps1" -Action Backup -SaveFile $testSave @params
& "$stage\Deploy.ps1" -Action Restore -SaveFile $testSave @params
& "$stage\Deploy.ps1" -Action KeepData @params
& "$stage\Deploy.ps1" -Action Remove @params
if(!($trace -like '*backup-*') -or !($trace -like 'shell pm uninstall -k *') -or !($trace -like 'uninstall *')){throw 'Maintenance trace'}
Write-Host 'PASS simulated save and uninstall commands'
Write-Host 'PASS simulated ADB only - install, launch, repair, corrupt atlas rejection'
