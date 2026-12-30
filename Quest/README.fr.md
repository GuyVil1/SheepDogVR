# SheepDogVR sur Meta Quest 3 / 3S

[Accueil](../README.fr.md) · [English](README.md) · [PCVR](../PCVR/README.fr.md)

L’APK contient le jeu VR et son assistant d’import. Le Quest fonctionne ensuite en autonomie avec les Touch Plus. Aucune installation PCVR n’est nécessaire.

## Première installation

1. Dans la [release 1.3.0](https://github.com/GuyVil1/SheepDogVR/releases/tag/v1.3.0), téléchargez `SheepDogVR-1.3.0-classic.10-code24-arm64.apk` et [vérifiez son SHA-256](../docs/classic-install.md). Pour ADB, activez le mode développeur, connectez le casque par USB et confirmez le débogage dans le casque. Dans le dossier du téléchargement, avec les outils Android dans le PATH, exécutez la commande ci-dessous.
2. Sur le stockage partagé du casque, créez `Download/SheepDogVR/` et placez-y **une seule ISO PC PAL Joliet**. Pour une copie extraite, placez les dossiers `Levels`, `References`, `Musics`, `Voices` et `Bonus` dans `Download/SheepDogVR/game/`. Conservez une seule source. Réservez 510 Mo libres en plus du jeu fourni et davantage pour les packs.
3. Dans **Sources inconnues**, ouvrez SheepDogVR. Sélectionnez **SheepDogVR** dans Download et confirmez **Utiliser ce dossier**. L’assistant vérifie et importe les fichiers. Laissez-le terminer.
4. Choisissez Classic ou **Enhanced expérimental · niveaux 1 et 2**. Le tutoriel garde le rendu Classic ou HD. Avec les [commandes modernes](../PCVR/docs/controls.fr.md), appuyez sur la poignée gauche pour comparer. Le générique et *Jungle* sont inclus.

~~~powershell
adb install -r ".\SheepDogVR-1.3.0-classic.10-code24-arm64.apk"
~~~

## Packs et mises à jour

La HD est facultative. [Préparez le pack sur PC](../docs/classic-quest.md#packs-communs) puis copiez le dossier complet de son identifiant dans `Download/SheepDogVR/packs/textures/`. Les packs audio vont dans `packs/audio/`. Relancez l’assistant pour l’import. Le casque ne génère pas les textures. Les musiques originales restent disponibles sans le pack remasterisé complet.

Pour une [mise à jour](../docs/classic-updates.md), conservez les données de l’application et installez sur place. Si Android refuse la signature ou la version, arrêtez. Ne désinstallez pas le jeu et n’effacez pas ses données.

`org.sheepdogvr.original` · `1.3.0-classic.10` · code 24 · ARM64 · certificat de débogage historique. Essai physique sur Quest 3S. Quest 3 et cadence stable de 72 Hz restent à vérifier.

[Licence](../LICENSE) · [Mentions](../NOTICE.md) · [Crédits](../PCVR/res/credits.txt)
