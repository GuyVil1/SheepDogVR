# SheepDogVR Manager 1.0.0

[Français](../README.fr.md) · [English](../README.md) · [Essai utilisateur](../docs/manager-test.md)

Windows x64, .NET Framework 4.8, Windows PowerShell 5.1 et pilote Vulkan récent. PCVR utilise également D3D12 et un runtime OpenXR. Quest requiert un câble USB de données pour l’installation. Le jeu autonome se lance ensuite sans ordinateur.

## Fonctionnement

- Le Manager vérifie les versions GitHub au démarrage. Il recherche les releases publiques manager-vX.Y.Z, contrôle le SHA-256 du catalogue et les empreintes des trois fichiers déclarées par GitHub. Le bouton de mise à jour du Manager conserve l’ancien exécutable avec un suffixe .bak. Fermer puis relancer après remplacement.
- Les paquets locaux et le cache vérifiés sont prioritaires. Le catalogue de base est intégré au Manager. Les mises à jour des éditions se font séparément. Le lancement d’un jeu installé ne dépend pas du réseau.
- Importer un dossier extrait du jeu PAL complet. Aucune lecture ISO. Seuls les formats autorisés des dossiers Levels, References, Musics, Voices et Bonus sont importés. Les anciennes copies restent privées. Réimporter la source si sa copie locale est abîmée.
- La première installation crée le pack Anime ×4 obligatoire. Les lots GPU complets sont vérifiés avant réutilisation. L’export et l’assemblage peuvent recommencer. Un ancien pack RC6 est réencodé localement si nécessaire. Les 289 empreintes de la recette HD-v0.1 doivent correspondre avant installation. Un GPU donnant un résultat différent peut bloquer cette étape.
- Le Manager détecte son installation PCVR, le raccourci RC6 du menu Démarrer ou un paquet situé à côté de lui. Utiliser **Repérer un PCVR** pour une autre installation. **Réparer** extrait un nouveau dossier, vérifie les fichiers et change le dossier actif. L’ancienne installation reste en place.
- **Détecter en USB** vérifie modèle, état ADB et version. Laisser un seul casque branché. Accepter le débogage dans le casque. Le Manager recherche ADB dans le SDK local ou télécharge, avec votre accord, [Platform Tools](https://developer.android.com/tools/releases/platform-tools) de Google. L’archive doit correspondre à la version vérifiée 37.0.3. Si Google la remplace, installer le SDK officiel manuellement ou mettre à jour le Manager.
- **Réparer** sur Quest utilise adb install -r, vérifie les données et conserve les anciens dossiers remplacés dans le stockage privé. Les profils et sauvegardes restent en place. Fermer le jeu avant intervention. Le transfert s’appuie sur run-as et nécessite l’APK de développement. Une signature différente bloque la mise à jour.
- Le Manager conserve les fichiers sous %LOCALAPPDATA%\SheepDogVR\Manager. Les sauvegardes, packs, préférences et journaux RC6 restent dans %LOCALAPPDATA%\SheepDogVR\windows-test. Les anciennes copies, lots, APK et sauvegardes de réparation occupent de l’espace. Ne pas effacer ces dossiers pour dépanner.

## Compilation et vérification

Depuis la racine, générer les [deux livraisons](../docs/build.md), puis lancer dans Windows PowerShell les commandes suivantes. Le nécessaire HD est extrait du paquet Windows à la compilation du Manager. Le joueur Quest ne télécharge aucun moteur PCVR.

~~~powershell
.\Manager\Build.ps1
.\Manager\Audit.ps1
.\Manager\Test.ps1 -GameDirectory $game
.\Manager\Test-Quest.ps1 -Fixture $fixture
~~~

Le dernier test utilise le dossier temporaire indiqué par Test.ps1 et un transport ADB simulé. Le paramètre facultatif -ResumeFolder permet de tester la reprise de lots précédemment calculés. Le paramètre -Pack accepte un ancien pack Anime. La sortie de livraison se trouve dans out/Manager/1.0.0. Aucun fichier du jeu, pack HD, journal de test ou outil ADB dans la livraison.

Le script Publish.ps1 nécessite GitHub CLI connecté, une branche propre et un commit déjà publié sur main. Il crée une release séparée sans modifier la release Windows par défaut. La vérification finale compare les cinq fichiers aux empreintes GitHub. Conserver la clé Android hors Git et incrémenter versionCode à la prochaine version Quest. Les contrôles SHA-256 ne remplacent pas une signature Authenticode.
