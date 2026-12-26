param([switch]$Rebuild, [switch]$Offline)
$ErrorActionPreference = 'Stop'
& "$PSScriptRoot\..\quest-002\Build-Apk.ps1" -OriginalData -Rebuild:$Rebuild -Offline:$Offline
