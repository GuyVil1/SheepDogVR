# SheepDogVR on Meta Quest 3 / 3S

[Home](../README.md) · [Français](README.fr.md) · [Manager guide](../Manager/README.md) · [PCVR](../PCVR/README.md)

Play standalone with Touch Plus controllers. You need a Windows PC for installation and updates. You can play without a cable, PCVR or SteamVR.

1. Download Manager **1.1.1** and `SheepDogVR-0.0.9-polish.3-arm64.apk` from the [stable release](https://github.com/GuyVil1/SheepDogVR/releases/tag/manager-v1.1.1). Keep both files in the same writable folder.
2. Enable developer mode on your Quest. Connect one headset with a USB data cable, put it on and allow USB debugging.
3. In the Manager, select **English**, then **Detect USB**. Follow the [installation guide](../Manager/README.md) to import your extracted PAL PC copy and install Quest. The Manager generates HD textures on the PC and transfers them along with your game data.
4. Once the transfer finishes, disconnect USB and open SheepDogVR from **Unknown Sources** in your headset’s app library.

**Updating an existing installation?** Back up your saves in **Maintenance**. If the signature differs, stop and get a package signed with the original key. Uninstalling can erase your game data.

<details>
<summary>Developer notes</summary>

Build `0.0.9-polish.3` (versionCode 17) uses `org.sheepdogvr.original`, ARM64, Vulkan and OpenXR. The tested Quest 3S configuration used 100% resolution (1680 × 1760 per eye), 4× MSAA and a 72 Hz target. Quest 3 has not been physically verified.

See the [build guide](../docs/build.md). Development transfers use ADB `run-as` and require a debuggable APK. The HD manifest must match HD-v0.1. The [manual commands](README.fr.md#adb) are for development only.
</details>

[License](../LICENSE) · [Notices](../NOTICE.md) · [Credits](../PCVR/res/credits.txt)
