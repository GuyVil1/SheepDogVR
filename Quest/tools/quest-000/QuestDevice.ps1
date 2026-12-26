# Shared by the diagnostic and installer entry points.
$QuestPackage = 'org.khronos.openxr.hello_xr.vulkan.quest000'
$QuestAdb = "$AndroidSdk\platform-tools\adb.exe"

function Invoke-QuestAdb([string[]]$Arguments) {
    $result = & $QuestAdb -s $script:QuestSerial @Arguments
    if ($LASTEXITCODE -ne 0) { throw "ADB $($Arguments[0]) failed ($LASTEXITCODE)" }
    return $result
}

function Select-QuestDevice([string]$RequestedSerial) {
    $lines = & $QuestAdb devices
    if ($LASTEXITCODE -ne 0) { throw 'adb devices failed' }
    $devices = @(foreach ($line in $lines) {
        if ($line -match '^(\S+)\s+(device|unauthorized|offline|recovery|bootloader|sideload)\s*$') {
            if (!$RequestedSerial -or $Matches[1] -ceq $RequestedSerial) {
                [pscustomobject]@{ Id=$Matches[1]; State=$Matches[2] }
            }
        }
    })
    if (!$devices.Count) { throw 'No matching device. Check USB data cable, developer mode and Meta USB driver.' }
    if ($devices.Count -gt 1) { throw 'Multiple devices. Disconnect the others or provide -Serial.' }
    if ($devices[0].State -eq 'unauthorized') { throw 'Allow USB debugging inside the headset.' }
    if ($devices[0].State -ne 'device') { throw "ADB state: $($devices[0].State)" }
    $script:QuestSerial = $devices[0].Id
    $model = Invoke-QuestAdb @('shell','getprop','ro.product.model')
    $abi = Invoke-QuestAdb @('shell','getprop','ro.product.cpu.abilist')
    $api = Invoke-QuestAdb @('shell','getprop','ro.build.version.sdk')
    $os = Invoke-QuestAdb @('shell','getprop','ro.build.version.release')
    Write-Host "$model | Android $os (API $api) | $abi"
    if ($model -notmatch '^(Meta )?Quest 3S?$' -or ($abi -split ',') -notcontains 'arm64-v8a' -or [int]$api -lt 29) {
        throw 'Expected a Quest 3 or 3S with arm64-v8a and API 29 or later.'
    }
    foreach ($name in 'graphicsPlugin','viewConfiguration','formFactor','blendMode','program') {
        $value = Invoke-QuestAdb @('shell','getprop',"debug.xr.$name")
        if ($value) { Write-Warning "Existing override debug.xr.$name = $value" }
    }
}
