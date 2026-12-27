# SheepDogVR on PC · SteamVR

[Home](../README.md) · [Français](README.fr.md) · [Controls](docs/controls.md) · [Standalone Quest](../Quest/README.md)

Your PC runs the game. You’ll need Windows x64, a GPU with Direct3D 12 and Vulkan support, the Visual C++ x64 runtime and a PC-connected headset. Testing used a Quest 3S over Quest Link.

## Install and play

[Manager 1.1.1](../Manager/README.md) remains suspended. Use the independent PCVR v1.1.6 launcher for this private release.

1. Sign in to GitHub. Download `SheepDogVR-Windows-x64.zip` and `SHA256SUMS.txt` from the [Classic release](https://github.com/GuyVil1/SheepDogVR/releases/tag/v1.1.6). Verify the ZIP digest and extract the entire archive to a new writable folder. Stop if Windows blocks it.
2. In PowerShell, from the extracted folder, run `.\Install-PCVR.ps1 -Launch`. The script installs under `%LOCALAPPDATA%\SheepDogVR\Classic` and prints the path to `SheepDogVR.exe`. Add `-Destination 'D:\VR Games'` for a different location.
3. Start SteamVR and set it as your active OpenXR runtime. In **Jouer → Choisir le dossier…**, select your PAL PC folder containing Levels, References, Musics, Voices and Bonus. Keep the folder available.
4. Select **Originales** to play now or **Anime ×4 → Préparer le pack…** and then **Upscalées** for HD. Click **Lancer en VR**. Open the installed launcher again for future sessions.

HD generation uses your PC’s Vulkan GPU. The kit includes the opening theme and Jungle. Use **Packs locaux** for personal packs. In-game soundtrack selection requires the full pack. This launcher keeps saves under `%LOCALAPPDATA%\SheepDogVR\windows-test\save-data`. Keep your previous installation and profile. Save migration from other launchers is not automatic.

**Updates** · To move from RC9 to v1.1.6, install the new ZIP alongside the old one as above. Keep the same profile. For future public releases, choose **Mises à jour → Vérifier les mises à jour**. [Checks and rollback](../docs/classic-updates.md).

The VR tutorial skips two camera exercises and takes you to the hub. In the options, you can anchor the virtual TV in place or have it follow your head.

<details>
<summary>PC view with SteamVR diagnostics</summary>

![Gameplay with SteamVR performance data](../docs/images/screenshots/steamvr.jpg)

The performance overlay comes from SteamVR. This capture shows one test session on a single setup.
</details>

## Credits and legal

Thanks to the authors and contributors of Rewooled. This community project is unaffiliated with the original rights holders. You must own the original game files. The download includes neither game archives nor derived texture packs. The MIT license does not cover the original game program, data or assets.

[Notice](NOTICE.md) · [License](LICENSE) · [Upstream credits](res/credits.txt) · [Technical documentation](docs/technical.md)
