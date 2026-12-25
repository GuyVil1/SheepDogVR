# Play SheepDogVR on Windows

[Home](../README.md) · [Français](standalone-windows.md) · [Controls](controls.md)

The RC5 launcher uses French labels. You can select your language in VR.

## Install and connect

1. Download the Windows ZIP from the [RC5 release](https://github.com/GuyVil1/SheepDogVR/releases/tag/v1.1.6-rc.5). Extract everything into a new writable folder on your PC. Keep the launcher and the `runtime` folder together.
2. Open **SheepDogVR.exe**. Under **Jouer**, click **Choisir le dossier…** and select the parent of `Levels` in your complete PC game installation. Include the audio files. A mounted PC disc image works if the drive exposes that folder. PS1 images and CUE files are unsupported.
3. Connect your Quest 3S through Quest Link and start SteamVR. In SteamVR settings, select SteamVR as your active OpenXR runtime.
4. Choose **Originales** for a first run and click **Lancer en VR**. At the title, choose a new game and an empty slot. The hub opens with level 1 available and the tutorial marked complete.

Use **Options VR → Langues et audio** to change the language. For future sessions, **Selon les Options VR** follows your saved texture preference. An explicit launcher choice overrides it for the initial launch.

## Optional HD textures

Allow at least 512 MiB of free space. In **Jouer**, choose **Anime ×4** and click **Préparer le pack…**. The launcher generates textures from your copy using the bundled tools. You need a Vulkan driver, with no separate Python or model setup. Wait for completion, select **Upscalées**, then launch. Changing quality in VR requires a restart. Save your progress first.

- **Aperçu CPU** uses interpolation and works without Vulkan. **HD-v0.1** imports an existing compatible pack from the folder containing `retexture`.
- **Interrompre la génération** stops the job safely. A new run starts from the beginning. You can always play with **Originales**.

## Saves and preferences

Each of the three slots holds a separate game. Confirming replacement overwrites that slot. In the hub, use the save command when available. Choose Load at the title to continue.

Under **Installation et sauvegardes**, **Ouvrir le dossier** opens your Windows profile. With the game closed, back up the entire profile before switching PCs. Saves and VR options are in `save-data`, local texture packs in `packs`. **Importer un profil…** copies the slots and preferences from a folder containing `Progress.dat` into a fresh profile only. You can also add a Start menu shortcut here.

## Updates

The optional **Mises à jour** checker looks for stable releases. No repository is set initially. Use `GuyVil1/SheepDogVR` to configure it. **Download release candidates manually** from [Releases](https://github.com/GuyVil1/SheepDogVR/releases). Close the game, extract to a fresh folder and open the new executable. Your profile stays outside the installation.

For updates installed by the launcher, **Restaurer la version précédente** rolls back the application. If necessary, hold Shift while starting the base launcher.

## Troubleshooting

| Symptom | What to try |
|---|---|
| Launcher fails to open | Extract the whole ZIP again and check .NET Framework 4.8. |
| Game folder rejected | Select the folder above `Levels`. Install or mount the PC game first. |
| Headset stays blank | Check Quest Link and SteamVR, the active OpenXR runtime and the Direct3D 12 driver. Under **Installation et sauvegardes → OpenXR**, select SteamVR’s `bin\win64\openxr_loader.dll` if detection fails. |
| Missing MSVCP140 or VCRUNTIME140 | Install or repair the Microsoft Visual C++ x64 Redistributable. |
| HD unavailable or unchanged | Check the selected pack and **Upscalées**, then restart. Update the Vulkan driver if Anime generation fails. Missing or incompatible textures fall back to originals. |
