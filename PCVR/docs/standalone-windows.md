# Jouer à SheepDogVR sous Windows

[Accueil](../README.fr.md) · [English](standalone-windows.en.md) · [Commandes](controls.fr.md)

Suivez le [guide PCVR 1.3.0](../README.fr.md) pour l’installation, les sauvegardes et les packs. [Mises à jour](../../docs/classic-updates.md).

## Dépannage

| Problème | À vérifier |
|---|---|
| Le lanceur ne s’ouvre pas | Extrayez à nouveau tout le ZIP et vérifiez .NET Framework 4.8. |
| Dossier du jeu refusé | Installez ou montez la copie PC et choisissez le dossier parent de `Levels`. |
| Écran noir dans le casque | Vérifiez Quest Link, SteamVR, l’environnement OpenXR actif et le pilote Direct3D 12. Si la détection échoue, choisissez le fichier `bin\win64\openxr_loader.dll` de SteamVR dans **Installation et sauvegardes → OpenXR**. |
| MSVCP140 ou VCRUNTIME140 manquant | Installez ou réparez le redistribuable Microsoft Visual C++ x64. |
| HD absente ou inchangée | Vérifiez le pack choisi et **Upscalées**, puis redémarrez. Mettez à jour le pilote Vulkan si Anime échoue. Le jeu reprend les textures originales pour les éléments absents ou incompatibles. |
