#requires -Version 5.1
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Apk,
      [Parameter(Mandatory)][string]$Iso,
      [Parameter(Mandatory)][string]$AudioPack,
      [Parameter(Mandatory)][string]$TexturePack,
      [string]$AndroidSdk="$env:LOCALAPPDATA\Android\Sdk")
$ErrorActionPreference='Stop'
$adb="$AndroidSdk\platform-tools\adb.exe"
$pkg='org.sheepdogvr.assistantcheck'
$parent=Split-Path -Parent (Resolve-Path -LiteralPath $Apk).Path
if((Split-Path -Leaf $Apk) -cne 'IsolatedCheck.apk' -or
   (Get-Content "$parent\SHA256SUMS.txt" -Raw).Trim() -ne ((Get-FileHash $Apk).Hash+' *IsolatedCheck.apk')){throw 'Wrong test APK'}
$badging=& "$AndroidSdk\build-tools\36.0.0\aapt2.exe" dump badging $Apk
if($LASTEXITCODE -or $badging[0] -notlike "package: name='$pkg'*"){throw 'Isolated test ID required'}
if(& $adb shell pm path $pkg){throw 'Isolated fixture already provisioned. Use am instrument to repeat.'}
if($LASTEXITCODE -notin 0,1){throw 'Check device'}
& $adb install $Apk
if($LASTEXITCODE){throw 'Isolated APK installation failed'}
& $adb shell "run-as $pkg mkdir -p files/input/game files/input/packs/audio files/input/packs/textures"
if($LASTEXITCODE){throw 'Test storage failed'}
$remote='/data/local/tmp/classic-'+[guid]::NewGuid().ToString('N')
& $adb shell "mkdir $remote"
if($LASTEXITCODE){throw 'Staging conflict'}
Write-Host "Private test inputs: $remote"
foreach($item in @(@($Iso,'game','game.iso'),@($AudioPack,'packs/audio',(Split-Path -Leaf $AudioPack)),@($TexturePack,'packs/textures',(Split-Path -Leaf $TexturePack)))){
 $leaf=$item[2]
 if($leaf -cnotmatch '^(game\.iso|[a-z0-9][a-z0-9-]{0,47})$'){throw 'Invalid test fixture name'}
 & $adb push $item[0] "$remote/$leaf"
 if($LASTEXITCODE){throw 'Test input transfer failed'}
 & $adb shell "cd $remote && tar -cf - $leaf | run-as $pkg tar -xf - -C files/input/$($item[1])"
 if($LASTEXITCODE){throw 'Private fixture failed'}
}
$report=& $adb shell am instrument -w "$pkg/org.sheepdogvr.bootstrap.ImportCheck"
$report
if($LASTEXITCODE -or !($report -match 'result=PASS ') -or !($report -match 'INSTRUMENTATION_CODE: -1')){throw 'Test failed'}
