#requires -Version 5.1
param([string]$GameDir='E:\gaming\Sheep',[string]$Runtime,[string[]]$Cases=@('toon-hub','classic-hub','toon-level','classic-level','music-live','level-select-seed','transition-chain'))
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot\..\..").Path
$work="$root\out\Classic\qa-$([guid]::NewGuid().ToString('N'))"
New-Item -ItemType Directory -Path $work|Out-Null
if(!$Runtime){
 $Runtime="$work\runtime"
 New-Item -ItemType Directory -Path "$Runtime\Audio\Opening" -Force|Out-Null
 Copy-Item "$root\out\Classic\classic-120\PCVR\Release\SheepD3D.exe" $Runtime
 Copy-Item "$root\PCVR\tools\standalone\vr-defaults.txt" $Runtime
 Copy-Item "$root\Private\Audio\Opening\*.wav" "$Runtime\Audio\Opening"
}
Write-Host $work
$failed=0
foreach($mode in $Cases){
 $save=if($mode -match '^(toon|classic)-'){"$work\qa-$mode"}else{"$work\qa-slot"}
 $dir="$work\$mode"
 New-Item -ItemType Directory -Path $save,$dir -Force|Out-Null
 $p=New-Object Diagnostics.ProcessStartInfo
 $p.UseShellExecute=$false
 $p.WindowStyle='Hidden'
 $p.CreateNoWindow=$true
 $p.WorkingDirectory=$dir
 $p.FileName=(Get-Item "$Runtime\SheepD3D.exe").FullName
 $p.Arguments='--vr --renderer=d3d12 --game-dir="'+$GameDir+'" --level=-1'
 $vars=$p.EnvironmentVariables
 foreach($k in @($vars.Keys)){if($k -like 'SDW_*'){$vars.Remove($k)}}
 foreach($line in Get-Content "$Runtime\vr-defaults.txt"){if($line -match '^([A-Z0-9_]+)=(.*)$'){$vars[$Matches[1]]=$Matches[2]}}
 $vars['SDW_GAME_DIR']=$GameDir
 $vars['SDW_SAVE_DIR']=$save
 $vars['SDW_VR_RESUME_PATH']="$dir\resume.dat"
 $vars['SDW_DIAGNOSTIC_DIR']=$dir
 $vars['SDW_VR_AUDIO_DIR']="$dir\no-external-pack"
 $vars['SDW_VR_OPTIONS_SELF_TEST']=$mode
 $vars['SDL_AUDIODRIVER']='dummy'
 $child=[Diagnostics.Process]::Start($p)
 if(!$child.WaitForExit(90000)){throw "Timeout $mode PID $($child.Id)"}
 $log=Get-Content "$dir\SheepDogVR-diagnostic-*.log" -Raw
 $log -split "\r?\n"|Where-Object {$_ -match 'Classic Toon|POLISH-004|opening test|self-test .*result=|GPU test failed|transition test scene='}
 if($child.ExitCode -or !$log.Contains("self-test $mode result=PASS")){$failed++}
}
if($failed){throw "$failed tests failed in $work"}
