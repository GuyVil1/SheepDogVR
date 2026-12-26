# SheepDogVR

[Français](README.fr.md) · [Releases and downloads](https://github.com/GuyVil1/SheepDogVR/releases) · [Manager guide](Manager/README.md)

Play **Sheep, Dog 'n' Wolf** in VR with your own PAL PC game data. SheepDogVR builds on Rewooled. One Windows Manager handles both editions independently.

| Edition | Platform | Baseline |
| --- | --- | --- |
| [PCVR](PCVR/README.md) | Windows x64, D3D12 and OpenXR | v1.1.6-rc.6 |
| [Quest](Quest/README.md) | Android ARM64, Vulkan, OpenXR and Touch Plus | 0.0.8-hd.1 |

## First installation

1. Look for **SheepDogVR Manager 1.0.0** in GitHub Releases. Save SheepDogVR-Manager.exe in a writable Windows folder. For local setup put the unmodified PCVR ZIP or Quest APK next to the executable.
2. Select **English**, then **Import** and choose the extracted folder containing Levels and References. The Manager copies the required data to your local profile.
3. Choose **Install / Update** for one edition. The first installation prepares Anime ×4 using your PC’s Vulkan GPU. Pause HD generation and run installation again to resume.
4. Click **Play**. Quest users can unplug USB and relaunch from Unknown Sources.

For Quest, enable developer mode and allow USB debugging. Quest installation works without PCVR. The Manager can download Google Android Platform Tools with your consent. This development APK needs a matching signing key for updates. Never uninstall to bypass a signature mismatch.

Game files and restored textures stay private. The baselines were tested on Quest 3S. The new Manager installation path still needs a headset test. The [historical Windows RC6 package](https://github.com/GuyVil1/SheepDogVR/releases/tag/v1.1.6-rc.6) remains available.

[Build guide](docs/build.md) · [License](LICENSE) · [Notice](NOTICE.md) · [Anime dependencies](PCVR/tools/standalone/anime-notices/PROVENANCE.md)
