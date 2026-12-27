param(
    [switch]$Gameplay, [switch]$Stereo, [switch]$QuestXR, [switch]$OriginalData,
    [string]$AndroidSdk = "$env:LOCALAPPDATA\Android\Sdk",
    [string]$Jdk = "$env:ProgramFiles\Android\Android Studio\jbr",
    [string]$Apk = "$PSScriptRoot\..\..\build-quest-002\SheepDogVR-Q002.apk",
    [switch]$CompareNative
)
$ErrorActionPreference = 'Stop'
$bt = "$AndroidSdk\build-tools\36.0.0"
$package = if ($OriginalData) { 'org.sheepdogvr.original' } else { 'org.sheepdogvr.bootstrap' }
$output = if ($OriginalData) { 'build-quest-003' } else { 'build-quest-002' }
if ($OriginalData -and !$PSBoundParameters.ContainsKey('Apk')) {
    $Apk = "$PSScriptRoot\..\..\$output\SheepDogVR-Q003.apk"
}
$names = @('libmain.so','libSDL3.so','libc++_shared.so')
if ($QuestXR) {
    $output = 'build-quest-004'
    $names += 'libopenxr_loader.so'
    if (!$PSBoundParameters.ContainsKey('Apk')) { $Apk = "$PSScriptRoot\..\..\$output\SheepDogVR-Q004.apk" }
}
if ($Stereo) {
    $output = 'build-quest-005'
    if (!$PSBoundParameters.ContainsKey('Apk')) { $Apk = "$PSScriptRoot\..\..\$output\SheepDogVR-Q005.apk" }
}
if ($Gameplay) {
    $output = 'build-quest-008'
    if (!$PSBoundParameters.ContainsKey('Apk')) { $Apk = "$PSScriptRoot\..\..\$output\SheepDogVR-Q009-opening.apk" }
}
if (!$CompareNative -and (Get-FileHash $Apk).Hash -ne (Get-Content "$Apk.sha256" -Raw).Trim()) {
    throw 'Unexpected APK hash'
}
& "$Jdk\bin\java.exe" --enable-native-access=ALL-UNNAMED -jar "$bt\lib\apksigner.jar" verify --verbose $Apk
if ($LASTEXITCODE) { throw 'Invalid signature' }
& "$bt\zipalign.exe" -c -P 16 4 $Apk
if ($LASTEXITCODE) { throw 'Invalid alignment' }
$info = & "$bt\aapt2.exe" dump badging $Apk
if ($LASTEXITCODE -or $info[0] -notlike "package: name='$package' *" -or
    $info -notcontains "native-code: 'arm64-v8a'" -or
    !($info -like "launchable-activity: name='org.sheepdogvr.bootstrap.EngineActivity'*")) { throw 'Unexpected manifest' }
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip = [IO.Compression.ZipFile]::OpenRead((Resolve-Path $Apk).Path)
try {
    $libs = @($zip.Entries | Where-Object FullName -like 'lib/*')
    if ($libs.Count -ne $names.Count -or !$zip.GetEntry('classes.dex')) {throw 'Expected DEX and native libraries'}
    foreach ($name in $names) {
        $entry = $zip.GetEntry("lib/arm64-v8a/$name")
        if (!$entry) {throw "Missing $name"}
        if ($CompareNative) {
            $stream = $entry.Open()
            try { $hash = (Get-FileHash -InputStream $stream).Hash } finally { $stream.Dispose() }
            $native = "$PSScriptRoot\..\..\$output\native\verified\arm64-v8a\$name"
            if ($hash -ne (Get-FileHash $native).Hash) {throw "Modified $name"}
        }
    }
    if ($Gameplay) {
        . "$PSScriptRoot\..\..\..\Tools\Opening.ps1"
        Test-OpeningAudio $zip 'assets/Audio/Opening'
    }
    foreach ($entry in $zip.Entries) {
        if ($Gameplay -and $entry.FullName -match '\.wav$') { continue }
        if ($entry.FullName -match '^assets/(?!licenses/(OpenXR\.txt|SDL\.txt|IJG\.txt|LICENSE|NOTICE\.md|NOTICE\.toolchain)$)|\.(war|dav|bsm|bsv|wav|sdw|dat)$') {
            throw "Unexpected asset: $($entry.FullName)"
        }
    }
} finally { $zip.Dispose() }
Write-Host "Verified $package ARM64"
