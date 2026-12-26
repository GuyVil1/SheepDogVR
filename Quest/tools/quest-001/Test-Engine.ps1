param([string]$Sdk = "$env:LOCALAPPDATA\Android\Sdk", [switch]$Bootstrap, [switch]$Gameplay, [switch]$Stereo, [switch]$QuestXR, [switch]$OriginalData)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$repo = (Resolve-Path "$PSScriptRoot\..\..").Path
$b = "$repo\build-quest-001"
if ($Bootstrap) { $b="$repo\build-quest-002\native" }
if ($OriginalData) { $b="$repo\build-quest-003\native" }
if ($QuestXR) { $b="$repo\build-quest-004\native" }
if ($Stereo) { $b="$repo\build-quest-005\native" }
if ($Gameplay) { $b="$repo\build-quest-008\native" }
$llvm = "$Sdk\ndk\27.1.12297006\toolchains\llvm\prebuilt\windows-x86_64"
$files = @("$b\libmain.so", "$b\_deps\sdl3-build\libSDL3.so",
           "$llvm\sysroot\usr\lib\aarch64-linux-android\libc++_shared.so")
$commands = Get-Content "$b\compile_commands.json" -Raw | ConvertFrom-Json
$inventory = foreach ($unit in $commands) {
    $target = ($unit.output -split 'CMakeFiles\\')[1].Split('.')[0]
    if ($target -notin 'SheepD3D','ijg','SDL3-shared','SDL_uclibc') {continue}
    if ($unit.command -notmatch 'aarch64-none-linux-android29' -or
        !(Test-Path -LiteralPath (Join-Path $unit.directory $unit.output))) {
        throw "Missing or unexpected object: $($unit.output)"
    }
    [pscustomobject]@{Target=$target; Source=$unit.file.Substring($repo.Length+1)}
}
$inventory | Group-Object Target | Format-Table Name,Count
$inventory | Export-Csv "$b\objects.csv" -NoTypeInformation -Encoding UTF8

$map = Get-Content "$b\engine-link.map" -Raw
foreach ($name in 'Game_Main(', 'Game_Frame(', 'Load_WAR(', 'Load_DAV(', 'Wolf::Update(',
                  'StreamPlayer::PlayVoice(', 'Progress_Record(', 'Save_Dir','Sdl3_CreateRenderBackend(') {
    if (!$map.Contains($name)) {throw "Missing engine symbol: $name"}
}
foreach ($file in $files) {
    $elf = & "$llvm\bin\llvm-readelf.exe" -h -l -d --dyn-syms $file
    if ($LASTEXITCODE -or !($elf -match 'Machine:\s+AArch64') -or !($elf -match 'Type:\s+DYN') -or
        !($elf -match '^\s+LOAD ') -or ($elf -match '^\s+LOAD ' -notmatch '0x4000\s*$')) {
        throw "Expected AArch64 shared object with 16 KiB alignment: $file"
    }
    if ($file -eq $files[0] -and (!($elf -match 'GLOBAL\s+DEFAULT\s+\d+\s+SDL_main$') -or
        !($elf -match 'NEEDED.*libSDL3\.so'))) {throw 'SDL entry or dependency missing'}
    if ($file -eq $files[1] -and !($elf -match 'GLOBAL\s+DEFAULT\s+\d+\s+JNI_OnLoad(@@SDL3_[\d.]+)?$')) {
        throw 'Missing SDL JNI entry'
    }
    Write-Host (Split-Path $file -Leaf)
    $elf | Select-String 'NEEDED| SDL_main$| JNI_OnLoad(@@SDL3_[\d.]+)?$' | ForEach-Object Line
}
$dest = "$b\verified\arm64-v8a"
New-Item -ItemType Directory -Force $dest | Out-Null
$hashes = foreach ($file in $files) {
    Copy-Item -LiteralPath $file -Destination $dest
    $name = Split-Path $file -Leaf
    "$( (Get-FileHash -LiteralPath "$dest\$name").Hash )  $name"
}
$hashes | Set-Content "$b\verified\SHA256SUMS.txt" -Encoding ASCII
$hashes
