# SheepDogVR sur PC · SteamVR

[Accueil](../README.fr.md) · [English](README.md) · [Commandes](docs/controls.fr.md) · [Quest autonome](../Quest/README.fr.md)

Pour jouer en PCVR, le PC exécute le jeu. Il vous faut Windows 64 bits, un GPU compatible Direct3D 12 et Vulkan, les bibliothèques Visual C++ x64 et un casque relié au PC. Les essais ont été réalisés sur Quest 3S via Quest Link.

## Installer et lancer

Le [Manager 1.1.1](../Manager/README.fr.md) reste suspendu. Pour cette livraison privée, utilisez le lanceur indépendant de PCVR v1.2.0.

1. Connectez-vous à GitHub et récupérez `SheepDogVR-Windows-x64.zip` et `SHA256SUMS.txt` dans la [release Classic](https://github.com/GuyVil1/SheepDogVR/releases/tag/v1.2.0). Comparez le SHA-256, puis extrayez le ZIP complet dans un nouveau dossier accessible en écriture. Si Windows le bloque, arrêtez la procédure.
2. Ouvrez PowerShell dans ce dossier et lancez `.\Install-PCVR.ps1 -Launch`. Le script installe dans `%LOCALAPPDATA%\SheepDogVR\Classic` et affiche le chemin du lanceur `SheepDogVR.exe`. Pour choisir un autre emplacement, ajoutez `-Destination 'D:\Jeux VR'`.
3. Démarrez SteamVR et choisissez-le comme environnement OpenXR actif. Dans **Jouer → Choisir le dossier…**, sélectionnez le dossier PC PAL contenant Levels, References, Musics, Voices et Bonus. Conservez ce dossier.
4. Choisissez **Originales** pour jouer immédiatement ou **Anime ×4 → Préparer le pack…** puis **Upscalées**. Cliquez sur **Lancer en VR**. Rouvrez ensuite le lanceur installé pour jouer.

La génération HD utilise le GPU Vulkan du PC. Le kit inclut le générique et Jungle. Les packs personnels se placent dans **Packs locaux**. La sélection musicale en jeu demande le pack complet. Les parties du lanceur indépendant restent sous `%LOCALAPPDATA%\SheepDogVR\windows-test\save-data`. Conservez toute installation antérieure et son profil. Ne supposez pas une migration des sauvegardes d’un autre lanceur.

**Mises à jour** · Pour passer de RC9 à v1.2.0, installez le nouveau ZIP à côté de l’ancien comme indiqué ci-dessus. Gardez le même profil. Pour les prochaines versions publiques, ouvrez **Mises à jour → Vérifier les mises à jour**. [Vérifications et retour arrière](../docs/classic-updates.md).

Le tutoriel VR saute deux exercices de caméra puis vous amène au plateau. Dans les options, vous pouvez fixer la télévision dans l’espace ou lui faire suivre les mouvements de votre tête.

<details>
<summary>Exemple de vue PC avec le diagnostic SteamVR</summary>

![Vue du jeu et indicateurs SteamVR](../docs/images/screenshots/steamvr.jpg)

Le panneau de mesure appartient à SteamVR. Cette capture illustre une session de test sur une seule configuration.
</details>

## Crédits et droits

Merci aux auteurs et contributeurs de Rewooled. Ce projet communautaire est indépendant des ayants droit. Vous devez posséder les fichiers du jeu original. La distribution ne contient ni archives du jeu ni packs de textures dérivées. La licence MIT ne couvre pas le programme, les données ou les ressources du jeu original.

[Mentions](NOTICE.md) · [Licence](LICENSE) · [Crédits amont](res/credits.txt) · [Documentation technique](docs/technical.md)
