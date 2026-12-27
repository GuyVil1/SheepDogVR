# SheepDogVR Manager 1.1.1

[Français](../README.fr.md) · [English](../README.md) · [Télécharger · Download](https://github.com/GuyVil1/SheepDogVR/releases/download/manager-v1.1.1/SheepDogVR-Manager.exe)

Windows x64, .NET Framework 4.8, Windows PowerShell 5.1 et pilote Vulkan récent. PCVR utilise également D3D12 et un runtime OpenXR. Quest requiert un câble USB de données pour l’installation. Le jeu autonome se lance ensuite sans ordinateur.

## Installation

Ouvrez **SheepDogVR-Manager.exe** dans un dossier accessible en écriture. Cliquez sur **Importer**, indiquez votre dossier PC PAL extrait puis choisissez **Installer** pour PCVR ou Quest. En ligne, le Manager récupère automatiquement le paquet de cette édition. Hors ligne, placez le ZIP ou l’APK de la même version à côté du Manager. Gardez son nom et laissez le ZIP compressé. Utilisez **Maintenance** pour sauvegarder vos parties avant une mise à jour.

Select **English**, import the extracted game folder and choose **Install** under PCVR or Quest. The Manager retrieves the matching package when online. For offline installation, put the original ZIP or APK from the same release beside the Manager. Leave the ZIP compressed. Back up your saves under **Maintenance** before updating.

## Stockage et maintenance

Dans **Fichiers et stockage**, les trois boutons **Modifier** choisissent indépendamment le dossier parent de Windows, la copie privée des originaux et le cache Anime. Sélectionnez un dossier accessible en écriture. Les sous-dossiers de version sont créés par le Manager. L’espace libre est contrôlé. Les chemins avec espaces et accents sont pris en charge. **Ouvrir le dossier du jeu** ouvre la version active.

Pour déplacer une installation, fermez le jeu, sélectionnez la destination et confirmez. La copie est vérifiée avant activation. Les fichiers d’une installation externe repérée manuellement restent à leur emplacement initial. Les anciens dossiers de réparation peuvent également subsister. Les préférences, sauvegardes, utilitaires et téléchargements du Manager restent dans le profil Windows.

Dans **Maintenance**, créez une copie de la progression des trois parties avant de restaurer un autre fichier. Conservez le .dat et son fichier .sha256 ensemble. Utilisez une copie de la même édition. Le Manager stocke les copies dans %LOCALAPPDATA%\SheepDogVR\Manager\Backups. La restauration garde une copie de la progression remplacée si elle existe. Sur Quest cette copie de secours reste dans le dossier privé de l’application.

La désinstallation demande deux confirmations. Sur PC, les données partagées, les préférences et les sauvegardes exportées restent disponibles. Le choix de suppression retire la progression active après sauvegarde. Sur Quest, la conservation demande à Android de garder les données de l’application. La suppression complète peut effacer les parties et les ressources privées. Ne jamais utiliser cette fonction pour résoudre un conflit de signature.

Le bouton **Exporter le diagnostic** produit un résumé sans les journaux bruts, les chemins locaux ou le numéro de série du casque. Le raccourci Bureau du menu PCVR utilise le Manager pour suivre le dossier actif.

## Fonctionnement

- Le Manager vérifie les versions GitHub au démarrage. Il recherche les releases publiques manager-vX.Y.Z, contrôle le SHA-256 du catalogue et les empreintes des trois fichiers déclarées par GitHub. Le bouton de mise à jour du Manager conserve l’ancien exécutable avec un suffixe .bak. Fermer puis relancer après remplacement.
- Les paquets locaux et le cache vérifiés sont prioritaires. Le catalogue de base est intégré au Manager. Les mises à jour des éditions se font séparément. Le lancement d’un jeu installé ne dépend pas du réseau.
- Importer un dossier extrait du jeu PAL complet. Aucune lecture ISO. Seuls les formats autorisés des dossiers Levels, References, Musics, Voices et Bonus sont importés. Les anciennes copies restent privées. Réimporter la source si sa copie locale est abîmée.
- La première installation crée le pack Anime ×4 obligatoire. Les lots GPU complets sont vérifiés avant réutilisation. L’export et l’assemblage peuvent recommencer. Un ancien pack RC6 est réencodé localement si nécessaire. Les 289 empreintes de la recette HD-v0.1 doivent correspondre avant installation. Un GPU donnant un résultat différent peut bloquer cette étape.
- Le Manager détecte son installation PCVR, le raccourci RC6 du menu Démarrer ou un paquet situé à côté de lui. Utiliser **Repérer un PCVR** pour une autre installation. **Réparer** extrait un nouveau dossier, vérifie les fichiers et change le dossier actif. L’ancienne installation reste en place.
- **Détecter en USB** vérifie modèle, état ADB et version. Laisser un seul casque branché. Accepter le débogage dans le casque. Le Manager recherche ADB dans le SDK local ou télécharge, avec votre accord, [Platform Tools](https://developer.android.com/tools/releases/platform-tools) de Google. L’archive doit correspondre à la version vérifiée 37.0.3. Si Google la remplace, installer le SDK officiel manuellement ou mettre à jour le Manager.
- **Réparer** sur Quest utilise adb install -r, vérifie les données et conserve les anciens dossiers remplacés dans le stockage privé. Les profils et sauvegardes restent en place. Fermer le jeu avant intervention. Le transfert s’appuie sur run-as et nécessite l’APK de développement. Une signature différente bloque la mise à jour.
- Le Manager conserve les fichiers sous %LOCALAPPDATA%\SheepDogVR\Manager. Les sauvegardes, préférences et journaux RC6 restent dans %LOCALAPPDATA%\SheepDogVR\windows-test. Les anciennes copies, lots, APK et sauvegardes de réparation occupent de l’espace. Ne pas effacer ces dossiers pour dépanner.

## Compilation et vérification

Depuis la racine, générer les [deux livraisons](../docs/build.md), puis lancer dans Windows PowerShell les commandes suivantes. Le nécessaire HD est extrait du paquet Windows à la compilation du Manager. Le joueur Quest ne télécharge aucun moteur PCVR.

~~~powershell
.\Manager\Build.ps1
.\Manager\Audit.ps1
.\Manager\Test.ps1 -GameDirectory $game
.\Manager\Test-Quest.ps1 -Fixture $fixture
~~~

Test-Catalog.ps1 vérifie le catalogue public dans un processus .NET autonome. Test-Drive.ps1 -Fixture $fixture utilise un lecteur logique temporaire. Test-Upgrade.ps1 utilise deux exécutables réels, les versions 1.1.0 et 1.1.1. Une fois le dépôt accessible sans authentification, utiliser Test-Catalog.ps1 -Download pour télécharger et vérifier les deux paquets dans un profil vierge, puis Test-Upgrade.ps1 -Online pour contrôler la mise à jour du Manager.

Le dernier test de la liste utilise le dossier temporaire indiqué par Test.ps1 et un transport ADB simulé. Le paramètre facultatif -ResumeFolder permet de tester la reprise de lots précédemment calculés. Le paramètre -Pack accepte un ancien pack Anime. La sortie de livraison se trouve dans out/Manager/1.1.1. Aucun fichier du jeu, pack HD, journal de test ou outil ADB dans la livraison.

Le script Publish.ps1 nécessite GitHub CLI connecté, un dépôt privé propre et un tag annoté correspondant au commit de main. Il publie une nouvelle release Manager sans retirer les précédentes. La vérification finale compare les cinq fichiers aux empreintes GitHub. Conserver la clé Android hors Git et incrémenter versionCode à la prochaine version Quest. Les contrôles SHA-256 ne remplacent pas une signature Authenticode.
