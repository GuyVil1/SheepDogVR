[CmdletBinding(SupportsShouldProcess)]
param(
    [string]$AndroidSdk = "$env:LOCALAPPDATA\Android\Sdk",
    [string]$Jdk = "$env:ProgramFiles\Android\Android Studio\jbr",
    [string]$Serial,
    [switch]$VerifyOnly,
    [switch]$Launch
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
. "$PSScriptRoot\QuestDevice.ps1"
$apk = (Resolve-Path -LiteralPath "$PSScriptRoot\..\..\build-quest-000\HelloXR-Quest-000.apk").Path
$hash = (Get-FileHash -LiteralPath $apk -Algorithm SHA256).Hash
if ($hash -ne (Get-Content -LiteralPath "$apk.sha256" -Raw).Trim()) { throw 'APK SHA-256 mismatch' }
$tools = "$AndroidSdk\build-tools\36.0.0"
& "$Jdk\bin\java.exe" --enable-native-access=ALL-UNNAMED -jar "$tools\lib\apksigner.jar" verify $apk
if ($LASTEXITCODE) { throw 'Invalid APK signature' }
$info = & "$tools\aapt2.exe" dump badging $apk
if ($LASTEXITCODE -or $info[0] -notlike "package: name='$QuestPackage' *" -or
    $info -notcontains "native-code: 'arm64-v8a'") { throw 'Wrong application or ABI' }
Write-Host "Verified $QuestPackage SHA-256 $hash"
if ($VerifyOnly) { return }

Select-QuestDevice $Serial
if (!$PSCmdlet.ShouldProcess('Selected Quest', "Install or update $QuestPackage")) { return }
$result = Invoke-QuestAdb @('install','-r',$apk)
if ($result -notcontains 'Success') { throw "Install failed: $result" }
$installed = Invoke-QuestAdb @('shell','pm','path',$QuestPackage)
if (!($installed -match '^package:')) { throw 'Installation not confirmed by package manager' }
Write-Host 'Installation confirmed by Android.'
if ($Launch) {
    $status = Invoke-QuestAdb @('shell','am','start','-W','-a','android.intent.action.MAIN',
        '-c','com.oculus.intent.category.VR','-n',"$QuestPackage/android.app.NativeActivity")
    $status
    if (!($status -match '^Status:\s+ok')) { throw 'Android did not confirm activity launch' }
}
