# SheepDogVR sur PC · SteamVR

[Accueil](../README.fr.md) · [English](README.md) · [Commandes](docs/controls.fr.md) · [Quest autonome](../Quest/README.fr.md)

Windows x64, .NET Framework 4.8, redistribuable Visual C++ x64 et GPU Direct3D 12 sont nécessaires. La génération HD utilise aussi Vulkan. Le lanceur PCVR est indépendant du Manager suspendu.

## Installer et jouer

1. Dans la [release 1.3.0](https://github.com/GuyVil1/SheepDogVR/releases/tag/v1.3.0), téléchargez `SheepDogVR-Windows-x64.zip` et [SHA256SUMS.txt](https://github.com/GuyVil1/SheepDogVR/releases/download/v1.3.0/SHA256SUMS.txt). [Contrôlez le ZIP](../docs/classic-install.md) avant extraction. Si Windows le bloque, arrêtez et gardez la protection active.
2. Extrayez **tout** le ZIP dans un nouveau dossier accessible en écriture. Gardez `runtime` à côté de `SheepDogVR.exe`. Ouvrez cet exécutable.
3. Dans **Jouer**, choisissez **ISO…** pour une image PC PAL Joliet ou **Dossier…** pour le jeu extrait. Le lanceur vérifie et copie 563 fichiers dans `UserData`. Choisissez **Originales** pour jouer immédiatement.
4. Connectez le casque au PC et démarrez SteamVR. Définissez SteamVR comme environnement OpenXR actif. Cochez **Enhanced** pour essayer le tutoriel et les niveaux 1 et 2 avec les retouches disponibles. Cliquez sur **Lancer en VR**.

## Sauvegardes et révision du 30 décembre

Le numéro 1.3.0 n’a pas changé. Pour remplacer un ancien téléchargement, conservez l’ancienne installation et sauvegardez `UserData`. Extrayez le nouveau ZIP séparément. Avant de créer une partie, choisissez **Installation et sauvegardes → Importer un profil…** et sélectionnez le profil précédent. Vérifiez vos parties avant de supprimer quoi que ce soit. [Mises à jour et restauration](../docs/classic-updates.md).

## Textures et commandes

Pour la HD, choisissez **Anime ×4 → Préparer le pack…** ou importez une HD-v0.1 compatible, puis sélectionnez **Upscalées**. Consultez `packs.md` dans le ZIP pour exporter les textures sur Quest. Le générique et *Jungle* sont inclus.

En commandes modernes, la gâchette droite permet de courir, la gauche ouvre la roue des gadgets et la poignée droite active la marche furtive. Une pression sur la poignée gauche compare les rendus. **Commandes historiques** rétablit la course à la poignée gauche et désactive la bascule.

[Dépannage](docs/standalone-windows.md) · [Avis de sécurité](../docs/security-002.md)

<details>
<summary>Exemple de vue PC avec le diagnostic SteamVR</summary>

![Vue du jeu et indicateurs SteamVR](../docs/images/screenshots/steamvr.jpg)

Le panneau de mesure appartient à SteamVR. Cette capture illustre une session de test sur une seule configuration.
</details>

## Crédits et droits

Merci aux auteurs et contributeurs de Rewooled. Ce projet communautaire est indépendant des ayants droit. Vous devez posséder les fichiers du jeu original. La distribution ne contient ni archives du jeu ni packs de textures dérivées. La licence MIT ne couvre pas le programme, les données ou les ressources du jeu original.

[Mentions](NOTICE.md) · [Licence](LICENSE) · [Crédits amont](res/credits.txt) · [Documentation technique](docs/technical.md)
