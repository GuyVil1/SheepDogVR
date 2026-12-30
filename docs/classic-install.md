# SheepDogVR 1.3.0 · Installation / Setup

| Édition | Français | English |
|---|---|---|
| PCVR | [Installer sur Windows](../PCVR/README.fr.md) | [Windows setup](../PCVR/README.md) |
| Quest 3 / 3S | [Importer le jeu sur Quest](../Quest/README.fr.md) | [Headset setup](../Quest/README.md) |

[Release 1.3.0](https://github.com/GuyVil1/SheepDogVR/releases/tag/v1.3.0) · [SHA256SUMS.txt](https://github.com/GuyVil1/SheepDogVR/releases/download/v1.3.0/SHA256SUMS.txt) · [Mises à jour / Updates](classic-updates.md)

## Contrôle du téléchargement / Download check

Ouvrez PowerShell dans le dossier du téléchargement. Exécutez la ligne du fichier choisi. Comparez les 64 caractères avec la ligne correspondante de `SHA256SUMS.txt`. En cas de différence ou d’alerte, arrêtez et conservez le blocage.

In PowerShell, open the downloads folder and run the line for your file. Compare all 64 characters with the matching entry in `SHA256SUMS.txt`. Stop on any mismatch or security warning and leave blocked files alone.

~~~powershell
Get-FileHash -Algorithm SHA256 -LiteralPath ".\SheepDogVR-Windows-x64.zip"
Get-FileHash -Algorithm SHA256 -LiteralPath ".\SheepDogVR-1.3.0-classic.10-code24-arm64.apk"
~~~

A hash confirms file integrity. It cannot certify safety. [Windows advisory / Avis Windows](security-002.md)

## Packs

Sur PCVR, les packs vont dans `UserData\packs` à côté de `SheepDogVR.exe`. Sur Quest, utilisez `Download/SheepDogVR/packs/`. L’assistant les importe au prochain lancement. Le type de pack externe `enhanced` est réservé. Les améliorations Enhanced de cette release sont intégrées aux applications.


Conservez la structure `packs/<audio|textures>/<id>/<version>/pack.json`. ID en minuscules ASCII, chiffres ou tirets. Version numérique sur trois composantes. Les modèles du dossier templates sont indicatifs. Le script New-Pack.ps1 calcule les tailles et empreintes d’un dossier local, sans modifier les contenus ni écraser un manifeste. Pour PCVR ou Quest, l’utiliser sur Windows depuis le dossier du ZIP v1.3.0. Le paramètre -Packs permet de désigner le dossier de préparation.

- Exemple audio local dans le dossier de préparation des packs. Placez les 13 WAV dont les noms sont listés dans `runtime/upscale/tracks.json` sous `audio/remastered/1.0.0/Remastered`. Jungle peut être fourni une seule fois sous Opening. Le générique est facultatif, sous `Opening/Introduction_generique_trailer.wav`. Le couple générique et Jungle seul sous Opening est accepté pour le titre, sans débloquer les 13 titres. WAV PCM stéréo 16 bits, 44,1 ou 48 kHz. Exécuter `.\New-Pack.ps1 -Type audio -Id remastered -Version 1.0.0 -Author 'Auteur' -Origin 'Local' -License 'Privé'`.
- Pour les textures, placez les 289 atlas RGBA ×4 sous `textures/mon-hd/1.0.0/retexture/<scène>/page_NN.png` puis exécutez `.\New-Pack.ps1 -Type textures -Id mon-hd -Version 1.0.0 -Author 'Auteur' -Origin 'Local' -License 'Privé' -GameDir 'D:\Jeux\Sheep'`. Le générateur PCVR existant conserve son format historique.
- Un seul pack compatible par catégorie est choisi automatiquement. Pour en départager plusieurs, copier le modèle selection.json à la racine de packs et préciser les valeurs `id/version`. La valeur `original` désactive la catégorie. Sur PCVR, `legacy` donne priorité au dossier historique. Un pack invalide ou un conflit entraîne le repli de la catégorie. Les données existantes restent séparées.
- Redémarrer pour redétecter les dossiers. Choisir les textures dans les paramètres graphiques et la bande-son dans Audio. La musique peut ensuite changer en temps réel en pause. L’activation des textures demande une relance. Aucun composant propriétaire ne doit être redistribué sans autorisation. Les licences et crédits sont conservés dans licenses.

Voir les [modèles](../Tools/Classic/templates) et le [journal des essais](classic-tests.md).
