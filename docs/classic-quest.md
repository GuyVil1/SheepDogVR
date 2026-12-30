# Classic · Installation autonome sur Quest 3 / 3S

L’édition Quest se compose d’un seul APK ARM64. Le casque installe et vérifie les ressources grâce à son propre assistant. Aucune installation de PCVR, de SteamVR ou du Manager n’est nécessaire. L’installation de l’APK hors boutique nécessite une méthode de chargement autorisée par le casque. La HD est une préparation facultative effectuée exclusivement sur PC.

[Téléchargement et installation de 1.3.0-classic.10](../Quest/README.fr.md) · [Mises à jour sur place](classic-updates.md)

## Premier lancement

1. Installer l’APK signé. En cas de conflit de signature ou de version, arrêter et conserver l’application existante. Ne jamais la désinstaller pour contourner ce message.
2. Sur le stockage partagé, créer le dossier suivant. Utiliser **Download** (Téléchargements). Les sous-dossiers de packs sont facultatifs.

```text
Download/SheepDogVR/
  game/
  packs/
    audio/
    textures/
    enhanced/
```

3. Pour une installation simple, placer l’ISO directement dans `Download/SheepDogVR/`. Autre possibilité, placer dans `game/` une seule ISO PC PAL compatible, ou les dossiers `Levels`, `References`, `Musics`, `Voices` et `Bonus`, directement ou ensemble dans un sous-dossier. Le lecteur accepte les images ISO 9660 avec noms longs Joliet et secteurs de 2 048 octets. L’index correspond aux 563 fichiers de l’édition PC PAL vérifiée. Aucune installation des exécutables du disque. Les images compressées, BIN/CUE, les autres pressages ou éditions modifiées ne sont pas garantis.
4. Ouvrir SheepDogVR dans Sources inconnues. Utiliser le sélecteur système pour choisir **SheepDogVR** dans Download. Accepter « Utiliser ce dossier ». L’application conserve une autorisation de lecture limitée au dossier choisi. Voir [le sélecteur de dossiers Android](https://developer.android.com/training/data-storage/shared/documents-files#grant-access-directory).
5. Laisser l’import se terminer. Prévoir 439 Mo pour les originaux en plus des sources, la taille des packs à importer et 64 Mio de marge. Lors d’un remplacement, garder assez d’espace pour la copie précédente. Le casque contrôle les tailles et empreintes avant activation puis ouvre la scène VR.

Une installation existante peut continuer à fonctionner avec ses données privées sans autoriser de dossier. Pour détecter les nouveaux packs, lier le dossier proposé. Si l’autorisation est annulée, le jeu déjà installé reste accessible. Les mises à jour utilisent le même identifiant et certificat Android. Conserver les parties sur l’appareil.

## Packs communs

Les deux éditions utilisent `packs/<type>/<id>/<version>/pack.json` de schéma 2. Garder la casse des fichiers. Les [modèles](../Tools/Classic/templates) décrivent l’identité, la compatibilité, l’origine, la licence, la taille et le SHA-256 de chaque fichier. Les empreintes protègent l’intégrité des copies sans authentifier leur auteur. Utiliser des sources de confiance.

- **Audio** — Dès classic.6, l’APK inclut le générique et Jungle pour la présentation. En jeu, la musique originale reste disponible sans pack. Le pack complet de 13 pistes reste facultatif et permet de choisir la bande-son originale ou remasterisée dans Audio, y compris pendant une partie.
- **Textures** — 289 atlas PNG RGBA ×4. Dans les options graphiques, choisir les textures originales ou HD et relancer le jeu. Aucun calcul Real-ESRGAN dans le casque.
- **Enhanced** — Le type de pack externe est réservé. Le sélecteur intégré propose le rendu expérimental pour les niveaux 1 et 2.

Les options du jeu choisissent le mode de chaque catégorie. Le premier lancement qui suit un changement du dossier détecte les packs. En cas de plusieurs variantes compatibles d’une même catégorie, renseigner l’identifiant et la version dans [selection.json](../Tools/Classic/templates/selection.json) à la racine de packs. Le menu historique ne propose pas de liste de noms de variantes. Les packs ambigus ou incompatibles sont signalés. Une catégorie gérée par l’assistant revient aux originaux si son pack disparaît. Pour conserver une installation antérieure sans pack public, les anciens dossiers privés non gérés restent prioritaires en l’absence de remplacement. La valeur `original` permet d’écarter aussi une copie historique. Les anciennes copies déplacées dans `files/packs/previous` restent privées et occupent de la place.

Pour fabriquer les textures sur Windows, extraire le kit PCVR sans lancer le jeu. Ouvrir PowerShell dans le dossier du kit, puis adapter le chemin de la copie PAL extraite. Pour réutiliser un pack déjà préparé, copier directement le dossier de son identifiant et ses versions, sans régénérer les atlas.

```powershell
$game = 'D:\Jeux\Sheep'
$packs = Join-Path $PWD.Path 'packs'
$report = Join-Path $env:TEMP ('classic-' + [guid]::NewGuid().ToString('N') + '.json')
& .\runtime\python\python.exe -I -B .\runtime\upscale\catalog.py generate --game $game --root $packs --target quest --out $report
if ($LASTEXITCODE) { throw 'Échec de préparation HD' }
(Get-Content -Raw -LiteralPath $report | ConvertFrom-Json).textures
```

Copier `packs/textures/local-anime` sous `Download/SheepDogVR/packs/textures/`. Aucun fichier original ou dérivé, pack privé ou musique remasterisée ne doit être publié sans autorisation.
