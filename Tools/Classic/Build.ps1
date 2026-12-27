#requires -Version 5.1
[CmdletBinding()]
param([Parameter(Mandatory)][ValidateSet('PCVR','Quest')][string]$Edition,[string]$ToolsRoot='E:\gaming\VR PROJECT\SDK\QUEST-000')
$ErrorActionPreference='Stop'
. "$PSScriptRoot\Check-Inputs.ps1"
if($signer -ne '926ffa3e1356fa3c4b568e5e18cea5d93ef1f81424933b789c06f9e630ba36f7'){throw 'Unexpected Android signer'}
$dest="$root\out\Classic\$Edition-$([guid]::NewGuid().ToString('N').Substring(0,10))"
New-Item -ItemType Directory -Path $dest -Force|Out-Null
Write-Host "Workspace $dest"
& $py -I -S -B "$PSScriptRoot\stage.py" stage $dest $Edition
if($LASTEXITCODE){throw 'Staging failed'}
$commit=git -C $root rev-parse HEAD
if($LASTEXITCODE){throw 'Git provenance'}
$package="$dest\$Edition"
if($Edition -eq 'PCVR'){
 . "$PSScriptRoot\..\Opening.ps1"
 Copy-OpeningAudio "$package\runtime\Audio\Opening"
 $src="$root\PCVR\tools\standalone"
 $branding="$root\PCVR\assets\branding"
 $refs='System.Windows.Forms','System.Drawing','System.Web.Extensions','System.Net.Http','System.IO.Compression','System.IO.Compression.FileSystem','Microsoft.CSharp'|ForEach-Object { "/r:$_.dll" }
 & $csc /nologo /target:winexe /platform:x64 /optimize+ /codepage:65001 /define:CLASSIC_PACKS "/out:$package\SheepDogVR.exe" "/win32icon:$branding\sheepdogvr.ico" "/resource:$branding\sheepdogvr-cover.png,SheepDogVR.cover" @refs "$src\SheepDogVR.cs" "$src\LocalGame.cs" "$src\Releases.cs"
 if($LASTEXITCODE){throw 'PCVR launcher build failed'}
 [ordered]@{Version='v1.1.6';Channel='Classic Windows x64';Commit=$commit;PackSchema=1;Engine='v1.1.6-rc.8'}|ConvertTo-Json|Set-Content "$package\package.json" -Encoding ASCII
}else{
 $env:JAVA_HOME=$jdk
 $env:ANDROID_HOME="$env:LOCALAPPDATA\Android\Sdk"
 $env:ANDROID_USER_HOME="$ToolsRoot\android-user"
 $env:GRADLE_USER_HOME="$ToolsRoot\gradle-home"
 if(!(Test-Path -LiteralPath "$env:ANDROID_USER_HOME\debug.keystore")){throw 'Existing signing key required'}
 & "$ToolsRoot\gradle-9.3.1\bin\gradle.bat" -p "$dest\app" --offline --no-daemon --console=plain assembleDebug '-PoriginalData=true' '-PquestXR=true' '-Pstereo=true' '-Pgameplay=true'
 if($LASTEXITCODE){throw 'Android packaging failed'}
 $output="$dest\app\build\outputs\apk\debug\SheepDogVR-debug.apk"
 if((Get-ClassicSigner $output) -ne $signer){throw 'Signature changed'}
 & "$bt\zipalign.exe" -c -P 16 4 $output
 if($LASTEXITCODE){throw 'APK not aligned'}
 $info=& "$bt\aapt2.exe" dump badging $output
 if($LASTEXITCODE -or $info[0] -notlike "package: name='org.sheepdogvr.original' versionCode='18' versionName='0.0.9-classic.4'*" -or $info -notcontains "native-code: 'arm64-v8a'" -or !($info -like "launchable-activity: name='org.sheepdogvr.bootstrap.EngineActivity'*")){throw 'Unexpected Android manifest'}
 Copy-Item -LiteralPath $output -Destination "$package\SheepDogVR-0.0.9-classic.4-arm64.apk"
 [ordered]@{Version='0.0.9-classic.4';Code=18;Signer=$signer;Commit=$commit;Engine='0.0.9-polish.3'}|ConvertTo-Json|Set-Content "$package\package.json" -Encoding ASCII
}
& $py -I -S -B "$PSScriptRoot\stage.py" finish $dest $Edition
if($LASTEXITCODE){throw 'Archive audit failed'}
