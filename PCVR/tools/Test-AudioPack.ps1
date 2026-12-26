#requires -Version 5.1
[CmdletBinding()]
param([string]$AudioDirectory="$env:LOCALAPPDATA\SheepDogVR-Audio\Audio")
$ErrorActionPreference='Stop'
$start=Join-Path $PSScriptRoot 'Start-FullPolish.ps1'
$qa='qa-'+[guid]::NewGuid().ToString('N')
$base=Join-Path $env:TEMP $qa
$opening=Join-Path $base 'Opening'
$remix=Join-Path $base 'Remastered'
New-Item -ItemType Directory -Path $opening,$remix | Out-Null
$intro='Introduction_generique_trailer.wav'
$jungle='Jungle_v1_Remastered.wav'
function Test-AudioCase([string]$Case,[string]$Expected,[string]$Folder=$base) {
    $eyes=@(& $start -Capture -Page audio -CaptureLanguage fr -AudioDirectory $Folder -Remastered 1 -TestProfile $qa)
    if($eyes.Count -ne 2){throw 'Missing eyes'}
    $log=Get-ChildItem -LiteralPath (Split-Path -Parent $eyes[0].FullName) -Filter '*.log' | Select-String -SimpleMatch "POLISH-004 $Expected"
    if(!$log){throw "Unexpected detection in $Case"}
    Write-Output "PASS $Case"
}
# Exercise the alternate standalone layout using synthetic PCM fixtures.
$standalone=Join-Path $base 'pack'
$target=Join-Path $standalone 'Remastered'
New-Item -ItemType Directory -Path $target | Out-Null
function Write-TestWave([string]$Name,[string]$Path=$target,[int]$Seconds=1){
    $writer=[IO.BinaryWriter]::new([IO.File]::Open("$Path\$Name",[IO.FileMode]::CreateNew))
    try{
        $writer.Write([Text.Encoding]::ASCII.GetBytes('RIFF'))
        $writer.Write([int](176400*$Seconds+36))
        $writer.Write([Text.Encoding]::ASCII.GetBytes('WAVEfmt '))
        $writer.Write([int]16)
        $writer.Write([int16]1)
        $writer.Write([int16]2)
        $writer.Write([int]44100)
        $writer.Write([int]176400)
        $writer.Write([int16]4)
        $writer.Write([int16]16)
        $writer.Write([Text.Encoding]::ASCII.GetBytes('data'))
        $writer.Write([int](176400*$Seconds))
        $writer.Write([byte[]]::new(176400*$Seconds))
    }finally{$writer.Dispose()}
}
Test-AudioCase empty 'intro=0 jungle=0 complete=0'
Write-TestWave $intro $opening 12
Test-AudioCase intro 'intro=1 jungle=0 complete=0'
Write-TestWave $jungle $opening
Test-AudioCase opening 'intro=1 jungle=1 complete=0'
Test-AudioCase full 'intro=1 jungle=1 complete=1' $AudioDirectory
Write-TestWave $jungle
Test-AudioCase jungle 'intro=0 jungle=1 complete=0' $standalone
$tracks=@(Get-ChildItem "$AudioDirectory\Remastered" -Filter '*.wav' -File)
if($tracks.Count -ne 12){throw 'Expected twelve additional tracks'}
foreach($track in $tracks[0..10]){Write-TestWave $track.Name}
Test-AudioCase partial 'intro=0 jungle=1 complete=0' $standalone
Write-TestWave $tracks[11].Name
Test-AudioCase standalone 'intro=0 jungle=1 complete=1' $standalone
$bad=Join-Path $target $tracks[11].Name
[IO.File]::WriteAllBytes($bad,[byte[]](82,73,70,70))
Test-AudioCase truncated 'intro=0 jungle=1 complete=0' $standalone

$root=(Resolve-Path "$PSScriptRoot\..").Path
$game=(Get-Content "$env:LOCALAPPDATA\SheepDogVR\Manager\source.txt" -Raw -Encoding UTF8).Trim()
$profileDir="$root\build-vr-tests\POLISH-003-profiles\$qa"
foreach($test in 'music-bus','music-live','skip'){
    $run=New-Item -ItemType Directory -Path "$root\build-vr-tests\$qa-$test"
    $mode=if($test -eq 'skip'){'music-live'}else{$test}
    $proc=New-Object Diagnostics.ProcessStartInfo
    $proc.UseShellExecute=$false
    $proc.CreateNoWindow=$true
    $proc.WorkingDirectory=$run.FullName
    $proc.FileName="$root\build-vr\Release\SheepD3D.exe"
    $proc.Arguments='--vr --renderer=d3d12 --game-dir="'+$game+'" --level=-1'
    foreach($name in @($proc.EnvironmentVariables.Keys)){
        if($name -like 'SDW_*'){$proc.EnvironmentVariables.Remove($name)}
    }
    foreach($line in Get-Content "$root\tools\standalone\vr-defaults.txt"){
        if($line -match '^([A-Z0-9_]+)=(.*)$'){$proc.EnvironmentVariables[$Matches[1]]=$Matches[2]}
    }
    $settings=@{
        SDW_GAME_DIR=$game
        SDW_VR_AUDIO_DIR=$AudioDirectory
        SDW_VR_REMASTERED_AUDIO='1'
        SDW_DIAGNOSTIC_DIR=$run.FullName
        SDW_SAVE_DIR=$profileDir
        SDW_VR_RESUME_PATH="$($run.FullName)\resume.dat"
        SDW_VR_OPTIONS_SELF_TEST=$mode
        SDL_AUDIODRIVER='dummy'
    }
    if($test -eq 'skip'){
        $settings.SDW_VR_TEST_SKIP='1'
        $settings.SDW_VR_REMASTERED_AUDIO='0'
    }
    foreach($key in $settings.Keys){$proc.EnvironmentVariables[$key]=$settings[$key]}
    $child=[Diagnostics.Process]::Start($proc)
    if(!$child.WaitForExit(30000)){throw "Timeout $test"}
    $logs=Get-ChildItem $run.FullName -Filter *.log
    $logs|Select-String 'POLISH-004'|ForEach-Object {$_.Line}
    if($child.ExitCode -or !($logs|Select-String -SimpleMatch "$mode result=PASS")){throw "Failed $test"}
    Write-Output "PASS $test"
}
