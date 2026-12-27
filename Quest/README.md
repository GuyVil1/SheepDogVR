# SheepDogVR · Meta Quest 3 / 3S

**[Télécharger le Manager Windows · Download Windows Manager](https://github.com/GuyVil1/SheepDogVR/releases/download/manager-v1.1.1/SheepDogVR-Manager.exe)**

[Français](../README.fr.md) · [English](../README.md) · [Manager](../Manager/README.md)

Installez l’édition autonome avec le Manager Windows, votre jeu PC PAL extrait et une connexion USB. Activez le mode développeur puis autorisez le débogage dans le casque. Dans le Manager, cliquez sur **Installer** sous Quest. Après installation, débranchez le casque et ouvrez **Sources inconnues**.

Use the Windows Manager, your extracted PAL PC game and a USB data cable. Enable developer mode and allow USB debugging in the headset. Select **Install** under Quest. Unplug the headset and open **Unknown Sources** to play. PCVR is optional.

Version 0.0.9-polish.3 · code 17 · Android ARM64 · Vulkan · OpenXR · Touch Plus · Quest 3S testé / tested.

## Développement · Development

[Build first / Compiler](../docs/build.md). Use a developer headset with USB debugging authorized. Depuis la racine du dépôt, définir $game avec le dossier PC contenant References et $pack avec le dossier privé 06_Pack_HD si disponible.

~~~powershell
.\Quest\tools\quest-006\Install-Engine.ps1
.\Quest\tools\quest-003\Transfer-OriginalData.ps1 -GameDir $game
# Optional / facultatif
.\Quest\tools\quest-008\Transfer-HD.ps1 -PackRoot $pack
.\Quest\tools\quest-006\Start-Engine.ps1
.\Quest\tools\quest-006\Get-EngineLogs.ps1
~~~

The HD transfer requires the approved HD-v0.1 manifest. Les outils de transfert utilisent run-as sur un APK de développement. Conserver la clé Android privée pour les mises à jour. En cas de conflit de signature, arrêter et retrouver la clé précédente. Une désinstallation peut effacer les données. Ne jamais déposer ici de clé ni de données du jeu.
