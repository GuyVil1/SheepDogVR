# Technical documentation · Documentation technique

[Current build scope / Périmètre des sources](../../docs/build.md) · Les références RC6 ci-dessous sont historiques.

[English overview](../README.md) · [Présentation en français](../README.fr.md)

## Developer index · Index développeur

- [Build instructions](https://github.com/GuyVil1/SheepDogVR/blob/v1.1.6-rc.6/BUILDING.md) · [Input system](input-system.md) · [Language packs](language-packs.md)
- [RC6 source and package provenance](https://github.com/GuyVil1/SheepDogVR/blob/v1.1.6-rc.6/docs/release-provenance-v1.1.6-rc.6.md) · [Previous release records](https://github.com/GuyVil1/SheepDogVR/tree/v1.1.6-rc.6/docs) · [Publication procedure](https://github.com/GuyVil1/SheepDogVR/blob/v1.1.6-rc.6/docs/publication.md)
- [License](../LICENSE) · [Notices](../NOTICE.md) · [Credits](../res/credits.txt) · [Anime ×4 dependencies](../tools/standalone/anime-notices/PROVENANCE.md)

The build and publication links above point to the public RC6 snapshot. The development repository keeps its own history, including `PROJECT.md`, `ROADMAP.md`, `CHANGELOG.md` and `docs/vr-pcvr-visual-polish.md`. These internal records are outside the public snapshot.

The development checkout previously displayed the upstream Rewooled README. To consult its original build notes, research history and acknowledgements, run `git show v1.1.6-rc.5:README.md` in the **development** repository. The public tag of the same name has a different README. Upstream acknowledgements include lu9, uhwot for the sdw_re_stuff format research, and the Sheep Raider Discord community.

## Notes de maintenance Windows

Ces notes conservent les procédures de vérification de l’ancien guide Windows. Les campagnes de test mentionnées ci-dessous concernent leurs versions respectives. Pour les résultats RC6, consulter le document de provenance.

### Lancement de diagnostic

Depuis le dossier extrait, cette commande lance directement le jeu avec le profil de test.

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\launch.ps1
```

Le script utilise les réglages VR validés du paquet et le profil persistant
habituel. Pour un diagnostic, `-DisableElasticBandFix`, `-DisableGadgetScale`,
`-DisableCarriedOpacity` et `-DisableLevelPause` désactivent indépendamment les
corrections concernées.

Pour comparer avec l’ancien parcours, fermez le jeu et remplacez `SDW_VR_TITLE_NEW_GAME_FIX=1` par `SDW_VR_TITLE_NEW_GAME_FIX=0` dans `runtime/vr-defaults.txt`, sur une copie de test du dossier extrait. Remettez `1` au prochain lancement pour rétablir la correction.

### Textures et journaux

- **HD-v0.1 validé · import local.** Choisissez votre pack existant, à la racine qui contient `retexture`. L’application vérifie l’édition du jeu et copie localement les 289 atlas après contrôle de leurs SHA-256.
- **Anime ×4 · recette HD-v0.1.** Cliquez sur **Préparer le pack…**. Le ZIP embarque l’exécutable Real-ESRGAN ncnn Vulkan, le runtime OpenMP et les deux poids du modèle. L’application vérifie le binaire, les poids et la signature de la source PC. Elle traite 1 792 rectangles avec Anime ×4, quatre au Lanczos et 1 046 au plus proche voisin. Elle restaure l’alpha historique et reprend l’assemblage et les bordures du pack de référence. Les ressources du pilote sont recalculées localement. Le pilote GPU Vulkan et son chargeur x64 restent requis. Si le module est incomplet ou Vulkan échoue, le lanceur explique l’erreur et permet de jouer en Originales. L’aperçu CPU reste un choix explicite. [Outil Real-ESRGAN ncnn Vulkan](https://github.com/xinntao/Real-ESRGAN-ncnn-vulkan)
- **Aperçu CPU · interpolation ×4.** Fonctionne sans Vulkan ni modèle. Les anciens packs CPU restent utilisables via ce choix. Le rendu est plus proche des textures originales. Ce mode est aussi disponible lorsque l’édition PC est incompatible avec la recette HD-v0.1.

Prévoyez au moins **512 Mio libres**. Le bouton **Interrompre la génération** arrête le travail à un point sûr et une nouvelle génération repart du début. La méthode de pack choisie est mémorisée séparément de la préférence Originales / Upscalées du jeu. Avant de lancer, vérifiez que **Upscalées** est sélectionné. Les journaux indiquent la méthode et le chemin transmis dans `texture-selection.log`, puis l’état `hdActive` et les pages chargées sous `texture override`. Si vous souhaitez recouvrer exactement les couleurs de la référence, utilisez l’import local.

### Profil et intégrité des mises à jour

Les sauvegardes et réglages persistants se trouvent dans `%LOCALAPPDATA%\SheepDogVR\windows-test\save-data`. Les packs sont sous `packs` et les journaux sous `logs` dans le même profil. **Importer un profil** copie les trois slots et leurs préférences à partir d’un dossier contenant `Progress.dat`. Fermez l’ancienne session avant de l’utiliser. L’import est réservé à un nouveau profil.

L’onglet **Mises à jour** est facultatif. Aucun dépôt SheepDogVR n’est préconfiguré. Pour activer la recherche, renseignez le dépôt public du projet sous la forme `propriétaire/dépôt`. Le module cherche la dernière Release stable `vX.Y.Z` et son asset `SheepDogVR-Windows-x64.zip`. Cet asset doit avoir un digest SHA-256 dans les métadonnées GitHub et contenir le manifeste et les empreintes des fichiers du paquet. [API des assets GitHub Releases](https://docs.github.com/en/rest/releases/assets)

### Recette historique du paquet Windows

- **PC développeur.** Ouvrir le lanceur depuis le dossier extrait, sélectionner la source, jouer en Originales, fermer et relancer. Générer les textures, sélectionner Upscalées, vérifier le titre, le hub et deux retours de cinématique. Refaire le test avec une source ou un pack différent. Vérifier le chargement d’un slot et le choix de niveau. Tester l’absence d’un seul atlas sur une copie jetable du pack.
- **Second PC.** Préparer le pilote Vulkan, SteamVR/OpenXR et sa propre copie PC. Extraire uniquement le ZIP, ouvrir SheepDogVR par double-clic, vérifier la mémorisation des chemins, jouer en Originales puis générer le pack Anime. Python, Real-ESRGAN et les poids sont déjà inclus. Tester une sauvegarde et sa présence après fermeture complète. Le paquet de test n’est pas signé.

La v0.3.0 a servi de base. La campagne principale a été terminée sur Quest 3S. Les bonus et quelques défauts graphiques restaient à vérifier. Les vérifications hors casque du paquet Windows ne remplacent pas ces deux essais.

### Composants et licences

- Le projet, SDL3, Dear ImGui, HIDAPI et IJG sont accompagnés de leurs notices dans `licenses`. La jaquette et l’icône fournies pour SheepDogVR sont intégrées au lanceur Windows. Le moteur et le superviseur du paquet utilisent l’icône SheepDogVR.
- Un extrait du runtime CPython avec sa bibliothèque standard et les modules PNG de Pillow sont inclus sous `runtime/python`. Les notices PSF et Pillow, dont les dépendances natives de Pillow, se trouvent au même endroit. [Licence de Python](https://docs.python.org/3/license.html)
- Les DLL Release `vcruntime140.dll` et `vcruntime140_1.dll` sont conservées à côté du Python embarqué. Leur redistribution relève des conditions Microsoft applicables aux composants Visual C++ redistribuables. [Conditions de redistribution des fichiers Visual C++](https://learn.microsoft.com/en-us/cpp/windows/redistributing-visual-cpp-files) · [Liste REDIST Visual Studio](https://learn.microsoft.com/en-us/visualstudio/releases/2026/redistribution)
- Le dossier `licenses/anime` décrit la provenance et les licences du binaire Anime, des poids et des bibliothèques liées. SteamVR, son chargeur OpenXR, Quest Link et le pilote de la carte graphique restent des prérequis système. Aucune licence n’est accordée sur les ressources du jeu ou les textures générées à partir de celles-ci.
