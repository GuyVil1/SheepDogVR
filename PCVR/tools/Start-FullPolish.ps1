#requires -Version 5.1
[CmdletBinding()]
param(
    [ValidateSet('0','1')][string]$Polish = '1',
    [ValidateSet('0','1')][string]$MenuPolish = '1',
    [ValidateSet('0','1')][string]$BackFix = '1',
    [ValidateSet('0','1')][string]$FullUI='1',
    [ValidateSet('0','1')][string]$OptionsPolish='1',
    [ValidateSet('0','1')][string]$DialogueFix='1',
    [ValidatePattern('^[a-zA-Z0-9_-]{1,48}$')][string]$TestProfile,
    [ValidateSet('fr','en','es','it','de','nl','pt')][string]$CaptureLanguage,
    [ValidateSet('0','1')][string]$Opening,
    [ValidateSet('0','1')][string]$Remastered,
    [string]$AudioDirectory,
    [int]$OpeningCaptureMs=-1,
    [ValidateSet('0','1')][string]$TvAnchor,
    [switch]$EnableHd,
    [string]$HdPack,
    [ValidateSet('graphics','audio','comfort','controls','guide','cinema','languages','bonus','reset','hub','level','dialogue','reading','question','save','replace','seed','persist','verify','title','main','slots','load','options','quit','overwrite')][string]$Page = 'main',
    [string]$GameDirectory,
    [string]$OpenXrLoader,
    [string]$BuildDirectory,
    [switch]$Capture
)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot\..").Path
if(!$BuildDirectory){$BuildDirectory="$root\build-vr\Release"}
$bin=(Resolve-Path -LiteralPath $BuildDirectory).Path
$base=Join-Path $env:LOCALAPPDATA 'SheepDogVR'
$cfg="$base\windows-test\launcher.json"
if(Test-Path -LiteralPath $cfg){$pref=Get-Content -Raw -Encoding UTF8 -LiteralPath $cfg | ConvertFrom-Json}
if(!$GameDirectory -and (Test-Path "$base\Manager\source.txt")){
    $GameDirectory=(Get-Content -LiteralPath "$base\Manager\source.txt" -Raw -Encoding UTF8).Trim()
}
if(!$GameDirectory){$GameDirectory=$pref.GameDirectory}
if(!$GameDirectory -or !(Test-Path -LiteralPath "$GameDirectory\References\GREET_txt.BSM")){throw 'Specify -GameDirectory with the extracted game root.'}
$game=(Resolve-Path -LiteralPath $GameDirectory).Path
$label=$Page
if($CaptureLanguage){$label+='-'+$CaptureLanguage}
$run=Join-Path $root ("build-vr-tests\POLISH-003-$label-"+(Get-Date -Format yyyyMMdd-HHmmss)+"-"+[guid]::NewGuid().ToString('N').Substring(0,6))
$profileDir="$run\profile"
if(!$Capture -and !$TestProfile){$TestProfile='play'}
if($TestProfile){$profileDir="$root\build-vr-tests\POLISH-003-profiles\$TestProfile"}
if($Page -in 'seed','persist','verify' -and (!$Capture -or $TestProfile -notlike 'qa-*')){
    throw 'Use -Capture -TestProfile qa-<unique name> for isolated persistence tests.'
}
New-Item -ItemType Directory -Path $run,$profileDir -Force | Out-Null
$start=New-Object Diagnostics.ProcessStartInfo
$start.UseShellExecute=$false
$start.WorkingDirectory=$run
$start.CreateNoWindow=$true
foreach($name in @($start.EnvironmentVariables.Keys)){if($name -like 'SDW_*'){$start.EnvironmentVariables.Remove($name)}}
foreach($line in Get-Content -LiteralPath "$PSScriptRoot\standalone\vr-defaults.txt"){
    if($line -match '^([A-Z0-9_]+)=(.*)$'){$start.EnvironmentVariables[$Matches[1]]=$Matches[2]}
}
$settings=@{
    SDW_GAME_DIR=$game
    SDW_SAVE_DIR=$profileDir
    SDW_DIAGNOSTIC_DIR=$run
    SDW_VR_RESUME_PATH="$run\resume.dat"
    SDW_VR_TITLE_POLISH=$Polish
    SDW_VR_MENU_POLISH=$MenuPolish
    SDW_VR_MENU_BACK_NAVIGATION_FIX=$BackFix
    SDW_VR_UI_TRACE='1'
    SDW_VR_UI_POLISH_FULL=$FullUI
    SDW_VR_OPTIONS_POLISH=$OptionsPolish
    SDW_VR_DIALOGUE_PANEL_FIX=$DialogueFix
}
# Omitted: keep the profile editable. Explicit 0/1 is a process-only override.
if(!$PSBoundParameters.ContainsKey('TvAnchor') -and !$Capture -and $env:SDW_VR_TV_SPATIAL_ANCHOR -in '0','1'){
    $TvAnchor=$env:SDW_VR_TV_SPATIAL_ANCHOR
}
if($TvAnchor -in '0','1'){$settings.SDW_VR_TV_SPATIAL_ANCHOR=$TvAnchor}
if($PSBoundParameters.ContainsKey('Opening')){
    $settings.SDW_VR_TITLE_OPENING=$Opening
}elseif(!$Capture -and $env:SDW_VR_TITLE_OPENING -in '0','1'){
    $settings.SDW_VR_TITLE_OPENING=$env:SDW_VR_TITLE_OPENING
}
# Only an explicit test argument may lock the soundtrack selector.
$start.EnvironmentVariables.Remove('SDW_VR_REMASTERED_AUDIO')
if($PSBoundParameters.ContainsKey('Remastered')){
    $settings.SDW_VR_REMASTERED_AUDIO=$Remastered
}
if($AudioDirectory){$settings.SDW_VR_AUDIO_DIR=$AudioDirectory}
if($Capture -and $OpeningCaptureMs -ge 0){$settings.SDW_VR_OPENING_CAPTURE_MS=[string]$OpeningCaptureMs}
if($EnableHd){
    if(!$HdPack -or !$TestProfile){throw 'Use -EnableHd with -HdPack and an explicit -TestProfile.'}
    $settings.SDW_VR_INITIAL_TEXTURE_QUALITY='1'
}
if($HdPack){
    if(!(Test-Path -LiteralPath "$HdPack\retexture" -PathType Container)){throw 'Expected retexture under -HdPack.'}
    $settings.SDW_VR_HD_PACK_DIR=(Resolve-Path -LiteralPath $HdPack).Path
}
if($Capture){
    $start.FileName="$bin\SheepD3D.exe"
    $start.Arguments='--vr --renderer=d3d12 --game-dir="'+$game+'" --level=-1'
    $start.WindowStyle='Hidden'
    $settings.SDL_AUDIODRIVER='dummy'
    $settings.SDW_VR_OPTIONS_SELF_TEST='gameplay-gpu'
    $settings.SDW_VR_TITLE_CAPTURE='1'
    $settings.SDW_VR_MENU_CAPTURE=$Page
    if($CaptureLanguage){
        $settings.SDW_VR_CAPTURE_LANGUAGE=[string][array]::IndexOf(@('fr','en','es','it','de','nl','pt'),$CaptureLanguage)
    }
    if($Page -eq 'quit' -and $BackFix -eq '0'){throw 'Quit confirmation requires -BackFix 1.'}
}else{
    if(!$OpenXrLoader){$OpenXrLoader=$pref.OpenXrLoader}
    if(!$OpenXrLoader){$OpenXrLoader=$env:SDL_OPENXR_LIBRARY}
    if(!$OpenXrLoader){
        $runtime=$env:XR_RUNTIME_JSON
        if(!$runtime){$runtime=(Get-ItemProperty 'HKLM:\SOFTWARE\Khronos\OpenXR\1').ActiveRuntime}
        $OpenXrLoader=Join-Path (Split-Path -Parent $runtime) 'bin\win64\openxr_loader.dll'
    }
    $settings.SDL_OPENXR_LIBRARY=(Resolve-Path -LiteralPath $OpenXrLoader).Path
    $start.FileName="$bin\SheepLauncher.exe"
    $start.WorkingDirectory=$bin
    $start.Arguments='--standalone-launch'
}
foreach($k in $settings.Keys){$start.EnvironmentVariables[$k]=$settings[$k]}
Write-Host "POLISH-003 title=$Polish menu=$MenuPolish back=$BackFix full=$FullUI settings=$OptionsPolish dialogue=$DialogueFix   $run"
$process=[Diagnostics.Process]::Start($start)
$process.WaitForExit()
if($process.ExitCode){throw "Exit $($process.ExitCode). See $run"}
if($Capture){
    foreach($eye in 0,1){
        $shot=Get-Item -LiteralPath "$run\title-$eye.png"
        if(!$shot.Length){throw "Empty capture: $($shot.FullName)"}
        $shot | Select-Object FullName,Length
    }
}
