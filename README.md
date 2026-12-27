# SheepDogVR

[Français](README.fr.md) · [Manager guide](Manager/README.md) · [Release notes](https://github.com/GuyVil1/SheepDogVR/releases/tag/manager-v1.1.1)

**[Download SheepDogVR Manager 1.1.1 for Windows x64](https://github.com/GuyVil1/SheepDogVR/releases/download/manager-v1.1.1/SheepDogVR-Manager.exe)** (17.5 MiB)

Play **Sheep, Dog ’n’ Wolf** through Ralph’s eyes. Sneak past Sam, combine ACME gadgets and bring back the sheep in this unofficial VR adaptation by Belgium Video Gaming, built on [Rewooled](https://github.com/SDW-Community/Sheep-Dog-n-Wolf-Rewooled).

## Choose an edition

| Edition | To play | To install |
|---|---|---|
| [PCVR](PCVR/README.md) | Windows x64 PC, Direct3D 12, headset and OpenXR runtime | Choose **PCVR** in the Manager |
| [Standalone Quest](Quest/README.md) | Meta Quest 3 or 3S and Touch Plus controllers | Choose **Quest** and connect the headset over USB |

Install either edition independently. After installing on Quest, unplug the cable and play without a PC. Standalone testing was performed on Quest 3S.

## First installation

You need your own extracted **PAL PC** copy of the game and a Windows x64 PC with .NET Framework 4.8, Windows PowerShell 5.1 and a current Vulkan graphics driver. The Manager prepares HD textures locally for either edition.

1. For online installation, download just the **Manager**. Save it in a writable folder, launch it and select **English**.
2. Click **Import** and choose the folder containing `Levels`, `References`, `Musics`, `Voices` and `Bonus`. Use **Change** to choose your storage locations.
3. For Quest, enable developer mode, connect the headset with a USB data cable and allow USB debugging in the headset. The Manager can install Android tools with your permission.
4. Click **Install** for the edition you want. The Manager retrieves the matching package and checks its SHA-256. The first Anime ×4 texture generation can take several minutes. After a pause, click **Install** again to resume.
5. For PCVR, start your OpenXR runtime and click **Play**. For Quest, open **Unknown Sources** on the headset to launch the game.

## In the game

The opening theme and Jungle are included. The campaign uses the original music by default. Switching to remastered music requires the complete optional pack. In the settings you can switch between original and HD textures and adjust VR comfort and the virtual TV.

## Updates and saves

The Manager checks for stable releases on startup. Close the game, back up your saves under **Maintenance** and select **Update** for the edition you want. Restart the Manager after updating the Manager itself. If Android reports a signing conflict, stop the installation. Uninstalling can erase your saves.

For offline setup, put the unmodified PCVR ZIP or Quest APK from the [same release](https://github.com/GuyVil1/SheepDogVR/releases/tag/manager-v1.1.1) beside the Manager. Leave the ZIP compressed. Have ADB ready for Quest. Installed games can be played offline.

[Controls](PCVR/docs/controls.md) · [Build guide](docs/build.md) · [License](LICENSE) · [Notices and credits](NOTICE.md) · [Anime dependencies](PCVR/tools/standalone/anime-notices/PROVENANCE.md)
