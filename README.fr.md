# SheepDogVR

[English](README.md) · [Versions et téléchargements](https://github.com/GuyVil1/SheepDogVR/releases) · [Guide du Manager](Manager/README.md)

Jouez à **Une faim de loup** en VR avec votre exemplaire PC PAL. SheepDogVR s’appuie sur Rewooled. Un seul Manager Windows gère les deux éditions.

| Édition | Configuration | Référence |
| --- | --- | --- |
| [PCVR](PCVR/README.fr.md) | Windows x64, D3D12 et OpenXR | v1.1.6-rc.6 |
| [Quest](Quest/README.md) | Android ARM64, Vulkan, OpenXR et Touch Plus | 0.0.8-hd.1 |

## Première installation

1. Dans les versions GitHub, cherchez **SheepDogVR Manager 1.0.0**. Placez SheepDogVR-Manager.exe dans un dossier Windows où vous pouvez écrire. Pour une installation locale, placez le ZIP PCVR ou l’APK Quest à côté du Manager sans le renommer.
2. Cliquez sur **Importer** et choisissez le dossier extrait contenant Levels et References. Le Manager copie les données nécessaires dans votre profil Windows.
3. Choisissez **Installer / Mettre à jour** pour votre édition. La première installation prépare automatiquement Anime ×4 sur le GPU Vulkan du PC. Après une pause, relancez l’installation pour reprendre.
4. Cliquez sur **Jouer**. Sur Quest, vous pouvez ensuite débrancher le câble et relancer le jeu depuis les sources inconnues.

Pour Quest uniquement, activez le mode développeur, connectez le casque en USB et autorisez le débogage. L’installation Quest fonctionne sans PCVR. Le Manager peut télécharger les outils Android de Google avec votre accord. L’APK fonctionne en mode développement et requiert la même clé pour une mise à jour. Ne désinstallez jamais l’application pour résoudre une incompatibilité de signature.

Le jeu et les textures HD restent privés. Les références ont été essayées sur Quest 3S. La nouvelle installation par Manager attend un essai physique. Le [ZIP Windows RC6 historique](https://github.com/GuyVil1/SheepDogVR/releases/tag/v1.1.6-rc.6) reste disponible.

[Compilation](docs/build.md) · [Licence](LICENSE) · [Mentions](NOTICE.md) · [Composants Anime](PCVR/tools/standalone/anime-notices/PROVENANCE.md)
