# SheepDogVR Manager 1.1.1

[Home](../README.md) · [Français](README.fr.md) · [PCVR](../PCVR/README.md) · [Quest](../Quest/README.md)

## Windows distribution

**Do not run unified Manager 1.1.1.** Windows Defender blocked a copy of the Manager. [The incident remains open](../docs/security-002.md). The new private download omits that executable. Stop if your security software raises an alert.

- [Install and run PCVR](../PCVR/README.md) using the dedicated RC9 launcher.
- [Install Quest](../Quest/README.md) directly with the APK wizard.

### Manager compatibility

The [release](https://github.com/GuyVil1/SheepDogVR/releases/tag/quest-0.0.9-classic.6) retains `SheepDogVR-Windows-x64.zip`, the exact RC8 archive referenced by the embedded 1.1.1 catalog. The Manager looked for that unopened archive beside the executable to install PCVR, prepare HD textures and launch the game. This compatibility archive is separate from the RC9 kit.

The published catalog is a package inventory. Manager 1.1.1 does not automatically load a local catalog or authenticate against a private GitHub release. Its old Quest workflow targets code 17. Use the classic.6 APK directly.

Keep existing profiles and backups, including paired .dat and .sha256 files. [Manager history](../docs/manager-003.md) · [Notices](../NOTICE.md)
