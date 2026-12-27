$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot\..\..").Path
$base="$root\out\launch\download"
$pc="$base\SheepDogVR-Windows-x64.zip"
$apk="$base\SheepDogVR-0.0.9-polish.3-arm64.apk"
function Confirm-ClassicHash($Path,$Hash) {
 if((Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash -ne $Hash){throw "SHA256: $Path"}
}
Confirm-ClassicHash $pc '3C9A5CB4E52EF45F587EC1B30C091548EBC9CEAA31CC19E8F4400A8FD226533C'
Confirm-ClassicHash $apk 'F8DFC69C9273725A5F54B5B281EFEDC9E61F4C1F482EE18ADFBF0582A5F87C45'
$py="$env:LOCALAPPDATA\Python\pythoncore-3.15-64\python.exe"
$csc="${env:ProgramFiles(x86)}\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\Roslyn\csc.exe"
$jdk="$env:ProgramFiles\Android\Android Studio\jbr"
$bt="$env:LOCALAPPDATA\Android\Sdk\build-tools\36.0.0"
foreach($tool in $csc,$py){
 $sig=Get-AuthenticodeSignature -LiteralPath $tool
 if($sig.Status -ne 'Valid' -or $sig.SignerCertificate.Subject -notmatch 'Microsoft Corporation|Python Software Foundation'){throw "Tool signature: $tool"}
}
function Get-ClassicSigner($File) {
 $report=& "$jdk\bin\java.exe" --enable-native-access=ALL-UNNAMED -jar "$bt\lib\apksigner.jar" verify --print-certs $File
 if($LASTEXITCODE){throw 'APK verification failed'}
 $line=@($report|Where-Object {$_ -match '^Signer #\d+ certificate SHA-256 digest: '})
 if($line.Count -ne 1 -or $line[0] -notmatch 'digest: ([0-9a-f]{64})$'){throw 'Unexpected signers'}
 $Matches[1]
}
$signer=Get-ClassicSigner $apk
Write-Host "PCVR RC8 and Quest polish.3 match the archived SHA-256. APK signer: $signer"
