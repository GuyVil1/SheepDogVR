# Play SheepDogVR on Windows

[Home](../README.md) · [Français](standalone-windows.md) · [Controls](controls.md)

See the [PCVR 1.3.0 guide](../README.md) for installation, saves and optional packs. [Updates](../../docs/classic-updates.md).

## Troubleshooting

| Symptom | What to try |
|---|---|
| Launcher fails to open | Extract the whole ZIP again and check .NET Framework 4.8. |
| Game folder rejected | Select the folder above `Levels`. Install or mount the PC game first. |
| Headset stays blank | Check Quest Link and SteamVR, the active OpenXR runtime and the Direct3D 12 driver. Under **Installation et sauvegardes → OpenXR**, select SteamVR’s `bin\win64\openxr_loader.dll` if detection fails. |
| Missing MSVCP140 or VCRUNTIME140 | Install or repair the Microsoft Visual C++ x64 Redistributable. |
| HD unavailable or unchanged | Check the selected pack and **Upscalées**, then restart. Update the Vulkan driver if Anime generation fails. Missing or incompatible textures fall back to originals. |
