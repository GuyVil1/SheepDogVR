param([string]$Version='1.1.1')
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot\..").Path
$dir="$root\out\Manager\$Version"
$catalog=Get-Content "$dir\catalog.json" -Raw | ConvertFrom-Json
$files=@('catalog.json','SHA256SUMS.txt')
foreach($edition in 'PCVR','Quest','Manager'){
    $item=$catalog.$edition
    if($item.file -notmatch '^[A-Za-z0-9][A-Za-z0-9_.-]+$'){throw 'Package name'}
    $file=Get-Item -LiteralPath "$dir\$($item.file)"
    $hash=(Get-FileHash $file.FullName).Hash
    if($hash -ne $item.sha256 -or $file.Length -ne $item.bytes -or (Get-Content "$dir\SHA256SUMS.txt") -notcontains "$hash *$($item.file)"){throw $edition}
    $files+=$item.file
}
if(Compare-Object $files (Get-ChildItem -LiteralPath $dir -Force -Name)){throw 'Unexpected delivery contents'}
Add-Type -AssemblyName System.IO.Compression.FileSystem
. "$root\Tools\Opening.ps1"
function Test-Archive([IO.Compression.ZipArchive]$Archive,[string]$Name){
    try{
        if($Name -eq 'PCVR'){Test-OpeningAudio $Archive 'runtime/Audio/Opening'}
        if($Name -eq 'Quest'){Test-OpeningAudio $Archive 'assets/Audio/Opening'}
        $seen=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
        foreach($entry in $Archive.Entries){
            $p=$entry.FullName.Replace('\','/')
            if(!$seen.Add($p)){throw "Duplicate $Name $p"}
            if($Name -in 'PCVR','Quest' -and $p -match '\.wav$'){continue}
            if($p -match '(^/|:|(^|/)\.\.(/|$)|(^|/)(Levels|References|retexture|save-data|Voices|Musics|Bonus|packs)/|\.(iso|dat|sav|bsm|bsv|bsc|dav|war|png|jpg|webp|dds|wav|ogg|mp3|mov|mp4|pem|jks|keystore|pfx|log)$)'){throw "Check $Name $p"}
            if($Name -eq 'Manager' -and $p -match 'SheepLauncher.exe|SheepD3D.exe|adb.exe|\.apk$'){throw $p}
        }
        Write-Host "$Name archive OK ($($seen.Count) entries)"
    }finally{$Archive.Dispose()}
}
foreach($name in 'PCVR','Quest'){
    Test-Archive ([IO.Compression.ZipFile]::OpenRead("$dir\$($catalog.$name.file)")) $name
}
$assembly=[Reflection.Assembly]::LoadFile("$dir\SheepDogVR-Manager.exe")
if($assembly.GetName().Version.ToString(3) -ne $Version -or $catalog.Manager.version -ne $Version){throw 'Version'}
$payload=$assembly.GetManifestResourceStream('core')
Test-Archive ([IO.Compression.ZipArchive]::new($payload,[IO.Compression.ZipArchiveMode]::Read)) 'Manager'
Get-Content "$dir\SHA256SUMS.txt"
