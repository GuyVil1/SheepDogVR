# Provenance de v0.3.3

Le paquet Windows de test a été construit dans le dépôt de développement depuis le commit `b5773c810fd13ad40a102fde6861198f38768276`. Cet identifiant est embarqué dans `SheepD3D.exe`. L’archive `SheepDogVR-Windows-x64.zip` a pour SHA-256 `1fd748740af5b01c2e93034e05b1dcfc55bf44528eaa122f7e98c9fdb3414937`.

Le dépôt public démarre sur une copie de cet état source avec un historique indépendant. Les journaux, les scripts de sessions locales, les anciennes archives, les réglages d’éditeur et les visuels facultatifs du lanceur sont exclus. Les chemins locaux sont retirés de la documentation et des paramètres par défaut du test VR. Le garde CMake sur les ressources visuelles n’a pas d’effet dans la configuration autonome déjà utilisée pour compiler le paquet. Les fichiers `src/`, la recette Anime, le lanceur et les scripts de création du ZIP sont repris à l’identique.

Le tag public désigne cette source assainie. Le ZIP joint conserve son empreinte et son identifiant de build d’origine. Une compilation de contrôle de la source publique porte l’identifiant du commit public.
