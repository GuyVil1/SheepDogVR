# Build and update one edition

> Builds and public distribution are on hold pending the [SECURITY-002 checks](security-002.md). Manager 1.1.1 is suspended indefinitely.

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

Each entry in [versions.json](../Tools/versions.json) has a separate output under out/EDITION/VERSION with manifest.json and SHA256SUMS.txt. Bump only the selected entry and its native version (Gradle versionCode and versionName for Android). Keep filenames and version checks synchronized. Build only that edition and verify its hash against a trusted manifest before installation. Windows users can extract the verified ZIP into a new folder and retain the previous folder. Quest updates use adb install -r with the same signing key. Never uninstall to bypass a signature mismatch. Build the [Windows Manager](../Manager/README.md) from both verified deliveries.
