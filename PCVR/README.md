# SheepDogVR on PC · SteamVR

[Home](../README.md) · [Français](README.fr.md) · [Controls](docs/controls.md) · [Standalone Quest](../Quest/README.md)

You need Windows x64, .NET Framework 4.8, the Visual C++ x64 runtime and a Direct3D 12 GPU. HD generation also requires Vulkan. The dedicated launcher uses French labels and works independently of the suspended Manager.

## Install and play

1. Download `SheepDogVR-Windows-x64.zip` and [SHA256SUMS.txt](https://github.com/GuyVil1/SheepDogVR/releases/download/v1.3.0/SHA256SUMS.txt) from [release 1.3.0](https://github.com/GuyVil1/SheepDogVR/releases/tag/v1.3.0). [Check the ZIP](../docs/classic-install.md) before extraction. If Windows blocks it, stop and leave protection enabled.
2. Extract **everything** into a new writable folder. Keep `runtime` next to `SheepDogVR.exe`. Open that executable.
3. Under **Jouer**, choose **ISO…** for your PAL PC Joliet disc image or **Dossier…** for the extracted game. The launcher checks and copies 563 files into `UserData`. Choose **Originales** to play right away.
4. Connect your headset and start SteamVR. Set SteamVR as your active OpenXR runtime. Tick **Enhanced** to try the available changes in the tutorial and levels 1 and 2. Click **Lancer en VR**.

## Saves and the December 30 revision

The version number is still 1.3.0. To replace the earlier download, keep the old installation and back up `UserData`. Extract the new ZIP separately. Before starting a game, use **Installation et sauvegardes → Importer un profil…** to select your previous profile. Check your saves before deleting anything. [Updates and rollback](../docs/classic-updates.md).

## Textures and controls

For HD, choose **Anime ×4 → Préparer le pack…** or import an existing HD-v0.1 pack, then select **Upscalées**. See `packs.md` in the ZIP to export textures to Quest. The opening theme and *Jungle* are included.

With modern controls, the right trigger sprints, the left trigger opens the gadget wheel and the right grip sneaks. Press the left grip to compare visuals. **Commandes historiques** restores sprint on the left grip and disables switching.

[Troubleshooting](docs/standalone-windows.en.md) · [Security advisory](../docs/security-002.md)

<details>
<summary>PC view with SteamVR diagnostics</summary>

![Gameplay with SteamVR performance data](../docs/images/screenshots/steamvr.jpg)

The performance overlay comes from SteamVR. This capture shows one test session on a single setup.
</details>

## Credits and legal

Thanks to the authors and contributors of Rewooled. This community project is unaffiliated with the original rights holders. You must own the original game files. The download includes neither game archives nor derived texture packs. The MIT license does not cover the original game program, data or assets.

[Notice](NOTICE.md) · [License](LICENSE) · [Upstream credits](res/credits.txt) · [Technical documentation](docs/technical.md)
