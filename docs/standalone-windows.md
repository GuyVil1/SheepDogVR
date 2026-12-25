# Jouer à SheepDogVR sous Windows

[Accueil](../README.fr.md) · [English](standalone-windows.en.md) · [Commandes](controls.fr.md)

## Installer et connecter le casque

1. Téléchargez le ZIP Windows de la [RC5](https://github.com/GuyVil1/SheepDogVR/releases/tag/v1.1.6-rc.5). Extrayez tout son contenu dans un nouveau dossier accessible en écriture. Gardez le lanceur et le dossier `runtime` ensemble.
2. Ouvrez **SheepDogVR.exe**. Dans **Jouer**, cliquez sur **Choisir le dossier…** et sélectionnez le dossier qui contient `Levels` dans votre installation PC complète, fichiers audio inclus. Pour un ISO PC monté, choisissez le lecteur si ce dossier apparaît à sa racine. Les images PS1 et les fichiers CUE ne sont pas pris en charge.
3. Connectez le Quest 3S avec Quest Link et démarrez SteamVR. Dans ses paramètres OpenXR, définissez SteamVR comme environnement actif.
4. Choisissez **Originales** pour le premier essai et cliquez sur **Lancer en VR**. Au titre, sélectionnez **Nouvelle partie** puis un emplacement vide. Vous commencez dans le hub avec le tutoriel marqué comme terminé et le niveau 1 accessible.

Réglez la langue dans **Options VR → Langues et audio**. Pour les sessions suivantes, **Selon les Options VR** reprend votre préférence de textures. Un choix explicite dans le lanceur prend la priorité au démarrage de la session.

## Textures HD facultatives

Prévoyez au moins 512 Mio libres. Dans **Jouer**, choisissez **Anime ×4** puis **Préparer le pack…**. Le lanceur génère les textures à partir de votre copie. Un pilote Vulkan est nécessaire. Les outils, Python et le modèle sont inclus. Attendez la fin, sélectionnez **Upscalées** et lancez la partie. Un changement de qualité en VR nécessite un redémarrage. Sauvegardez d’abord votre progression.

- **Aperçu CPU** utilise une interpolation sans Vulkan. **HD-v0.1** permet d’importer un pack compatible existant depuis le dossier contenant `retexture`.
- **Interrompre la génération** arrête le traitement en sécurité. Une nouvelle génération repart du début. Vous pouvez toujours jouer en **Originales**.

## Sauvegardes et préférences

Les trois emplacements sont indépendants. Confirmer un remplacement écrase la partie choisie. Dans le hub, utilisez la commande de sauvegarde lorsqu’elle est disponible. Pour reprendre, choisissez **Charger** au titre.

Dans **Installation et sauvegardes**, cliquez sur **Ouvrir le dossier**. Avant de changer de PC, fermez le jeu puis copiez le profil complet. Le dossier `save-data` contient les parties et les options VR, et `packs` les textures générées. **Importer un profil…** copie les parties et préférences depuis un dossier contenant `Progress.dat` vers un profil vierge uniquement. Cet onglet permet aussi de créer un raccourci dans le menu Démarrer.

## Mises à jour

La recherche facultative de l’onglet **Mises à jour** vise les versions stables. Aucun dépôt n’est préconfiguré. Pour l’activer, indiquez `GuyVil1/SheepDogVR`. **Téléchargez manuellement les Release Candidates** depuis les [versions publiées](https://github.com/GuyVil1/SheepDogVR/releases). Fermez le jeu, extrayez le ZIP dans un nouveau dossier et ouvrez le nouvel exécutable. Votre profil reste séparé de l’installation.

Pour les mises à jour installées par le lanceur, **Restaurer la version précédente** permet de revenir en arrière. Si nécessaire, maintenez **Maj** en ouvrant le lanceur de base.

## Dépannage

| Problème | À vérifier |
|---|---|
| Le lanceur ne s’ouvre pas | Extrayez à nouveau tout le ZIP et vérifiez .NET Framework 4.8. |
| Dossier du jeu refusé | Installez ou montez la copie PC et choisissez le dossier parent de `Levels`. |
| Écran noir dans le casque | Vérifiez Quest Link, SteamVR, l’environnement OpenXR actif et le pilote Direct3D 12. Si la détection échoue, choisissez le fichier `bin\win64\openxr_loader.dll` de SteamVR dans **Installation et sauvegardes → OpenXR**. |
| MSVCP140 ou VCRUNTIME140 manquant | Installez ou réparez le redistribuable Microsoft Visual C++ x64. |
| HD absente ou inchangée | Vérifiez le pack choisi et **Upscalées**, puis redémarrez. Mettez à jour le pilote Vulkan si Anime échoue. Le jeu reprend les textures originales pour les éléments absents ou incompatibles. |
