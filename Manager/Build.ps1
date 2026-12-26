[CmdletBinding()]
param([string]$Csc = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\Roslyn\csc.exe")
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot\..").Path
$src="$root\PCVR\tools\standalone"
$version='1.0.1'
$out="$root\out\Manager\$version"
$work="$root\out\manager-build\$([guid]::NewGuid().ToString('N'))"
$payload="$work\payload"
New-Item -ItemType Directory -Force $out,"$payload\runtime" | Out-Null
$catalog=[ordered]@{}
Add-Type -AssemblyName System.IO.Compression.FileSystem
foreach($name in 'PCVR','Quest'){
    $v=(Get-Content "$root\Tools\versions.json" -Raw | ConvertFrom-Json).$name.version
    $dir="$root\out\$name\$v"
    $record=Get-Content "$dir\manifest.json" -Raw | ConvertFrom-Json
    $file="$dir\$($record.file)"
    if($record.edition -ne $name -or $record.version -ne $v -or (Get-FileHash -LiteralPath $file).Hash -ne $record.sha256){throw "Invalid $name"}
    $catalog[$name]=$record
    Copy-Item -LiteralPath $file -Destination $out
    if($name -eq 'PCVR'){[IO.Compression.ZipFile]::ExtractToDirectory($file,"$work\win")}
}
foreach($dir in 'anime','python','upscale'){Copy-Item "$work\win\runtime\$dir" "$payload\runtime" -Recurse}
Copy-Item "$work\win\licenses" $payload -Recurse
Copy-Item "$PSScriptRoot\resume.py" "$payload\runtime\upscale"
Copy-Item "$PSScriptRoot\Deploy.ps1" $payload
foreach($id in '000','003','008'){
    $dest=New-Item -ItemType Directory "$payload\quest-$id"
    $pattern=if($id -eq '000'){'QuestDevice.ps1'}else{'Transfer-*.ps1'}
    Copy-Item "$root\Quest\tools\quest-$id\$pattern" $dest.FullName
}
$catalog | ConvertTo-Json -Depth 4 | Set-Content "$payload\baseline.json" -Encoding ASCII
[IO.Compression.ZipFile]::CreateFromDirectory($payload,"$work\core.zip")
$exe="$out\SheepDogVR-Manager.exe"
$refs='System.Windows.Forms','System.Drawing','System.Web.Extensions','System.Net.Http','System.IO.Compression','System.IO.Compression.FileSystem','Microsoft.CSharp' | ForEach-Object { "/r:$_.dll" }
& $Csc /nologo /target:winexe /platform:x64 /optimize+ /codepage:65001 "/out:$work\Manager.exe" "/resource:$work\core.zip,core" "/win32icon:$root\PCVR\assets\branding\sheepdogvr.ico" @refs "$src\LocalGame.cs" "$src\Releases.cs" "$PSScriptRoot\*.cs"
if($LASTEXITCODE){throw 'Manager compilation failed'}
Copy-Item "$work\Manager.exe" $exe
$catalog.Manager=[ordered]@{edition='Manager';version=$version;file='SheepDogVR-Manager.exe';bytes=(Get-Item $exe).Length;sha256=(Get-FileHash $exe).Hash}
$catalog | ConvertTo-Json -Depth 5 | Set-Content "$out\catalog.json" -Encoding ASCII
$catalog.Values | ForEach-Object { "$($_.sha256) *$($_.file)" } | Set-Content "$out\SHA256SUMS.txt" -Encoding ASCII
Get-Content "$out\SHA256SUMS.txt"
