# Classic · Mises à jour / Updates

[PCVR FR](../PCVR/README.fr.md) · [Quest FR](../Quest/README.fr.md) · [PCVR EN](../PCVR/README.md) · [Quest EN](../Quest/README.md)

## Pendant la phase privée

Téléchargez la [release v1.2.0](https://github.com/GuyVil1/SheepDogVR/releases/tag/v1.2.0) depuis votre compte GitHub autorisé. Comparez le SHA-256 du fichier à `SHA256SUMS.txt` avec `Get-FileHash -Algorithm SHA256`. Installez le kit Windows dans un dossier distinct ou l’APK signé sur place. Conservez votre ancien dossier, vos sauvegardes et les sources des packs. Aucun jeton dans le jeu. Une erreur 404 peut simplement indiquer un dépôt privé. La connexion du navigateur ne se transmet pas au jeu.

## Depuis chaque édition quand les téléchargements seront publics

- **PCVR** · Fermez le jeu. Dans SheepDogVR.exe, ouvrez **Mises à jour → Vérifier les mises à jour**. Comparez les versions, acceptez le téléchargement, puis fermez et rouvrez le lanceur. Il prépare un dossier de version distinct et bascule le fichier active.json après vérification. Pour revenir en arrière après une mise à jour intégrée, utilisez **Restaurer la version précédente** et relancez. Maintenez Maj au démarrage du lanceur de base pour le rouvrir directement si nécessaire. Les jeux, profils et packs sont hors des dossiers de version.
- **Quest** · Au démarrage, touchez **Mises à jour** avant le départ en VR (5 secondes une fois prêt). Comparez les versions et choisissez **Télécharger**. Autorisez cette source dans les paramètres si Android le demande et si elle est bien identifiée. Revenez dans l’assistant et confirmez la mise à jour dans la fenêtre Android. Conservez au moins deux fois la taille de l’APK plus 96 Mio libres. Si le casque ne propose pas cette autorisation, utilisez la méthode manuelle du guide Quest. Aucune installation silencieuse. En cas de conflit de certificat, arrêtez. Ne désinstallez jamais le jeu.
- **Interruption** · La recherche est facultative. Vous pouvez jouer hors ligne. Après un échec réseau, un refus ou un manque d’espace, corrigez la cause et relancez la demande. Le téléchargement repart du début. Si un contrôle d’intégrité échoue à nouveau, conservez la version installée et signalez le problème.

## English

While private, use an authorized GitHub account to download the release, check the file against SHA256SUMS.txt and follow the edition guide. Install Windows side by side or update Android in place. The apps have no credentials and may see a 404.

Once downloads are public, close the PC game, open **Mises à jour → Vérifier les mises à jour**, compare versions, approve and reopen the launcher. **Restaurer la version précédente** switches back after an in-app update. Hold Shift when starting the base launcher for recovery.

On Quest, tap **Updates** before VR starts (five seconds once ready). Compare versions, choose **Download**, allow the identified source if prompted, return to setup and confirm in Android. Keep twice the APK size plus 96 MiB free. If the OS does not offer this permission, use the manual Quest guide. Stop on signer mismatch. Never uninstall. After failure or cancellation, play offline or retry from the beginning.

## Catalogue et confiance / Trust

The apps query the first 30 [GitHub releases](https://api.github.com/repos/GuyVil1/SheepDogVR/releases?per_page=30) over HTTPS. They select stable v1.x.y tags only, using the highest Windows version for SheepDogVR-Windows-x64.zip and the highest Android code for SheepDogVR-X.Y.Z-classic.N-codeNN-arm64.apk. Publish both assets together. Each download requires the expected URL, uploaded state, byte count and GitHub SHA-256. Redirects are restricted. Windows also checks paths, internal hashes, metadata and version. Android checks package, version, minimum OS, required ARM64 files, opening tracks and the installed signing certificate. Android still decides whether to install.

Le fichier catalog.json est un inventaire de livraison. Les applications consultent directement les métadonnées des 30 dernières releases GitHub. Le SHA-256 détecte un transfert altéré. Une compromission du compte de publication pourrait remplacer fichier et empreinte ensemble. Aucune signature indépendante du catalogue ou du ZIP. Le certificat Android historique est un certificat de débogage. Protéger la clé hors Git. Ces contrôles ne constituent ni un verdict antivirus ni une preuve de droits sur les contenus.

## Historique GitHub

Pour ne présenter que la stable, envisager le [retour en brouillon](https://docs.github.com/en/rest/releases/releases#update-a-release) des anciennes releases modifiables. Les [lecteurs sans droit de pousser](https://docs.github.com/en/rest/releases/releases#list-releases) perdent alors l’accès à ces pages et aux anciens liens de téléchargement. Les intégrations qui les utilisent peuvent cesser de fonctionner. Les mainteneurs avec droit d’écriture gardent accès aux brouillons. Les tags, commits et sources restent consultables selon la visibilité du dépôt. Conserver les entrées de compilation en archive privée. Comparer les identifiants, tailles, empreintes et tags avant et après. Arrêter si GitHub refuse ou si une référence change. Aucune suppression. Pour réafficher une ancienne version, republier son brouillon sans la désigner comme dernière release, après revue de sécurité.
