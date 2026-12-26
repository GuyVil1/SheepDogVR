[CmdletBinding()]
param(
    [string]$AndroidSdk = "$env:LOCALAPPDATA\Android\Sdk",
    [string]$Serial,
    [switch]$Logs
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
. "$PSScriptRoot\QuestDevice.ps1"
Select-QuestDevice $Serial
$installed = Invoke-QuestAdb @('shell','pm','list','packages',$QuestPackage)
Write-Host "QUEST-000 installed: $($installed -contains "package:$QuestPackage")"
if ($Logs) {
    $out = Join-Path $PSScriptRoot '..\..\build-quest-000\logs'
    New-Item -ItemType Directory -Force -Path $out | Out-Null
    $log = Join-Path $out "hello-xr-$(Get-Date -Format yyyyMMdd-HHmmss).log"
    $lines = Invoke-QuestAdb @('logcat','-d','-v','threadtime','-t','3000','hello_xr:V','OpenXR-Loader:V','OpenXR:V','NativeActivity:W','AndroidRuntime:E','libc:F','*:S')
    $lines | Set-Content -LiteralPath $log -Encoding UTF8
    Write-Host "Local log (review before sharing): $log"
    $lines | Select-String 'RuntimeName|XrEventDataSessionStateChanged|swapchain|Vulkan|XR_ERROR|FATAL|UnsatisfiedLinkError'
}
