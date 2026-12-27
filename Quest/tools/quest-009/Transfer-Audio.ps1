#requires -Version 5.1
param(
    [string]$AudioRoot = "$env:LOCALAPPDATA\SheepDogVR-Audio\Audio",
    [string]$Serial,
    [ValidatePattern('^files/incoming-audio-[a-f0-9]{32}$')][string]$ClassicStage,
    [string]$AndroidSdk = "$env:LOCALAPPDATA\Android\Sdk"
)
$ErrorActionPreference='Stop'
. "$PSScriptRoot\..\quest-000\QuestDevice.ps1"
Select-QuestDevice $Serial
if ($script:QuestSerial -notmatch '^[A-Za-z0-9._:-]+$'){throw 'Invalid serial'}
$package='org.sheepdogvr.original'
$names=@(
    'Introduction_generique_trailer.wav','Jungle_v1_Remastered.wav',
    'DNBASS_v2_Remastered.wav','FRONZYLAST_v3_remastered.wav',
    'JAMI Full_Remastered.wav','JAZZ90_v3_Remastered.wav',
    'JUNGLERHODES01_v2_Remastered.wav','JUNGLETUTORIAL_v2_Remastered.wav',
    'Luney_v2_Remastered.wav','Mix Jami_v2_Remastered.wav',
    'NEWS1LAST_v2_Remastered.wav','ROAD MARECAGE_v2_Remastered.wav',
    'Trip_v1_Remastered.wav','Zilla_v2_Remastered.wav'
)
function Get-QuestAudioHash([string]$Path) {
    $result=Invoke-QuestAdb @('shell',"run-as $package sha256sum '$Path'")
    if ($result -notmatch '^([a-fA-F0-9]{64})\s'){throw "No SHA-256 for $Path"}
    return $Matches[1]
}
if (!(Test-Path -LiteralPath $AudioRoot -PathType Container)){throw "Missing $AudioRoot"}
$audioTarget=if($ClassicStage){$ClassicStage}else{'files/Audio'}
Invoke-QuestAdb @('shell','run-as',$package,'mkdir','-p',"$audioTarget/Opening","$audioTarget/Remastered")
$count=0
foreach ($name in $names) {
    $folder=if ($name -in $names[0..1]){'Opening'}else{'Remastered'}
    if ($name -eq $names[1] -and !(Test-Path -LiteralPath "$AudioRoot\$folder\$name")){$folder='Remastered'}
    $file=Join-Path $AudioRoot "$folder\$name"
    if (!(Test-Path -LiteralPath $file -PathType Leaf)){continue}
    $dest="$audioTarget/$folder/$name"
    $hash=(Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash
    $existing=@(Invoke-QuestAdb @('shell','run-as',$package,'ls', "$audioTarget/$folder"))
    if ($existing -ccontains $name){
        if ((Get-QuestAudioHash $dest) -ne $hash){throw "Different existing file, retained: $dest"}
    } else {
        # ADB's Windows shell input is not binary safe. Use sync, then
        # pipe on-device into the application's private staging file.
        $id=[guid]::NewGuid().ToString('N')
        $temp="$audioTarget/$id.part"
        $remote="/data/local/tmp/sdw-audio-$id"
        Invoke-QuestAdb @('shell',"mkdir -m 700 $remote")
        try {
            Invoke-QuestAdb @('push','-Z',$file,"$remote/track")
            Invoke-QuestAdb @('shell',"cat $remote/track | run-as $package sh -c 'cat > $temp'")
        } finally {
            if ($remote -cmatch '^/data/local/tmp/sdw-audio-[a-f0-9]{32}$'){
                Invoke-QuestAdb @('shell',"rm -f -- $remote/track && rmdir $remote")
            }
        }
        if ((Get-QuestAudioHash $temp) -ne $hash){throw "Invalid transfer for $name"}
        Invoke-QuestAdb @('shell',"run-as $package mv -n '$temp' '$dest'")
        if ((Get-QuestAudioHash $dest) -ne $hash){throw "Destination mismatch for $name"}
    }
    $count++
    Write-Host "Verified $count / $($names.Count)  $name"
}
if (!$count){throw 'No compatible filenames'}
Write-Host "Verified $count WAV files. No game files removed."
