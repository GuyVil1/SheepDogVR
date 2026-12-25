# Compiler SheepDogVR

La compilation Windows x64 utilise CMake, MSVC 2022 et un interpréteur Python de développement. CMake récupère les révisions de SDL et de Dear ImGui déclarées dans `CMakeLists.txt`. Les données PC sont fournies au lancement. Les définitions nécessaires à la compilation figurent déjà dans l’arbre source.

Dans PowerShell depuis la racine du dépôt, avec CMake disponible sur le `PATH` :

```powershell
cmake -S . -B build-vr -A x64 '-DSDW_ENABLE_VR=ON' '-DSDW_STANDALONE_WINDOWS_PACKAGE=ON' '-DSDW_VERSION:STRING=v1.1.6-rc.5' '-DSDW_REPOSITORY:STRING='
cmake --build build-vr --config Release --target SheepD3D SheepLauncher
```

La variante classique utilise un dossier de compilation distinct et `-DSDW_ENABLE_VR=OFF`. Sous Windows, `SDW_STANDALONE_WINDOWS_PACKAGE=ON` intègre l’icône SheepDogVR et évite d’extraire des ressources du jeu si une copie est présente dans l’arborescence de développement. La génération du paquet intègre la jaquette au lanceur Windows.

## Paquet de test Windows

Le script historique `tools/standalone/package.ps1` accepte les numéros de version à trois composantes, par exemple `v0.3.5`. Pour l’utiliser, configurez le build VR Release avec cette même valeur dans `SDW_VERSION` et passez-la avec `-Version`. Le script utilise Roslyn `csc.exe`, un Python x64 de développement avec Pillow et les composants Anime décrits dans `tools/standalone/anime-notices/PROVENANCE.md`. Les trois entrées Anime sont les archives officielles Windows Real-ESRGAN ncnn Vulkan `v0.2.0` et Real-ESRGAN `v0.2.5.0` du 24 avril 2022, puis le `vcomp140.dll` x64 Release issu de la distribution Visual C++ documentée. Le script contrôle leurs empreintes et copie les composants nécessaires.

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/standalone/package.ps1 `
  -BuildDirectory './build-vr' -Version 'v0.3.5' -Python $python -Csc $csc `
  -AnimeWindowsArchive $ncnnWindowsZip -AnimeModelArchive $modelWindowsZip -OpenMpDll $openMpRedist
```

Les variables de l’exemple désignent des chemins locaux fournis par la personne qui prépare le paquet. Le joueur utilise le ZIP fourni. Les dépendances de génération sont embarquées et le système fournit le pilote Vulkan.

Pour la RC5, utilisez le ZIP de la Release. Il conserve le générateur local de RC4 et contient le lanceur autonome corrigé. Voir la [provenance](docs/release-provenance-v1.1.6-rc.5.md) et la [procédure de publication](docs/publication.md).

## Vérification hors casque

`tools/test_vr_options.ps1` prend le dossier contenant les deux exécutables, le dossier de la copie PC et celui d’un pack HD compatible. Le script utilise un profil et des journaux de test isolés dans `build-vr-tests`. Les tests hors casque complètent les essais physiques Quest 3S.
