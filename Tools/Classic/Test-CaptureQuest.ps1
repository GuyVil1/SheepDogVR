#requires -Version 5.1
param([string[]]$Cases=@('toon-hub','classic-hub','toon-level','classic-level','music-live','level-select-seed','transition-chain'))
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot\..\..").Path
$adb="$env:LOCALAPPDATA\Android\Sdk\platform-tools\adb.exe"
$pkg='org.sheepdogvr.tooncheck'
$slot=[guid]::NewGuid().ToString('N')
$dest="$root\out\Classic\quest-qa-$slot"
New-Item -ItemType Directory -Path $dest|Out-Null
Write-Host $dest
if(!(& $adb shell pm path $pkg)){throw 'Install isolated CameraCheck.apk first'}
$failures=0
foreach($mode in $Cases){
 if($mode -notin 'toon-hub','classic-hub','toon-level','classic-level','music-live','level-select-seed','transition-chain','xr-load'){throw 'Unsupported test'}
 $id=if($mode -match '^(toon|classic)-'){[guid]::NewGuid().ToString('N')}else{$slot}
 $run=[guid]::NewGuid().ToString("N")
 $dir="files/q006-tests/$id"
 & $adb shell run-as $pkg mkdir -p $dir
 if($LASTEXITCODE){throw 'Test profile'}
 & $adb shell run-as $pkg touch "$dir/$mode"
 if($LASTEXITCODE){throw 'Test marker'}
 & $adb shell input keyevent KEYCODE_WAKEUP
 & $adb shell am start -S -a android.intent.action.MAIN -c com.oculus.intent.category.VR -n "$pkg/org.sheepdogvr.bootstrap.EngineActivity" --es q006run $run --es testProfile $id --es testMode $mode | Out-Null
 $deadline=(Get-Date).AddSeconds(33)
 $pidTest=''
 do{
  Start-Sleep -Seconds 2
  $lines=& $adb logcat -d -v threadtime SDW-Q006:V SDL/APP:V AndroidRuntime:E libc:F '*:S'
  foreach($line in $lines){if($line -match "^\S+\s+\S+\s+(\d+).*Activity start run=$run"){$pidTest=$Matches[1]}}
  $log=@($lines|Where-Object {$pidTest -and $_ -match "^\S+\s+\S+\s+$pidTest\s+"})
  if($log -match "self-test $mode result=|Fatal signal|FATAL EXCEPTION|Quest test virtual A tick=270"){break}
 }while((Get-Date) -lt $deadline)
 $log|Set-Content "$dest\$mode.log" -Encoding UTF8
 $log|Select-String 'Classic Toon|POLISH-004|opening test|self-test|transition test scene=|Fatal signal|FATAL EXCEPTION|GPU test failed|Quest test virtual A tick=270'|ForEach-Object Line
 if(!($log -match "self-test $mode result=PASS|Quest test virtual A tick=270")){$failures++;Write-Warning "Check $mode"}
}
if($failures){throw "$failures failed in $dest"}
