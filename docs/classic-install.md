# SheepDogVR Classic · Essai privé

Ne pas utiliser le Manager. Ces archives Windows sont indépendantes et ne contiennent ni données du jeu, ni atlas dérivés, ni WAV. Chaque édition demande votre copie PC PAL extraite (Levels, References, Musics, Voices et Bonus). Windows 64 bits, PowerShell 5.1 et pilotes Vulkan à jour. Vérifiez le SHA-256 du ZIP obtenu auprès du distributeur avant extraction dans un nouveau dossier accessible en écriture. Si Windows bloque le fichier, arrêtez et signalez le problème. Ne modifiez pas les protections.

## PCVR

Depuis le dossier extrait, exécuter `.\Install-PCVR.ps1 -Launch`. Le paramètre facultatif `-Destination 'D:\Jeux VR'` permet de choisir le disque. Chaque build est isolé. Le script affiche le chemin de SheepDogVR.exe. Configurer SteamVR comme runtime OpenXR, choisir la copie PC et jouer en Originales ou préparer Anime ×4 dans le lanceur. Le bouton Packs locaux ouvre le dossier du profil existant. Les options et parties restent sous `%LOCALAPPDATA%\SheepDogVR\windows-test\save-data`. Garder l’ancienne installation pour revenir en arrière.

## Quest 3 / 3S

Pour le code 19 et les versions suivantes, utiliser [l’APK autonome et son assistant](classic-quest.md). Les instructions Windows Quest ci-dessous et dans les anciens ZIP concernent uniquement le code 18.

### Archive du code 18

Prérequis de cet essai privé : mode développeur, un casque déverrouillé, débogage USB autorisé et Android Platform Tools officiels. Fermer le jeu. Depuis le dossier extrait, exécuter `.\Install-Quest.ps1 -GameDir 'D:\Jeux\Sheep' -AndroidSdk 'D:\Android\Sdk'`. Le dossier SDK contient platform-tools\adb.exe. Utiliser `-GenerateHD` pour fabriquer Anime ×4 localement. Une mise à jour conserve l’identité Android. En cas de conflit de signature, arrêter et conserver les données. Ne jamais désinstaller pour corriger le conflit. Une fois les transferts vérifiés, débrancher puis ouvrir le jeu dans Sources inconnues.

## Packs

Sur PCVR, décompresser dans `%LOCALAPPDATA%\SheepDogVR\windows-test\packs`. Sur Quest, préparer les packs dans le dossier `packs` du kit Windows, puis relancer le script Quest avec `-PacksOnly` et les mêmes chemins. Conserver le kit et la copie originale. Le casque réutilise ses arbres privés `files/Audio` et `files/hd-v0.1`. Une nouvelle synchronisation est nécessaire après modification du dossier PC. Le mode Enhanced est réservé et inactif.

Structure : `packs/<audio|textures|enhanced>/<id>/<version>/pack.json`. ID en minuscules ASCII, chiffres ou tirets. Version numérique sur trois composantes. Les modèles du dossier templates sont indicatifs. Le script New-Pack.ps1 calcule les tailles et empreintes d’un dossier local, sans modifier les contenus ni écraser un manifeste. Pour PCVR, l’utiliser depuis le dossier installé. Pour Quest, depuis le kit.

- Exemple audio local : placer les 13 WAV dont les noms sont listés dans `runtime/upscale/tracks.json` sous `audio/remastered/1.0.0/Remastered`. Jungle peut être fourni une seule fois sous Opening. Le générique est facultatif, sous `Opening/Introduction_generique_trailer.wav`. Le couple générique et Jungle seul sous Opening est accepté pour le titre, sans débloquer les 13 titres. WAV PCM stéréo 16 bits, 44,1 ou 48 kHz. Exécuter `.\New-Pack.ps1 -Type audio -Id remastered -Version 1.0.0 -Author 'Auteur' -Origin 'Local' -License 'Privé'`.
- Textures : placer les 289 atlas RGBA ×4 sous `textures/mon-hd/1.0.0/retexture/<scène>/page_NN.png` puis exécuter `.\New-Pack.ps1 -Type textures -Id mon-hd -Version 1.0.0 -Author 'Auteur' -Origin 'Local' -License 'Privé' -GameDir 'D:\Jeux\Sheep'`. Le générateur PCVR existant conserve son format historique.
- Un seul pack compatible par catégorie est choisi automatiquement. Pour en départager plusieurs, copier le modèle selection.json à la racine de packs et préciser les valeurs `id/version`. La valeur `original` désactive la catégorie. Sur PCVR, `legacy` donne priorité au dossier historique. Un pack invalide ou un conflit entraîne le repli de la catégorie. Les données existantes restent séparées.
- Redémarrer pour redétecter les dossiers. Choisir les textures dans les paramètres graphiques et la bande-son dans Audio. La musique peut ensuite changer en temps réel en pause. L’activation des textures demande une relance. Aucun composant propriétaire ne doit être redistribué sans autorisation. Les licences et crédits sont conservés dans licenses.

Les essais et les modèles sont locaux. Les versions et références historiques sont décrites dans packs.md.
