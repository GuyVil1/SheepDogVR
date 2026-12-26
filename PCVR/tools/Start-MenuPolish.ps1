#requires -Version 5.1
[CmdletBinding()]
param(
    [ValidateSet('0','1')][string]$Polish = '1',
    [ValidateSet('0','1')][string]$MenuPolish = '1',
    [ValidateSet('0','1')][string]$BackFix = '1',
    [ValidateSet('title','main','slots','load','options','quit','overwrite')][string]$Page = 'main',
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
$run=Join-Path $root ("build-vr-tests\POLISH-002-$Page-"+(Get-Date -Format yyyyMMdd-HHmmss)+"-"+[guid]::NewGuid().ToString('N').Substring(0,6))
New-Item -ItemType Directory -Path "$run\profile" -Force | Out-Null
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
    SDW_SAVE_DIR="$run\profile"
    SDW_DIAGNOSTIC_DIR=$run
    SDW_VR_RESUME_PATH="$run\resume.dat"
    SDW_VR_TITLE_POLISH=$Polish
    SDW_VR_MENU_POLISH=$MenuPolish
    SDW_VR_MENU_BACK_NAVIGATION_FIX=$BackFix
    SDW_VR_UI_TRACE='1'
    SDW_VR_DESKTOP_MIRROR='1'
}
if($Capture){
    $start.FileName="$bin\SheepD3D.exe"
    $start.Arguments='--vr --renderer=d3d12 --game-dir="'+$game+'" --level=-1'
    $start.WindowStyle='Hidden'
    $settings.SDL_AUDIODRIVER='dummy'
    $settings.SDW_VR_OPTIONS_SELF_TEST='gameplay-gpu'
    $settings.SDW_VR_TITLE_CAPTURE='1'
    $settings.SDW_VR_MENU_CAPTURE=$Page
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
Write-Host "POLISH-002 title=$Polish menu=$MenuPolish back=$BackFix   $run"
$process=[Diagnostics.Process]::Start($start)
$process.WaitForExit()
if($process.ExitCode){throw "Exit $($process.ExitCode). See $run"}
if($Capture){
    foreach($eye in 0,1){Get-Item -LiteralPath "$run\title-$eye.png" | Select-Object Name,Length}
}
