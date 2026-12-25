# SheepDogVR pour Windows · Paquet de test

## Installer et lancer

1. Extrayez **tout** le ZIP dans un dossier utilisateur accessible en écriture. Double-cliquez sur **SheepDogVR.exe**. L’onglet **Installation et sauvegardes** permet d’ajouter un raccourci au menu Démarrer.
2. Choisissez la racine d’une copie **PC** qui contient `Levels`. Pour une image ISO PC, montez-la dans l’Explorateur et choisissez la lettre du lecteur si `Levels` y est visible. Sinon, installez ou extrayez votre copie avec son outil d’origine. Ce lanceur ne lit pas le fichier ISO directement et ne prend pas en charge les images PS1/CUE. Il vérifie la présence des DAV/WAR du titre, du hub, de la campagne et des scènes de fin, ainsi que l’en-tête PC VDX7 des DAV. Les archives audio et autres données restent à fournir avec votre copie complète.
3. Configurez Quest Link, démarrez SteamVR et définissez-le comme runtime OpenXR actif. Au besoin, choisissez le `openxr_loader.dll` **x64** de SteamVR dans les réglages. Windows x64, .NET Framework 4.8, un GPU et un pilote D3D12 compatibles sont requis. Le chargeur SteamVR utilise aussi le redistribuable Microsoft Visual C++ x64 du système.
4. Sélectionnez **Originales** et cliquez sur **Lancer en VR**. Si vous laissez **Selon les Options VR**, le jeu utilise votre préférence enregistrée. Un choix explicite dans le lanceur s’applique au premier démarrage de la session. Une relance contrôlée conserve les changements faits ensuite dans le jeu.

Les chemins se modifient dans le lanceur. La copie du jeu et les packs de textures n’accompagnent pas le ZIP. Les entrées, la configuration et les sauvegardes du projet restent locales.

Sur un profil vierge, choisissez **Nouvelle partie**, puis un des trois emplacements vides. La nouvelle partie démarre dans le hub avec le tutoriel terminé. La porte du niveau 1 est disponible immédiatement. Si le slot est occupé, le titre demande confirmation avant de remplacer sa progression.

Pour comparer avec l’ancien parcours, fermez le jeu et remplacez `SDW_VR_TITLE_NEW_GAME_FIX=1` par `SDW_VR_TITLE_NEW_GAME_FIX=0` dans `runtime/vr-defaults.txt`, sur une copie de test du dossier extrait. Remettez `1` au prochain lancement pour rétablir la correction.

## Préparer le pack Upscalé sur le PC du joueur

Dans **Jouer**, choisissez le **Pack utilisé en mode Upscalées** puis **Préparer le pack…**. Le ZIP embarque l’interpréteur Python et les modules PNG nécessaires. Les atlas sont enregistrés sous `packs` dans le profil et accessibles avec **Packs locaux**. Le moteur conserve son repli par atlas vers les textures originales.

- **HD-v0.1 validé · import local.** Choisissez votre pack existant, à la racine qui contient `retexture`. L’application vérifie l’édition du jeu et copie localement les 289 atlas après contrôle de leurs SHA-256.
- **Anime ×4 · recette HD-v0.1.** Cliquez sur **Préparer le pack…**. Le ZIP embarque l’exécutable Real-ESRGAN ncnn Vulkan, le runtime OpenMP et les deux poids du modèle. L’application vérifie le binaire, les poids et la signature de la source PC. Elle traite 1 792 rectangles avec Anime ×4, quatre au Lanczos et 1 046 au plus proche voisin. Elle restaure l’alpha historique et reprend l’assemblage et les bordures du pack de référence. Les ressources du pilote sont recalculées localement. Le pilote GPU Vulkan et son chargeur x64 restent requis. Si le module est incomplet ou Vulkan échoue, le lanceur explique l’erreur et permet de jouer en Originales. L’aperçu CPU reste un choix explicite. [Outil Real-ESRGAN ncnn Vulkan](https://github.com/xinntao/Real-ESRGAN-ncnn-vulkan)
- **Aperçu CPU · interpolation ×4.** Fonctionne sans Vulkan ni modèle. Les anciens packs CPU restent utilisables via ce choix. Le rendu est plus proche des textures originales. Ce mode est aussi disponible lorsque l’édition PC est incompatible avec la recette HD-v0.1.

Prévoyez au moins **512 Mio libres**. Le bouton **Interrompre la génération** arrête le travail à un point sûr et une nouvelle génération repart du début. La méthode de pack choisie est mémorisée séparément de la préférence Originales / Upscalées du jeu. Avant de lancer, vérifiez que **Upscalées** est sélectionné. Les journaux indiquent la méthode et le chemin transmis dans `texture-selection.log`, puis l’état `hdActive` et les pages chargées sous `texture override`. Si vous souhaitez recouvrer exactement les couleurs de la référence, utilisez l’import local.

## Progression et mises à jour

Les sauvegardes et réglages persistants se trouvent dans `%LOCALAPPDATA%\SheepDogVR\windows-test\save-data`. Les packs sont sous `packs` et les journaux sous `logs` dans le même profil. **Importer un profil** copie les trois slots et leurs préférences à partir d’un dossier contenant `Progress.dat`. Fermez l’ancienne session avant de l’utiliser. L’import est réservé à un nouveau profil.

L’onglet **Mises à jour** est facultatif. Aucun dépôt SheepDogVR n’est préconfiguré. Pour activer la recherche, renseignez le dépôt public du projet sous la forme `propriétaire/dépôt`. Le module cherche la dernière Release stable `vX.Y.Z` et son asset `SheepDogVR-Windows-x64.zip`. Cet asset doit avoir un digest SHA-256 dans les métadonnées GitHub et contenir le manifeste et les empreintes des fichiers du paquet. [API des assets GitHub Releases](https://docs.github.com/en/rest/releases/assets)

Après votre accord, le téléchargement et la vérification préparent la nouvelle version à côté de l’ancienne, jeu fermé. Au démarrage suivant, le raccourci ouvre la version sélectionnée. **Restaurer la version précédente** rétablit l’application précédente. Si une nouvelle version ne s’ouvre plus, maintenez **Maj** en ouvrant l’exécutable du dossier d’installation pour accéder au lanceur de base et rétablir l’ancienne version. Les profils et packs sont hors du dossier d’installation. Une mise à jour ne régénère aucun pack. Si le format change, vous pourrez générer un nouveau pack ou jouer en Originales.

## Essais à effectuer

- **PC développeur.** Ouvrir le lanceur depuis le dossier extrait, sélectionner la source, jouer en Originales, fermer et relancer. Générer les textures, sélectionner Upscalées, vérifier le titre, le hub et deux retours de cinématique. Refaire le test avec une source ou un pack différent. Vérifier le chargement d’un slot et le choix de niveau. Tester l’absence d’un seul atlas sur une copie jetable du pack.
- **Second PC.** Préparer le pilote Vulkan, SteamVR/OpenXR et sa propre copie PC. Extraire uniquement le ZIP, ouvrir SheepDogVR par double-clic, vérifier la mémorisation des chemins, jouer en Originales puis générer le pack Anime. Python, Real-ESRGAN et les poids sont déjà inclus. Tester une sauvegarde et sa présence après fermeture complète. Le paquet de test n’est pas signé.

La v0.3.0 a servi de base. La campagne principale a été terminée sur Quest 3S. Les bonus et quelques défauts graphiques restaient à vérifier. Les vérifications hors casque du paquet Windows ne remplacent pas ces deux essais.

## Composants et licences

- Le projet, SDL3, Dear ImGui, HIDAPI et IJG sont accompagnés de leurs notices dans `licenses`. La jaquette et l’icône fournies pour SheepDogVR sont intégrées au lanceur Windows. Le moteur et le superviseur du paquet utilisent l’icône SheepDogVR.
- Un extrait du runtime CPython avec sa bibliothèque standard et les modules PNG de Pillow sont inclus sous `runtime/python`. Les notices PSF et Pillow, dont les dépendances natives de Pillow, se trouvent au même endroit. [Licence de Python](https://docs.python.org/3/license.html)
- Les DLL Release `vcruntime140.dll` et `vcruntime140_1.dll` sont conservées à côté du Python embarqué. Leur redistribution relève des conditions Microsoft applicables aux composants Visual C++ redistribuables. [Conditions de redistribution des fichiers Visual C++](https://learn.microsoft.com/en-us/cpp/windows/redistributing-visual-cpp-files) · [Liste REDIST Visual Studio](https://learn.microsoft.com/en-us/visualstudio/releases/2026/redistribution)
- Le dossier `licenses/anime` décrit la provenance et les licences du binaire Anime, des poids et des bibliothèques liées. SteamVR, son chargeur OpenXR, Quest Link et le pilote de la carte graphique restent des prérequis système. Aucune licence n’est accordée sur les ressources du jeu ou les textures générées à partir de celles-ci.
