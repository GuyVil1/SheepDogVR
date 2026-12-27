# SheepDogVR

[English](README.md) · [Guide du Manager](Manager/README.md) · [Notes de version](https://github.com/GuyVil1/SheepDogVR/releases/tag/manager-v1.1.1)

**[Télécharger SheepDogVR Manager 1.1.1 pour Windows 64 bits](https://github.com/GuyVil1/SheepDogVR/releases/download/manager-v1.1.1/SheepDogVR-Manager.exe)** (17,5 Mio)

Redécouvrez **Une faim de loup** à travers les yeux de Ralph. Déjouez la surveillance de Sam, combinez les gadgets ACME et ramenez les moutons dans cette adaptation VR non officielle de Belgium Video Gaming, basée sur [Rewooled](https://github.com/SDW-Community/Sheep-Dog-n-Wolf-Rewooled).

## Choisir une édition

| Édition | Pour jouer | Pour installer |
|---|---|---|
| [PCVR](PCVR/README.fr.md) | PC Windows 64 bits, Direct3D 12, casque et runtime OpenXR | Choisissez **PCVR** dans le Manager |
| [Quest autonome](Quest/README.md) | Meta Quest 3 ou 3S, manettes Touch Plus | Choisissez **Quest** et branchez le casque en USB |

Les éditions sont indépendantes. Sur Quest, vous pouvez débrancher le câble et jouer sans PC après l’installation. Le Quest 3S est le modèle testé en autonomie.

## Première installation

Prévoyez votre propre exemplaire **PC PAL** du jeu, extrait dans un dossier, et un PC Windows 64 bits avec .NET Framework 4.8, Windows PowerShell 5.1 et un pilote graphique Vulkan à jour. Le Manager prépare les textures HD localement pour les deux éditions.

1. Téléchargez uniquement le **Manager** pour l’installation en ligne. Enregistrez-le dans un dossier accessible en écriture et lancez-le.
2. Cliquez sur **Importer** et choisissez le dossier qui contient `Levels`, `References`, `Musics`, `Voices` et `Bonus`. Utilisez **Modifier** pour choisir vos emplacements de stockage.
3. Pour Quest, activez le mode développeur, connectez le casque avec un câble USB de données et autorisez le débogage dans le casque. Le Manager peut installer les outils Android avec votre accord.
4. Cliquez sur **Installer** pour l’édition voulue. Le Manager récupère le paquet correspondant et vérifie son SHA-256. La première génération Anime ×4 peut prendre plusieurs minutes. Après une pause, cliquez de nouveau sur **Installer**.
5. Pour PCVR, démarrez votre runtime OpenXR puis cliquez sur **Jouer**. Pour Quest, lancez le jeu dans le casque depuis les **Sources inconnues**.

## Dans le jeu

Le générique et Jungle sont inclus. La campagne utilise la musique originale par défaut. Le choix de la bande-son remasterisée nécessite le pack facultatif complet. Les options permettent de choisir les textures originales ou HD et d’ajuster le confort VR et la télévision virtuelle.

## Mises à jour et sauvegardes

Le Manager recherche les versions stables au démarrage. Fermez le jeu, sauvegardez vos parties dans **Maintenance** puis choisissez **Mettre à jour** pour l’édition souhaitée. Fermez et rouvrez le Manager après sa propre mise à jour. Sur Quest, arrêtez l’installation en cas de signature incompatible. Une désinstallation peut effacer les parties.

Pour installer hors ligne, placez le ZIP PCVR ou l’APK Quest de la [même version](https://github.com/GuyVil1/SheepDogVR/releases/tag/manager-v1.1.1) à côté du Manager, sans le renommer ni extraire le ZIP. Pour Quest, prévoyez aussi ADB. Un jeu installé reste jouable hors ligne.

[Commandes](PCVR/docs/controls.fr.md) · [Compilation](docs/build.md) · [Licence](LICENSE) · [Mentions et crédits](NOTICE.md) · [Composants Anime](PCVR/tools/standalone/anime-notices/PROVENANCE.md)
