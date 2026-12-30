# SheepDogVR on Meta Quest 3 / 3S

[Home](../README.md) · [Français](README.fr.md) · [PCVR](../PCVR/README.md)

The ARM64 APK includes the VR application and setup wizard. Once your game is imported, play offline with Touch Plus. You do not need the PCVR edition.

## First install

1. Get `SheepDogVR-1.3.0-classic.10-code24-arm64.apk` from [release 1.3.0](https://github.com/GuyVil1/SheepDogVR/releases/tag/v1.3.0) and [check its SHA-256](../docs/classic-install.md). For ADB, enable developer mode, connect via USB and approve debugging in the headset. Run the command below in your download folder with Android platform tools on PATH.
2. Create `Download/SheepDogVR/` on the headset’s shared storage and put **one PAL PC Joliet ISO** there. For an extracted copy, put `Levels`, `References`, `Musics`, `Voices` and `Bonus` inside `Download/SheepDogVR/game/`. Use one source. Allow 510 MB of free space beyond the source, plus space for optional packs.
3. Open SheepDogVR in **Unknown Sources**. Select **SheepDogVR** inside Download and approve **Use this folder**. Wait for verification and import.
4. Choose Classic or **Experimental Enhanced · levels 1 and 2**. The tutorial uses Classic or HD. With [modern controls](../PCVR/docs/controls.md), press the left grip to compare. The opening theme and *Jungle* are included.

~~~powershell
adb install -r ".\SheepDogVR-1.3.0-classic.10-code24-arm64.apk"
~~~

## Optional HD textures

The headset imports finished packs. To generate your own on a Windows PC with Vulkan, extract the PCVR v1.3.0 ZIP from the same release. Open PowerShell in that folder and set the path to your extracted PAL copy. You do not need to install or run PCVR.

~~~powershell
$report = Join-Path $env:TEMP ('classic-' + [guid]::NewGuid().ToString('N') + '.json')
.\runtime\python\python.exe -I -B .\runtime\upscale\catalog.py generate --game 'D:\Games\Sheep' --root .\packs --target quest --out $report
~~~

Copy the resulting `packs/textures/local-anime` folder into `Download/SheepDogVR/packs/textures/`. Keep the version folder and `pack.json` intact. Optional audio packs go into `Download/SheepDogVR/packs/audio/`. For textures, relaunch the game, choose HD in the graphics options and restart.

## Updates

[Update in place](../docs/classic-updates.md). Stop on a signature or version conflict. Uninstalling or clearing app data may erase progress.

`org.sheepdogvr.original` · `1.3.0-classic.10` · code 24 · ARM64 · historical Android debug certificate. Tested on Quest 3S. Quest 3 and steady 72 Hz remain unconfirmed.

[License](../LICENSE) · [Notices](../NOTICE.md) · [Credits](../PCVR/res/credits.txt)
