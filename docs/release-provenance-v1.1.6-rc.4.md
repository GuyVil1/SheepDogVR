# Provenance de v1.1.6-rc.4

Le tag public `v1.1.6-rc.4` prolonge le [commit public v0.3.5](https://github.com/GuyVil1/SheepDogVR/commit/cc74297f658401b0c909e19a5df163f92f763ad6). Les sources moteur, lanceur, outils de compilation et composants de génération correspondent à la référence locale `c0cfd0115e1124fc41f969e7b5fced2b8fd82b23`, avec les adaptations de portabilité CMake et de test déjà utilisées sur le dépôt public. La validation physique a été consignée sur le `main` local à `c5cc4ffb721e3e1d1b04175b1b53fa60c8dd96e2`. Ce dernier commit modifie uniquement la documentation.

Le ZIP joint à la préversion est l’archive locale validée par le joueur sur Meta Quest 3S après extraction et lancement de `SheepDogVR.exe`. Le manifeste `package.json` et `release-reference.txt` indiquent la référence RC4 locale. Le SHA-256 est `1a31213fd294b409f54d8b6f8d2618ee1b76c38adc45b7aaf70414be65ba1c09`.

Le correctif RC4 porte sur la lecture de la version SemVer par le lanceur autonome `SheepDogVR.exe`. Les exécutables `runtime/SheepD3D.exe` et `runtime/SheepLauncher.exe` sont identiques à ceux de RC3. Le moteur conserve donc son identifiant `475d7b36c168` et l’étiquette embarquée `v1.1.6-rc.3`. Les sources du runtime sont identiques aux références RC3 et RC4. La compilation de contrôle de la source publique est indépendante de ce ZIP.

`SHA256SUMS.txt` contient l’empreinte du ZIP et des trois exécutables. `package.sha256`, livré dans le ZIP et joint séparément, couvre les fichiers du paquet à l’exception de lui-même. Les chemins de ce dernier sont relatifs au dossier contenant `SheepDogVR.exe`.

La copie PC du jeu et les atlas locaux restent à fournir par le joueur. De rares plantages ont été signalés. L’installation sur un second PC reste à vérifier.
