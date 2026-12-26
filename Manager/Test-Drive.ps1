param([Parameter(Mandatory)][string]$Fixture)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot\..").Path
$base=(Resolve-Path "$root\out\manager-tests").Path+'\'
if (!(Resolve-Path -LiteralPath $Fixture).Path.StartsWith($base,[StringComparison]::OrdinalIgnoreCase)){throw 'Use an isolated fixture'}
$dir=New-Item -ItemType Directory "$Fixture\drive-$([guid]::NewGuid().ToString('N'))"
$drive=@('S:','T:','U:','V:')|Where-Object {![IO.Directory]::Exists("$_\") -and !([IO.DriveInfo]::GetDrives().Name -contains "$_\")}|Select-Object -First 1
if(!$drive){throw 'No free test drive letter'}
subst.exe $drive $dir.FullName
if($LASTEXITCODE){throw 'SUBST failed'}
try {
    $app="$root\out\Manager\1.1.0"
    $a=[Reflection.Assembly]::LoadFile("$app\SheepDogVR-Manager.exe")
    $e=[Activator]::CreateInstance($a.GetType('SheepDogVR.Engine'),[object[]]@("$Fixture\state","$Fixture\windows-test",$app))
    $e.SelectLocation('PCVR',"$drive\PC VR $([char]0xE9)dition")
    $e.WindowsInstall($false)
    if(!$e.Pc.StartsWith($drive) -or $e.PcVersion -ne 'v1.1.6-rc.6'){throw 'Install'}
    $e.WindowsInstall($true)
    if(!$e.Pc.StartsWith($drive)){throw 'Repair'}
    $e.SelectLocation('PCVR',"$Fixture\moved back")
    if(!$e.Pc.StartsWith($Fixture) -or !$e.HdReady){throw 'Move'}
    "PASS secondary logical drive $drive install, repair and move to $([IO.Path]::GetPathRoot($Fixture))"
} finally {
    subst.exe $drive /D
}
