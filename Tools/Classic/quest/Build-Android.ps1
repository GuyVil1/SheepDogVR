#requires -Version 5.1
[CmdletBinding()]
param([Parameter(Mandatory)][string]$GameDir,[switch]$IsolatedCheck,[switch]$CameraCheck,[switch]$ResolveDependencies,
      [string]$ToolsRoot='E:\gaming\VR PROJECT\SDK\QUEST-000')
$ErrorActionPreference='Stop'
. "$PSScriptRoot\..\Check-Inputs.ps1"
if($signer -ne '926ffa3e1356fa3c4b568e5e18cea5d93ef1f81424933b789c06f9e630ba36f7'){throw 'Unexpected signer'}
if($IsolatedCheck -and $CameraCheck){throw 'Choose only one test variant'}
$mode=if($IsolatedCheck){'test'}else{'candidate'}
$dest="$root\out\Classic\Android-$mode-$([guid]::NewGuid().ToString('N').Substring(0,8))"
New-Item -ItemType Directory -Path $dest|Out-Null
Write-Host "Workspace $dest"
& $py -I -S -B "$PSScriptRoot\assemble.py" prepare $dest (Resolve-Path -LiteralPath $GameDir).Path $mode
if($LASTEXITCODE){throw 'Preparation failed'}
if(!$IsolatedCheck){
 . "$PSScriptRoot\..\..\Opening.ps1"
 Copy-OpeningAudio "$dest\app\src\main\assets\Audio\Opening"
}
if($CameraCheck){
 $gradle="$dest\app\build.gradle"
 $text=[IO.File]::ReadAllText($gradle).Replace("'org.sheepdogvr.original'","'org.sheepdogvr.tooncheck'").Replace("'SheepDogVR'","'SheepDogVR Camera QA'")
 [IO.File]::WriteAllText($gradle,$text)
}
$variant=if($IsolatedCheck -or $CameraCheck){'debug'}else{'release'}
$task=if($variant -eq 'release'){'assembleRelease'}else{'assembleDebug'}
$env:JAVA_HOME=$jdk
$env:ANDROID_HOME="$env:LOCALAPPDATA\Android\Sdk"
$env:ANDROID_USER_HOME="$ToolsRoot\android-user"
$env:GRADLE_USER_HOME="$ToolsRoot\gradle-home"
if(!(Test-Path -LiteralPath "$env:ANDROID_USER_HOME\debug.keystore")){throw 'Existing signing key required'}
$cacheFlags=if($ResolveDependencies){@()}else{@('--offline')}
& "$ToolsRoot\gradle-9.3.1\bin\gradle.bat" -p "$dest\app" @cacheFlags --no-daemon --console=plain $task '-PoriginalData=true' '-PquestXR=true' '-Pstereo=true' '-Pgameplay=true' > "$dest\gradle.log"
if($LASTEXITCODE){throw "Gradle failed in $dest"}
$output="$dest\app\build\outputs\apk\$variant\SheepDogVR-$variant.apk"
if((Get-ClassicSigner $output) -ne $signer){throw 'Signature changed'}
& "$bt\zipalign.exe" -c -P 16 4 $output
if($LASTEXITCODE){throw 'Alignment failed'}
$info=& "$bt\aapt2.exe" dump badging $output
if($LASTEXITCODE -or ($info -match 'MANAGE_EXTERNAL_STORAGE|READ_EXTERNAL_STORAGE|WRITE_EXTERNAL_STORAGE')){throw 'Unexpected permissions'}
if($IsolatedCheck){
 if($info[0] -notlike "package: name='org.sheepdogvr.assistantcheck'*"){throw 'Isolation check failed'}
 $name='IsolatedCheck.apk'
}else{
 if(!($info -match 'android.permission.INTERNET') -or !($info -match 'android.permission.REQUEST_INSTALL_PACKAGES')){throw 'Missing update permissions'}
 $id=if($CameraCheck){'org.sheepdogvr.tooncheck'}else{'org.sheepdogvr.original'}
 if(!$CameraCheck -and ($info -match 'application-debuggable')){throw 'Release debuggable'}
 if($info[0] -notlike "package: name='$id' versionCode='22' versionName='0.0.9-classic.8'*" -or $info -notcontains "native-code: 'arm64-v8a'" -or !($info -like "launchable-activity: name='org.sheepdogvr.bootstrap.SetupActivity'*")){throw 'Unexpected Android manifest'}
 Add-Type -AssemblyName System.IO.Compression.FileSystem
 $archive=[IO.Compression.ZipFile]::OpenRead($output)
 try { Test-OpeningAudio $archive 'assets/Audio/Opening' } finally { $archive.Dispose() }
 $name=if($CameraCheck){'CameraCheck.apk'}else{'SheepDogVR-0.0.9-classic.8-code22-arm64.apk'}
}
& $py -I -S -B "$PSScriptRoot\assemble.py" audit $dest $output $mode
if($LASTEXITCODE){throw 'Archive audit failed'}
$delivery=New-Item -ItemType Directory -Path "$dest\verified"
Copy-Item -LiteralPath $output -Destination "$delivery\$name"
$hash=(Get-FileHash -LiteralPath "$delivery\$name").Hash.ToLowerInvariant()
"$hash *$name"|Set-Content -LiteralPath "$delivery\SHA256SUMS.txt" -Encoding ASCII
Write-Host "$delivery\$name $hash"
