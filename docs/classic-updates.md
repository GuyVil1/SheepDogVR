# SheepDogVR · Mises à jour / Updates

[PCVR FR](../PCVR/README.fr.md) · [Quest FR](../Quest/README.fr.md) · [PCVR EN](../PCVR/README.md) · [Quest EN](../Quest/README.md)

## Révision PCVR du 30 décembre 2026 / PCVR revision

Le [ZIP 1.3.0](https://github.com/GuyVil1/SheepDogVR/releases/tag/v1.3.0) remplace le premier fichier Windows sans changer de numéro. Une installation 1.3.0 ne proposera donc pas ce remplacement. [Vérifiez l’empreinte](classic-install.md), extrayez le ZIP dans un **nouveau dossier** et reprenez le profil comme indiqué dans le [guide PCVR](../PCVR/README.fr.md). L’APK code 24 est inchangé.

The [replacement 1.3.0 ZIP](https://github.com/GuyVil1/SheepDogVR/releases/tag/v1.3.0) keeps the same version. The updater will not offer it to existing 1.3.0 installations. [Check the hash](classic-install.md), extract to a **new folder** and follow the [PCVR guide](../PCVR/README.md) to import your profile. The Quest APK is unchanged.

## Recherche intégrée

La recherche est manuelle et nécessite des releases accessibles sans authentification. Pendant la phase privée, téléchargez les fichiers avec un compte autorisé. Les applications peuvent alors recevoir une erreur 404. L’accès anonyme reste à essayer après ouverture.

- **PCVR** · Fermez le jeu. Dans SheepDogVR.exe, ouvrez **Mises à jour → Vérifier les mises à jour**. Comparez les versions, acceptez le téléchargement, puis fermez et rouvrez le lanceur. Il prépare un dossier de version distinct et bascule le fichier active.json après vérification. Pour revenir en arrière après une mise à jour intégrée, utilisez **Restaurer la version précédente** et relancez. Maintenez Maj au démarrage du lanceur de base pour le rouvrir directement si nécessaire. Les jeux, profils et packs sont hors des dossiers de version.
- **Quest** · Au démarrage, touchez **Mises à jour** avant le départ en VR. Comparez les versions et choisissez **Télécharger**. Autorisez cette source dans les paramètres si Android le demande et si elle est bien identifiée. Revenez dans l’assistant et confirmez la mise à jour dans la fenêtre Android. Conservez au moins deux fois la taille de l’APK plus 96 Mio libres. Si le casque ne propose pas cette autorisation, utilisez la méthode manuelle du guide Quest. Aucune installation silencieuse. En cas de conflit de certificat, arrêtez. Ne désinstallez jamais le jeu.
- **Interruption** · La recherche est facultative. Vous pouvez jouer hors ligne. Après un échec réseau, un refus ou un manque d’espace, corrigez la cause et relancez la demande. Le téléchargement repart du début. Si un contrôle d’intégrité échoue à nouveau, conservez la version installée et signalez le problème.

## English

While private, use an authorized GitHub account to download the release, check the file against SHA256SUMS.txt and follow the edition guide. Install Windows side by side or update Android in place. The apps have no credentials and may see a 404.

When downloads are publicly accessible, close the PC game, open **Mises à jour → Vérifier les mises à jour**, compare versions, approve and reopen the launcher. **Restaurer la version précédente** switches back after an in-app update. Hold Shift when starting the base launcher for recovery.

On Quest, tap **Updates** before VR starts. Compare versions, choose **Download**, allow the identified source if prompted, return to setup and confirm in Android. Keep twice the APK size plus 96 MiB free. If the OS does not offer this permission, use the manual Quest guide. Stop on signer mismatch. Never uninstall. After failure or cancellation, play offline or retry from the beginning.

## Catalogue et confiance / Trust

The apps query the first 30 [GitHub releases](https://api.github.com/repos/GuyVil1/SheepDogVR/releases?per_page=30) over HTTPS. They select stable v1.x.y tags only, using the highest Windows version for SheepDogVR-Windows-x64.zip and the highest Android code for SheepDogVR-X.Y.Z-classic.N-codeNN-arm64.apk. Publish both assets together. Each download requires the expected URL, uploaded state, byte count and GitHub SHA-256. Redirects are restricted. Windows also checks paths, internal hashes, metadata and version. Android checks package, version, minimum OS, required ARM64 files, opening tracks and the installed signing certificate. Android still decides whether to install.

La version 1.3.0 ne requiert aucun fichier catalog.json. Les applications consultent directement les métadonnées des 30 dernières releases GitHub. Le SHA-256 détecte un transfert altéré. Une compromission du compte de publication pourrait remplacer fichier et empreinte ensemble. Aucune signature indépendante du catalogue ou du ZIP. Le certificat Android historique est un certificat de débogage. Protéger la clé hors Git. Ces contrôles ne constituent ni un verdict antivirus ni une preuve de droits sur les contenus.

## Historique GitHub

Les anciennes releases sont en brouillon. Leurs téléchargements sont réservés aux mainteneurs autorisés. Les tags et les commits restent dans le dépôt. Les versions antérieures du Manager sont suspendues. [Historique de sécurité](security-002.md).
