[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Python,
    [Parameter(Mandatory)][string]$Csc,
    [Parameter(Mandatory)][string]$AnimeWindowsArchive,
    [Parameter(Mandatory)][string]$AnimeModelArchive,
    [Parameter(Mandatory)][string]$OpenMpDll,
    [string]$CMake = 'cmake',
    [string]$SdlSource,
    [string]$ImguiSource
)
$ErrorActionPreference = 'Stop'
$pc = (Resolve-Path "$PSScriptRoot\..\PCVR").Path
$build = "$pc\build-vr"
$v = (Get-Content "$PSScriptRoot\versions.json" -Raw | ConvertFrom-Json).PCVR.version
$config = @('-S',$pc,'-B',$build,'-G','Visual Studio 17 2022','-A','x64',
    '-DSDW_ENABLE_VR=ON','-DSDW_STANDALONE_WINDOWS_PACKAGE=ON',
    "-DSDW_VERSION:STRING=$v",'-DSDW_REPOSITORY:STRING=',"-DPython3_EXECUTABLE=$Python",
    "-DFETCHCONTENT_SOURCE_DIR_SDL3=$SdlSource","-DFETCHCONTENT_SOURCE_DIR_IMGUI=$ImguiSource")
& $CMake @config
if ($LASTEXITCODE) {throw 'CMake configuration failed'}
& $CMake --build $build --config Release --target SheepD3D SheepLauncher --parallel 4
if ($LASTEXITCODE) {throw 'Windows compilation failed'}
$package = @{} + $PSBoundParameters
$package.Remove('CMake')
& "$pc\tools\standalone\package.ps1" @package -BuildDirectory $build -Version $v
& "$PSScriptRoot\Export-Edition.ps1" PCVR
