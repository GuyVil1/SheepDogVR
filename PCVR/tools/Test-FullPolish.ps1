#requires -Version 5.1
[CmdletBinding()]
param([string]$GameDirectory,[string]$BuildDirectory,[string]$HdPack,[switch]$AllLanguages)
$ErrorActionPreference='Stop'
$start=Join-Path $PSScriptRoot 'Start-FullPolish.ps1'
$qa='qa-'+[guid]::NewGuid().ToString('N')
$profileDir="$PSScriptRoot\..\build-vr-tests\POLISH-003-profiles\$qa"
$common=@{Capture=$true;GameDirectory=$GameDirectory;BuildDirectory=$BuildDirectory;HdPack=$HdPack}
function Test-PolishCapture([string]$Page,[hashtable]$Extra=@{}){
    $eyes=@(& $start @common @Extra -Page $Page)
    if($eyes.Count -ne 2){throw "Invalid eye count for $Page"}
    if((Get-FileHash -LiteralPath $eyes[0].FullName).Hash -eq (Get-FileHash -LiteralPath $eyes[1].FullName).Hash){
        throw "Identical stereo captures for $Page"
    }
    Write-Output "PASS $Page $($eyes[0].FullName)"
}
foreach($page in 'seed','persist','verify'){
    Test-PolishCapture $page @{TestProfile=$qa}
    $sha=(Get-FileHash -LiteralPath "$profileDir\Progress.dat").Hash
    if($page -eq 'seed'){$initial=$sha}
    if($initial -ne $sha){throw "Save changed during $page"}
}
Write-Output "Progress.dat SHA-256 $initial"
foreach($page in 'title','main','slots','load','overwrite','quit','options','graphics','audio','comfort','controls',
                 'guide','cinema','languages','bonus','hub','level','reset','reading','question','dialogue','save','replace'){
    Test-PolishCapture $page
}
Test-PolishCapture 'options' @{OptionsPolish='0';FullUI='0';DialogueFix='0'}
if($AllLanguages){
    foreach($language in 'fr','en','de','nl','es','it','pt'){
        Test-PolishCapture 'options' @{CaptureLanguage=$language}
    }
}
