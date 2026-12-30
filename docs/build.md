# Build and update one edition

**Source scope.** The [1.3.0 release](https://github.com/GuyVil1/SheepDogVR/releases/tag/v1.3.0) was built from the separate D044 consolidation recorded in [HANDOVER](../HANDOVER.md). The tag points to an earlier Classic source snapshot. The following procedures document historical builds and require private inputs. They cannot reproduce the shipped binaries by themselves. For installation use the [Windows](../PCVR/README.md) or [Quest](../Quest/README.md) guide.

## Earlier Classic builds

For the earlier Classic workflow, use a clean checkout of the matching revision and the pinned inputs in [Check-Inputs.ps1](../Tools/Classic/Check-Inputs.ps1). The assembler requires the original RC8 Windows ZIP and polish.3 APK under `out/launch/download`, the existing Android toolchain, signing key, SDL Java sources, the two verified title WAVs and the reference extracted PC PAL copy. Never put the game, derived packs, logs or keys in Git.

~~~powershell
.\Tools\Classic\quest\Build-Android.ps1 -GameDir 'D:\Games\Sheep'
.\Tools\Classic\Build.ps1 -Edition PCVR
~~~

Use the Quest script for code 21 and the independent PCVR build for v1.1.6. Retain the [release naming and digest rules](classic-updates.md). The older Windows Quest kit targets code 18. Check the SHA-256 and signing certificate before any in-place update. [Tests and provenance](classic-tests.md) · [Security status](security-002.md).

## Historical build procedures

The following instructions concern earlier unified releases. Tools/versions.json still describes RC8 and polish.3.

Run in Windows PowerShell from the checkout root. Use a short path if Windows path limits are enabled. Paths containing spaces are supported. Start with a clean output directory. Scripts refuse to overwrite a previous versioned delivery. Move that edition’s previous output and Windows staging folder to a private archive before repeating.

## PCVR

Use Visual Studio 2022 Build Tools with C++, Windows SDK, Roslyn, .NET Framework 4.8, CMake and x64 Python with Pillow. Supply the official [Anime dependencies](../PCVR/tools/standalone/anime-notices/PROVENANCE.md). The packager verifies their hashes. Set the six variables to your local paths.

~~~powershell
.\Tools\Build-PCVR.ps1 -Python $python -Csc $csc -CMake $cmake -AnimeWindowsArchive $windowsZip -AnimeModelArchive $modelZip -OpenMpDll $vcomp
~~~

By default CMake fetches SDL 817e5aa174d66b3c88259efd140c743a703e7a35 and Dear ImGui v1.91.9. For disconnected builds pass matching clean source directories with -SdlSource and -ImguiSource. Keep the staging directory PCVR/dist for host tests. The wrapper builds both Release executables, compiles the existing C# launcher, stages the portable runtime and creates the ZIP and manifests.

## Quest

Install Android Studio with its bundled JDK, SDK platform 36, Build Tools 36.0.0, NDK 27.1.12297006, platform-tools, Visual Studio 2022 Build Tools with CMake and Ninja, and Python 3.15 x64. Scripts default to the standard local SDK, Android Studio and Python installation locations. Use a private cache outside Git.

~~~powershell
$env:SDW_SDK_ROOT = Join-Path $env:LOCALAPPDATA 'SheepDogVR-SDK'
.\Tools\Build-Quest.ps1 -SdkRoot $env:SDW_SDK_ROOT
~~~

Use -Offline with a populated cache including Gradle dependencies. The build obtains pinned OpenXR 1.1.65, Gradle 9.3.1 and SDL, builds the loader via Hello XR, and checks native libraries, APK layout, alignment and signature. This produces a development APK. [USB deployment](../Quest/README.md) is a separate step.

## Checks and updates

~~~powershell
.\Tools\Test-Host.ps1 -GameDirectory $game -HdPackDirectory $hdCandidate -OriginalsManifest $manifest -Csc $csc -Python $python
& $python -B Tools/audit.py
~~~

Use the HD-v0.1 candidate directory containing retexture and the private 01_Originals/manifest.json. Tests use disposable profiles. The audit checks the Git index and requires the complete public Git history. Inspect the diff and notices as well.

Each entry in [versions.json](../Tools/versions.json) has a separate output under out/EDITION/VERSION with manifest.json and SHA256SUMS.txt. Bump only the selected entry and its native version (Gradle versionCode and versionName for Android). Keep filenames and version checks synchronized. Build only that edition and verify its hash against a trusted manifest before installation. Windows users can extract the verified ZIP into a new folder and retain the previous folder. Quest updates use adb install -r with the same signing key. Never uninstall to bypass a signature mismatch. The [Windows Manager](../Manager/README.md) is suspended.
