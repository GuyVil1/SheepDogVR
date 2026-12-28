#requires -Version 5.1
param([Parameter(Mandatory)][ValidateSet('Quest','PCVR')][string]$Edition,
 [string]$VS="${env:ProgramFiles(x86)}\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake",
 [string]$PcDeps)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot\..\..").Path
$py="$env:LOCALAPPDATA\Python\pythoncore-3.15-64\python.exe"
$cm="$VS\CMake\bin\cmake.exe"
$b="$root\out\Classic\classic-120\$Edition"
New-Item -ItemType Directory -Force $b|Out-Null
$cfg=@('-S',"$root\$Edition",'-B',$b,'-DSDW_ENABLE_VR=ON','-DFETCHCONTENT_FULLY_DISCONNECTED=ON',"-DPython3_EXECUTABLE=$py",'-DSDW_REPOSITORY:STRING=')
if($Edition -eq 'PCVR'){
 if(!$PcDeps){$PcDeps="$root\..\backups\SheepDogVR\build-vr\_deps"}
 $deps=(Resolve-Path -LiteralPath ([IO.Path]::GetFullPath($PcDeps))).Path
 $cfg+=@('-G','Visual Studio 17 2022','-A','x64','-DSDW_STANDALONE_WINDOWS_PACKAGE=ON','-DSDW_VERSION:STRING=v1.2.0',"-DFETCHCONTENT_SOURCE_DIR_SDL3=$deps\sdl3-src","-DFETCHCONTENT_SOURCE_DIR_IMGUI=$deps\imgui-src")
}else{
 $ndk="$env:LOCALAPPDATA\Android\Sdk\ndk\27.1.12297006"
 $cfg+=@('-G','Ninja',"-DCMAKE_MAKE_PROGRAM=$VS\Ninja\ninja.exe","-DCMAKE_TOOLCHAIN_FILE=$ndk\build\cmake\android.toolchain.cmake",
 '-DANDROID_ABI=arm64-v8a','-DANDROID_PLATFORM=android-29','-DANDROID_STL=c++_shared','-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON',
 '-DCMAKE_BUILD_TYPE=Release',"-DFETCHCONTENT_SOURCE_DIR_SDL3=$root\Quest\build-quest-008\native\SDL",
 '-DSDW_ANDROID_ORIGINAL=ON','-DSDW_QUEST_XR=ON','-DSDW_QUEST_GAMEPLAY=ON','-DSDW_VERSION:STRING=1.2.0-classic.9')
}
$ErrorActionPreference="Continue"
& $cm @cfg -Wno-deprecated *> "$b\configure.log"
if($LASTEXITCODE){throw "Configure $b\configure.log"}
& $cm --build $b --config Release --target SheepD3D --parallel 5 *> "$b\build.log"
if($LASTEXITCODE){throw "Build $b\build.log"}
 $ErrorActionPreference="Stop"
if($Edition -eq 'Quest'){
 & "$ndk\toolchains\llvm\prebuilt\windows-x86_64\bin\llvm-strip.exe" --strip-unneeded -o "$b\release-main.so" "$b\libmain.so"
 if($LASTEXITCODE){throw "Strip libmain"}
 Get-FileHash "$b\release-main.so"
}else{Get-FileHash "$b\Release\SheepD3D.exe"}
