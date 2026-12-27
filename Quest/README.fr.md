# SheepDogVR sur Meta Quest 3 / 3S

[Accueil](../README.fr.md) · [English](README.md) · [Guide du Manager](../Manager/README.fr.md) · [PCVR](../PCVR/README.fr.md)

Jouez en autonomie avec les manettes Touch Plus. Le PC Windows sert à l’installation et aux mises à jour. Vous pouvez ensuite jouer sans câble, sans PCVR et sans SteamVR.

1. Téléchargez le Manager **1.1.1** et `SheepDogVR-0.0.9-polish.3-arm64.apk` depuis la [version stable](https://github.com/GuyVil1/SheepDogVR/releases/tag/manager-v1.1.1). Placez-les ensemble dans un dossier accessible en écriture.
2. Activez le mode développeur du Quest. Branchez un seul casque avec un câble USB de données. Mettez le casque et autorisez le débogage USB.
3. Dans le Manager, cliquez sur **Détecter en USB**. Suivez le [guide d’installation](../Manager/README.fr.md) pour importer votre exemplaire PC PAL extrait et installer Quest. Le Manager génère les textures HD sur le PC et les transfère avec les données du jeu.
4. Attendez la fin du transfert, débranchez le câble et ouvrez SheepDogVR dans **Sources inconnues** depuis la bibliothèque du casque.

**Mise à jour d’une installation existante** — Sauvegardez vos parties dans **Maintenance**. En cas de conflit de signature, arrêtez la procédure et récupérez un APK signé avec la clé d’origine. Une désinstallation peut effacer vos données.

<details>
<summary>Notes de développement et commandes ADB</summary>

La version `0.0.9-polish.3` (code 17) utilise `org.sheepdogvr.original`, ARM64, Vulkan et OpenXR. Sur le Quest 3S testé, la résolution à 100 % correspond à 1680 × 1760 par œil, avec MSAA 4× et une cible de 72 Hz. Le Quest 3 reste à tester physiquement.

### ADB

Après [compilation](../docs/build.md), définissez `$game` avec le dossier du jeu PC et `$pack` avec le répertoire privé `06_Pack_HD` conforme au manifeste HD-v0.1. Les transferts manuels utilisent `run-as` sur un APK de développement. Exécutez ces commandes à la racine du dépôt uniquement pour les essais techniques.

~~~powershell
.\Quest\tools\quest-006\Install-Engine.ps1
.\Quest\tools\quest-003\Transfer-OriginalData.ps1 -GameDir $game
.\Quest\tools\quest-008\Transfer-HD.ps1 -PackRoot $pack
.\Quest\tools\quest-006\Start-Engine.ps1
.\Quest\tools\quest-006\Get-EngineLogs.ps1
~~~
</details>

[Licence](../LICENSE) · [Mentions](../NOTICE.md) · [Crédits](../PCVR/res/credits.txt)
