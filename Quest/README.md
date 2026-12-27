# SheepDogVR on Meta Quest 3 / 3S

[Home](../README.md) · [Français](README.fr.md) · [PCVR](../PCVR/README.md)

Play with Touch Plus controllers without SteamVR. The game and setup wizard share one ARM64 APK. ADB installation requires developer mode and USB debugging authorization.

## First install

1. Download `SheepDogVR-0.0.9-classic.6-arm64.apk` from the [private release](https://github.com/GuyVil1/SheepDogVR/releases/tag/quest-0.0.9-classic.6). Check its SHA-256 against `SHA256SUMS.txt`. Use your preferred sideloading tool or run `adb install -r SheepDogVR-0.0.9-classic.6-arm64.apk`.
2. Create `Download/SheepDogVR/game/` in shared headset storage. Add one compatible Joliet PAL PC ISO **or** one extracted game folder containing Levels, References, Musics, Voices and Bonus. Allow at least 510 MB of free space beyond the source, plus space for any packs.
3. Open SheepDogVR under **Unknown Sources**. Select **Download → SheepDogVR** and confirm **Use this folder**. The wizard reads the source, checks the files, imports them into private storage and starts VR.
4. Later launches check the installation and detect pack changes. The APK includes the opening theme and **Jungle** for the title screen. Levels use original music by default. You can add the separate full soundtrack pack under `Download/SheepDogVR/packs/audio/`.

## Optional HD textures

The headset imports finished packs. To generate your own on a Windows PC with Vulkan, extract the RC9 ZIP from the same release. Open PowerShell in that folder and set the path to your extracted PAL copy. You do not need to install or run PCVR.

~~~powershell
$report = Join-Path $env:TEMP ('classic-' + [guid]::NewGuid().ToString('N') + '.json')
.\runtime\python\python.exe -I -B .\runtime\upscale\catalog.py generate --game 'D:\Games\Sheep' --root .\packs --target quest --out $report
~~~

Copy the resulting `packs/textures/local-anime` folder into `Download/SheepDogVR/packs/textures/`. Keep the version folder and pack.json intact. Relaunch the game, choose HD in the graphics options and restart.

## Updates and checks

Update in place. Stop on signature conflict. Uninstalling or clearing app data may erase progress. The package is `org.sheepdogvr.original`, code 20, signed with the historical Android debug certificate.

A player confirmed a clean classic.5 install with only the ISO on Quest 3S. [Automated checks](../docs/classic-tests.md) covered both title WAVs, the crossfade and original music fallback on classic.6. Headset listening and visual timing remain unconfirmed. Quest 3 still needs physical testing. [Build guide](../docs/build.md).

[License](../LICENSE) · [Notices](../NOTICE.md) · [Credits](../PCVR/res/credits.txt)
