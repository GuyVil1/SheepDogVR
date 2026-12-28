# SheepDogVR sur Meta Quest 3 / 3S

[Accueil](../README.fr.md) · [English](README.md) · [PCVR](../PCVR/README.fr.md)

Jouez avec les Touch Plus, sans SteamVR. Le jeu et l’assistant tiennent dans un seul APK ARM64. Le mode développeur et l’autorisation de débogage USB sont nécessaires si vous installez par ADB.

## Première installation

1. Depuis la [release privée](https://github.com/GuyVil1/SheepDogVR/releases/tag/v1.2.0), téléchargez `SheepDogVR-1.2.0-classic.9-code23-arm64.apk` et comparez son SHA-256 à `SHA256SUMS.txt`. Installez l’APK avec votre outil de chargement habituel. Avec ADB, utilisez `adb install -r SheepDogVR-1.2.0-classic.9-code23-arm64.apk`.
2. Dans le stockage partagé du casque, créez `Download/SheepDogVR/game/`. Placez-y votre ISO PC PAL compatible **ou** le dossier extrait contenant Levels, References, Musics, Voices et Bonus. Conservez une seule source. Prévoyez au moins 510 Mo libres en plus de la source, davantage pour les packs.
3. Dans **Sources inconnues**, ouvrez SheepDogVR. Sélectionnez **Download → SheepDogVR** et confirmez **Utiliser ce dossier**. L’assistant lit les données, vérifie les fichiers, les importe dans le stockage privé et lance la VR.
4. Aux lancements suivants, l’assistant vérifie l’installation et détecte les changements de packs. Le générique et **Jungle** sont intégrés à l’APK. Les niveaux utilisent les musiques originales par défaut. Le pack audio complet reste facultatif.

## Packs et mises à jour

Copiez les packs décompressés sous `Download/SheepDogVR/packs/audio/` ou `packs/textures/`, avec leur identifiant, leur version et leur manifeste. Relancez le jeu. [Préparer la HD sur PC et choisir les packs](../docs/classic-quest.md#packs-communs). Le casque n’effectue aucune génération HD. Aucun installateur Windows Quest n’est requis.

Dès classic.7, touchez **Mises à jour** dans l’assistant avant le départ automatique en VR. La recherche nécessite un accès public. Pour cette livraison privée, utilisez l’APK téléchargé avec votre compte autorisé et la commande de l’étape 1. [Autorisations et confirmation Android](../docs/classic-updates.md).

Installez les mises à jour par-dessus la version existante. En cas de conflit de signature, arrêtez la procédure. Désinstaller ou effacer les données peut supprimer la progression.

## État des essais

Le joueur a confirmé une installation vierge sur Quest 3S avec classic.5 et l’ISO seule. Les [essais techniques classic.6](../docs/classic-tests.md) couvrent le chargement des deux WAV embarqués, le fondu et le retour à l’original. L’écoute dans le casque et la synchronisation visuelle restent à confirmer. Quest 3 reste à tester.

<details>
<summary>Repères techniques</summary>

`org.sheepdogvr.original`, version 1.2.0-classic.9, code 23, certificat de débogage historique, Vulkan et OpenXR. Sur Quest 3S, 100 % correspond à 1680 × 1760 par œil, MSAA 4× et cible de 72 Hz. [Compilation](../docs/build.md).

</details>

[Licence](../LICENSE) · [Mentions](../NOTICE.md) · [Crédits](../PCVR/res/credits.txt)
