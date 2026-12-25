param(
    [Parameter(Mandatory = $true)][string] $BuildDirectory,
    [Parameter(Mandatory = $true)][string] $GameDirectory,
    [Parameter(Mandatory = $true)][string] $HdPackDirectory
)

$ErrorActionPreference = 'Stop'
$build = (Resolve-Path -LiteralPath $BuildDirectory).Path
$game = (Resolve-Path -LiteralPath $GameDirectory).Path
$hd = (Resolve-Path -LiteralPath $HdPackDirectory).Path
$report = Join-Path (Split-Path -Parent $PSScriptRoot) ("build-vr-tests/vr-options-selftest-" + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $report -Force | Out-Null
$profile = Join-Path $report 'profile'
$resume = Join-Path $report 'resume.dat'

function Invoke-OptionsCase($name, $mode, $scene, $pack, $title, $launcher = $false, $samTv = '0', $perfume = '0', $quality = '') {
    $start = New-Object System.Diagnostics.ProcessStartInfo
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.WindowStyle = 'Hidden'
    $start.RedirectStandardOutput = $true
    $start.RedirectStandardError = $true
    $start.WorkingDirectory = $report
    $start.FileName = Join-Path $build $(if ($launcher) { 'SheepLauncher.exe' } else { 'SheepD3D.exe' })
    if (!$launcher) {
        $start.Arguments = '--vr --renderer=d3d12 --game-dir="{0}" --level={1}' -f $game, $scene
    }
    $settings = @{
        'SDL_VIDEODRIVER' = 'windows'
        'SDL_AUDIODRIVER' = 'dummy'
        'SDL_GPU_DRIVER' = 'direct3d12'
        'SDW_SAVE_DIR' = $profile
        'SDW_DIAGNOSTIC_LOG' = '1'
        'SDW_DIAGNOSTIC_DIR' = $report
        'SDW_VR_OPTIONS_MENU' = '1'
        'SDW_VR_OPTIONS_SELF_TEST' = $mode
        'SDW_VR_TITLE_SCREEN' = $title
        'SDW_VR_TITLE_WHEEL_SCENE' = '1'
        'SDW_VR_NATIVE_WORLD' = '1'
        'SDW_VR_NATIVE_WORLD_TEXTURES' = '1'
        'SDW_VR_NATIVE_MODE' = 'firstperson'
        'SDW_VR_WALK_BOB' = '1'
        'SDW_VR_WALK_BOB_METERS' = '0.008'
        'SDW_VR_FIRSTPERSON_TURN_MODE' = 'smooth'
        'SDW_VR_SCALE' = '0.75'
        'SDW_VR_LANGUAGE' = 'French'
        'SDW_VR_CHEAT_SAM_NEUTRALIZED' = '0'
        'SDW_VR_SAM_CAPTURE_TV' = $samTv
        'SDW_VR_LEVEL2_PERFUME_SMOKE_FIX' = $perfume
        'SDW_VR_CRT_RENDERER' = '1'
        'SDW_VR_CINEMATIC_TRACE' = $(if ($mode -eq 'sam-capture') { '1' } else { '0' })
        'SDW_VR_HD_PACK_DIR' = $pack
        'SDW_VR_HD_GPU_UPLOAD_FIX' = '1'
        'SDW_VR_XR_IMAGE_HANDOFF_FIX' = '1'
        'SDW_VR_OPTIONS_RESTART' = $(if ($mode -eq 'quality-restart') { '1' } else { '0' })
        'SDW_GAME_DIR' = $game
        'SDW_LAUNCHER_VR' = '1'
        'SDW_LAUNCHER_RENDERER' = 'd3d12'
        'SDW_VR_TITLE_HANDOFF' = '1'
        'SDW_VR_TITLE_NEW_GAME_FIX' = $(if ($mode -eq 'new-game-1-legacy') { '0' } else { '1' })
        'SDW_VR_RESTART_HUB_AFTER_VICTORY' = '1'
        'SDW_VR_READING_PANELS' = '1'
        'SDW_VR_RESUME_PATH' = $resume
    }
    foreach ($key in $settings.Keys) { $start.EnvironmentVariables[$key] = $settings[$key] }
    if ($mode -eq 'perfume-smoke') { $start.EnvironmentVariables['SDW_VR_NATIVE_DYNAMIC'] = '1' }
    $start.EnvironmentVariables.Remove('SDW_VR_INITIAL_TEXTURE_QUALITY')
    if ($quality -ne '') { $start.EnvironmentVariables['SDW_VR_INITIAL_TEXTURE_QUALITY'] = $quality }
    foreach ($key in 'SDW_VR_START_HUB','SDW_VR_START_LEVEL','SDW_VR_RESTART_AUTOMATIC','SDW_VR_RESTART_GUARD',
                     'SDW_VR_RESTART_GENERATION','SDW_VR_RESUME_SELF_TEST_ONLY','SDW_VR_RESUME_VICTORY_SELF_TEST',
                     'SDW_VR_RESUME_MULTI_SELF_TEST','SDW_LAUNCHER_RESUME_PROTOCOL_SELF_TEST',
                     'SDW_VR_LAUNCHER_CAN_RESTART') {
        $start.EnvironmentVariables.Remove($key)
    }
    if ($launcher) {
        $start.EnvironmentVariables['SDW_LAUNCHER_RESUME_SELF_TEST'] = '1'
    }
    $process = [Diagnostics.Process]::Start($start)
    $stdout = $process.StandardOutput.ReadToEndAsync()
    $stderr = $process.StandardError.ReadToEndAsync()
    if (!$process.WaitForExit(60000)) {
        $process.Kill()
        $process.WaitForExit()
        throw "Delai depasse pour $name. Profil de test $report"
    }
    $trace = $stdout.Result + [Environment]::NewLine + $stderr.Result
    Set-Content -LiteralPath (Join-Path $report "$name.log") -Value $trace -Encoding UTF8
    if ($process.ExitCode -ne 0 -or $trace -match 'result=FAIL|deviceRemovedReason=0x887a0006') {
        throw "$name a echoue. Code $($process.ExitCode). Voir $report"
    }
    return $trace
}

$exercise = Invoke-OptionsCase 'original-wheel' 'exercise' -1 $hd '1'
if ($exercise -notmatch 'exercise result=PASS' -or $exercise -match 'texture override ') {
    throw "Le titre Originale ou le test du menu a echoue. Voir $report"
}
foreach ($case in @(
    @{Name='hd-wheel'; Scene=-1; Pages=11; Title='1'}
    @{Name='hd-hub'; Scene=-3; Pages=15; Title='0'}
    @{Name='hd-level01'; Scene=1; Pages=11; Title='0'}
    @{Name='hd-level03'; Scene=3; Pages=13; Title='0'}
    @{Name='hd-level08'; Scene=8; Pages=14; Title='0'}
)) {
    $trace = Invoke-OptionsCase $case.Name 'verify' $case.Scene $hd $case.Title
    if ($trace -notmatch 'verify result=PASS' -or
        [regex]::Matches($trace, '(?m)^texture override .*\(4x\)').Count -ne $case.Pages) {
        throw "Chargement HD incomplet pour $($case.Name). Voir $report"
    }
    if ($case.Scene -in 1,3 -and ($trace -notmatch "HD atlas staging completed before scene draw pages=$($case.Pages)\b" -or
                                 $trace -notmatch 'HD region upload \d+x\d+ in 1024x1024')) {
        throw "Transfert HD borne ou mise a jour de zone manquant pour $($case.Name). Voir $report"
    }
    Write-Host "PASS $($case.Name) ($($case.Pages) atlas)"
}

$partial = Join-Path $report 'partial'
$partialPages = Join-Path $partial 'retexture/Lvl-01'
New-Item -ItemType Directory -Path $partialPages -Force | Out-Null
Copy-Item -LiteralPath (Join-Path $hd 'retexture/Lvl-01/page_00.png') -Destination $partialPages
Set-Content -LiteralPath (Join-Path $partialPages 'page_01.png') -Value 'invalid PNG fixture' -Encoding ASCII
$trace = Invoke-OptionsCase 'hd-partial' 'verify' 1 $partial '0'
if ($trace -notmatch 'verify result=PASS' -or $trace -notmatch 'HD=1 fallbackPages=10') {
    throw "Repli page par page en echec. Voir $report"
}
$trace = Invoke-OptionsCase 'hd-missing' 'fallback' 1 (Join-Path $report 'missing-pack') '0'
if ($trace -notmatch 'fallback result=PASS' -or $trace -notmatch 'HD pack unavailable' -or $trace -match 'texture override ') {
    throw "Repli sans pack en echec. Voir $report"
}
$trace = Invoke-OptionsCase 'handoff' 'handoff' -1 $hd '1' $true
if ($trace -notmatch 'handoff request result=PASS' -or $trace -notmatch 'handoff restore result=PASS' -or
    $trace -notmatch 'guard-cleared=1' -or (Test-Path -LiteralPath $resume)) {
    throw "Relance controlee en echec. Voir $report"
}
$trace = Invoke-OptionsCase 'quality-seed-slot' 'seed-restart-slot' -1 $hd '1'
if ($trace -notmatch 'seed-restart-slot result=PASS') {
    throw "Le slot de test n'a pas ete cree. Voir $report"
}
$slot = Join-Path $profile 'Progress.dat'
if (-not (Test-Path -LiteralPath $slot -PathType Leaf)) { throw "Fichier de sauvegarde de test introuvable. Voir $report" }
$slotHash = (Get-FileHash -LiteralPath $slot).Hash
foreach ($quality in 0,1) {
    $trace = Invoke-OptionsCase "quality-restart-$quality" 'quality-restart' -1 $hd '1' $true
    if ($trace -notmatch 'quality-restart result=PASS' -or
        $trace -notmatch "quality-restart restore result=PASS HD=$quality" -or
        $trace -notmatch 'title confirmed;.*guard-cleared=1' -or
        (Test-Path -LiteralPath $resume) -or
        (Get-FileHash -LiteralPath $slot).Hash -ne $slotHash) {
        throw "Relance du choix de textures ou isolation du slot en echec. Voir $report"
    }
    $trace = Invoke-OptionsCase "transition-chain-$quality" 'transition-chain' -1 $hd '1'
    $steps = @([regex]::Matches($trace, "transition test scene=(-?\d+) HD=$quality\b") |
        ForEach-Object { $_.Groups[1].Value })
    if ($trace -notmatch 'transition-chain result=PASS' -or ($steps -join ',') -ne '-3,1,-3,2,-3,-1' -or
        (Get-FileHash -LiteralPath $slot).Hash -ne $slotHash -or
        ($quality -eq 1 -and $trace -notmatch 'HD atlas staging completed before scene draw') -or
        ($quality -eq 0 -and $trace -match 'texture override ')) {
        throw "Parcours D3D12 hors casque en echec, HD=$quality. Voir $report"
    }
    Write-Host "PASS titre, hub, Lvl-01, Lvl-02 et retours hors casque (HD=$quality)"
    $trace = Invoke-OptionsCase "gameplay-gpu-$quality" 'gameplay-gpu' 1 $hd '0'
    if ($trace -notmatch 'gameplay-gpu result=PASS' -or
        $trace -notmatch "eight native frames and desktop-format readback passed HD=$quality\b") {
        throw "Rendu natif ou lecture de pixels du miroir en echec, HD=$quality. Voir $report"
    }
    Write-Host "PASS rendu natif D3D12 du niveau 1 et pixel du miroir (HD=$quality)"
}
function Read-SlotImage([string] $path, [switch] $AllowMissing) {
    if ($AllowMissing -and -not (Test-Path -LiteralPath $path -PathType Leaf)) { return }
    $stream = [IO.File]::OpenRead($path)
    $reader = New-Object IO.BinaryReader($stream)
    try {
        if ([Text.Encoding]::ASCII.GetString($reader.ReadBytes(4)) -ne 'SDWK' -or $reader.ReadUInt32() -ne 1) {
            throw 'En-tête de sauvegarde inattendu.'
        }
        $count = $reader.ReadUInt32()
        for ($i = 0; $i -lt $count; $i++) {
            $name = [Text.Encoding]::ASCII.GetString($reader.ReadBytes($reader.ReadUInt32()))
            $null = $reader.ReadUInt32()
            $value = $reader.ReadBytes($reader.ReadUInt32())
            if ($name -eq 'SdwSaves' -and $value.Length -eq 512) { return ,$value }
        }
        if (-not $AllowMissing) { throw 'Image des slots historique introuvable.' }
    } finally { $reader.Dispose() }
}

$profile = Join-Path $report 'fresh-title-ab'
$slot = Join-Path $profile 'Progress.dat'
foreach ($action in 'cancel-empty','legacy') {
    $mode = "new-game-1-$action"
    $trace = Invoke-OptionsCase $mode $mode -1 $hd '1'
    if ($trace -notmatch "$mode result=PASS" -or $null -ne (Read-SlotImage $slot -AllowMissing)) {
        throw "Le test $mode a cree une image de slots. Voir $report"
    }
}
foreach ($index in 1..3) {
    $profile = Join-Path $report "fresh-title-slot-$index"
    $slot = Join-Path $profile 'Progress.dat'
    $mode = "new-game-$index-create"
    $trace = Invoke-OptionsCase $mode $mode -1 $hd '1'
    $image = Read-SlotImage $slot
    $states = ('E' * ($index - 1)) + 'F' + ('E' * (3 - $index))
    if ($trace -notmatch "$mode result=PASS" -or [Text.Encoding]::ASCII.GetString($image, 0x108, 3) -ne $states) {
        throw "Creation neuve du slot $index en echec. Voir $report"
    }
    $hash = (Get-FileHash -LiteralPath $slot).Hash
    $mode = "new-game-$index-load"
    $trace = Invoke-OptionsCase $mode $mode -1 $hd '1'
    if ($trace -notmatch "$mode result=PASS" -or (Get-FileHash -LiteralPath $slot).Hash -ne $hash) {
        throw "Chargement apres fermeture du slot $index en echec. Voir $report"
    }
    Write-Host "PASS profil vierge, slot $index, hub, Lvl-01, titre et rechargement apres fermeture"
}

$profile = Join-Path $report 'new-title-overwrite'
$slot = Join-Path $profile 'Progress.dat'
$trace = Invoke-OptionsCase 'new-title-seed' 'level-select-seed' -1 $hd '1'
if ($trace -notmatch 'level-select-seed result=PASS') { throw "Preparation des slots impossible. Voir $report" }
$before = Read-SlotImage $slot
$hash = (Get-FileHash -LiteralPath $slot).Hash
foreach ($action in 'refuse','cancel-overwrite') {
    $mode = "new-game-2-$action"
    $trace = Invoke-OptionsCase $mode $mode -1 $hd '1'
    if ($trace -notmatch "$mode result=PASS" -or (Get-FileHash -LiteralPath $slot).Hash -ne $hash) {
        throw "Le test $mode a modifie la sauvegarde. Voir $report"
    }
}
$trace = Invoke-OptionsCase 'new-game-2-overwrite' 'new-game-2-overwrite' -1 $hd '1'
$after = Read-SlotImage $slot
if ($trace -notmatch 'new-game-2-overwrite result=PASS' -or
    [Convert]::ToBase64String($before, 0x138, 0x2c) -eq [Convert]::ToBase64String($after, 0x138, 0x2c) -or
    [Text.Encoding]::ASCII.GetString($after, 0x108, 4) -ne [Text.Encoding]::ASCII.GetString($before, 0x108, 4)) {
    throw "Remplacement du slot 2 en echec. Voir $report"
}
foreach ($offset in 0x10c,0x164) {
    if ([Convert]::ToBase64String($before, $offset, 0x2c) -ne [Convert]::ToBase64String($after, $offset, 0x2c)) {
        throw "Nouvelle partie a modifie un slot adjacent. Voir $report"
    }
}
$trace = Invoke-OptionsCase 'new-game-2-load-after-overwrite' 'new-game-2-load' -1 $hd '1'
if ($trace -notmatch 'new-game-2-load result=PASS') { throw "Le slot remplace ne se recharge pas. Voir $report" }
Write-Host 'PASS refus et annulation sans ecriture, remplacement et rechargement du slot 2, slots 1 et 3 identiques'

$profile = Join-Path $report 'level-select-profile'
$slot = Join-Path $profile 'Progress.dat'
$trace = Invoke-OptionsCase 'level-select-seed' 'level-select-seed' -1 $hd '1'
if ($trace -notmatch 'level-select-seed result=PASS') { throw 'Echec de la création des trois slots de test.' }
$before = Read-SlotImage $slot
$hash = (Get-FileHash -LiteralPath $slot).Hash
$trace = Invoke-OptionsCase 'level-select-cancel' 'level-select-cancel' -1 $hd '1'
if ($trace -notmatch 'level-select-cancel result=PASS' -or (Get-FileHash -LiteralPath $slot).Hash -ne $hash) {
    throw "L'annulation a modifie la sauvegarde. Voir $report"
}
$trace = Invoke-OptionsCase 'level-select' 'level-select' -1 $hd '1' $true
if ($trace -notmatch 'selected level 5 loaded' -or $trace -notmatch 'hub after victory and slot persisted' -or
    [regex]::Matches($trace, 'verified restart hand-off; relaunching generation=').Count -ne 2) {
    throw "Parcours du niveau 5 ou double relance en echec. Voir $report"
}
$after = Read-SlotImage $slot
foreach ($offset in 0x10c,0x164) {
    if ([Convert]::ToBase64String($before, $offset, 0x2c) -ne [Convert]::ToBase64String($after, $offset, 0x2c)) {
        throw "Un slot adjacent a ete modifie. Voir $report"
    }
}
$hash = (Get-FileHash -LiteralPath $slot).Hash
$trace = Invoke-OptionsCase 'hub-pause' 'hub-pause' -3 $hd '0'
if ($trace -notmatch 'hub-pause result=PASS' -or (Get-FileHash -LiteralPath $slot).Hash -ne $hash) {
    throw "Pause VR du hub ou ouverture sans ecriture de la sauvegarde en echec. Voir $report"
}
$trace = Invoke-OptionsCase 'hub-pause-exit' 'hub-pause-exit' -3 $hd '0'
if ($trace -notmatch 'hub-pause-exit result=PASS' -or (Get-FileHash -LiteralPath $slot).Hash -ne $hash) {
    throw "Retour du hub au titre en echec. Voir $report"
}
Write-Host 'PASS choix du niveau 5 dans le slot 2, annulation, deux relances, slots 1 et 3 intacts et pause du hub'

foreach ($case in @(@{Name='off'; Fix='0'; Quality='0'}, @{Name='original'; Fix='1'; Quality='0'}, @{Name='hd'; Fix='1'; Quality='1'})) {
    $profile = Join-Path $report "perfume-$($case.Name)"
    $trace = Invoke-OptionsCase "perfume-$($case.Name)" 'perfume-smoke' 2 $hd '0' $false '0' $case.Fix $case.Quality
    if ($trace -notmatch 'perfume-smoke result=PASS' -or
        ($case.Fix -eq '1' -and $trace -notmatch "two eye readbacks differ with smoke HD=$($case.Quality)\b") -or
        ($case.Fix -eq '0' -and $trace -match 'two eye readbacks differ with smoke')) {
        throw "Fumee du parfum en echec ($($case.Name)). Voir $report"
    }
    Write-Host "PASS fumee du parfum ($($case.Name))"
}

foreach ($enabled in '0','1') {
    $profile = Join-Path $report "sam-capture-$enabled"
    $trace = Invoke-OptionsCase "sam-capture-$enabled" 'sam-capture' 1 $hd '0' $false $enabled
    if ($trace -notmatch 'sam-capture result=PASS' -or
        ($enabled -eq '1' -and ($trace -notmatch 'Sam capture TV: start' -or $trace -notmatch 'stage=historical-pass-begin')) -or
        ($enabled -eq '0' -and $trace -match 'Sam capture TV: start')) {
        throw "Capture de Sam en echec, TV=$enabled. Voir $report"
    }
    Write-Host "PASS saisie, coup, liberation, respawn et changement de scene (TV=$enabled)"
}
Write-Host "PASS navigation, langue apres relance, audio, HD, replis et reprise de Sam. Journaux $report"
