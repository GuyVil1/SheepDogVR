# SheepDogVR Manager 1.1.1

> **Archived guide. All instructions below are on hold.** Manager 1.1.1 is suspended. Do not download or run it. The independent package is awaiting verification. [Status](../docs/security-002.md)

[Home](../README.md) · [Français](README.fr.md) · [PCVR](../PCVR/README.md) · [Quest](../Quest/README.md)

## Install on Windows

Use Windows x64 with .NET Framework 4.8, Windows PowerShell 5.1 and an up-to-date Vulkan graphics driver. You need your own **extracted PAL PC game**. The Manager cannot read an ISO.

1. Save `SheepDogVR-Manager.exe` in a writable folder. From the [same release](https://github.com/GuyVil1/SheepDogVR/releases/tag/manager-v1.1.1), download the package for the edition you want. Keep its original name and put it next to the Manager.

   | Edition | File |
   |---|---|
   | PCVR v1.1.6-rc.8 | `SheepDogVR-Windows-x64.zip` (leave compressed) |
   | Quest 0.0.9-polish.3 | `SheepDogVR-0.0.9-polish.3-arm64.apk` |

2. Open the Manager and select **English**. Under **Files and storage**, use **Change** to choose separate folders for PCVR, imported files and the HD cache. Choose **Import** and select the parent folder of `Levels`, `References`, `Musics`, `Voices` and `Bonus`.
3. For Quest only, [connect your headset](../Quest/README.md) and choose **Detect USB**. The Manager can fetch [Android Platform Tools](https://developer.android.com/tools/releases/platform-tools) with your consent if ADB is missing. If verification fails, install the official tools manually.
4. Choose **Install** for the selected edition. The first install generates Anime ×4 textures locally, even for Quest alone. If interrupted, retry with the same cache to reuse verified batches. You can select original textures in the game.

While the repository is private, sign in to GitHub in your browser with an authorized account to get the files. The Manager can install verified local packages even if its online check fails. Installed games work offline.

## Keep your progress

- Close the game before maintenance. Back up all three slots in **Maintenance**. Keep the `.dat` and `.sha256` files together and restore only to the same edition.
- Update or repair each edition separately. For PCVR, use **Locate PCVR** to find an existing installation. **Change** copies and verifies a move before switching folders. Keep the Manager in place if you use its desktop shortcut.
- Quest updates require the same signing key. Never uninstall to bypass a signature mismatch. Removing the app can erase saves and imported data.

<details>
<summary>Verification and development</summary>

The Manager checks packages against the SHA-256 values in its catalog. The [release](https://github.com/GuyVil1/SheepDogVR/releases/tag/manager-v1.1.1) also lists `catalog.json` and `SHA256SUMS.txt`. Hashes check integrity and do not authenticate the publisher. See the [build guide](../docs/build.md) and [development commands](README.fr.md#compilation).
</details>
