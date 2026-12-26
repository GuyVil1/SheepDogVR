# POLISH-005-001 · Télévision PCVR — 26 décembre 2026

Branche locale `feature/vr-tv-spatial-anchor`, base `4f62e0e` (polish-003-validated), code `89b44e514526f754251c777af0ecb9bd5c68e166`. Essai sur hôte Windows, D3D12, sans casque. Validation physique distincte consignée ci-dessous.

## Hypothèse et mécanisme

La télévision doit conserver une pose identique dans LOCAL quand la tête change de pose. À la première soumission suivie et valide, xrLocateSpace mesure VIEW dans LOCAL à l’heure prédite de l’image. Le quad OpenXR conserve cette origine et cette orientation pour les deux yeux. Hauteur et distance sont appliquées dans cette base fixe. La taille conserve le ratio historique. Sans suivi initial valide, la couche attend. Le recentrage volontaire, le changement de repère LOCAL à son échéance et la réouverture renouvellent la pose. Le mode historique conserve le quad VIEW. Aucun changement de contenu CRT, de masque ou de dialogue.

## Build et preuves locales

- CMake, cible SheepD3D, Release x64 (PE 8664). `PCVR/build-vr/Release/SheepD3D.exe`, 6 651 904 octets. SHA-256 `AE04E03C01C3FAAB620935ADDCD15712DB9246B3B0FA5190BB5B36463A8C11B8`.
- `PCVR/tools/Test-FullPolish.ps1 -AllLanguages` avec chemin du pack fourni. 34 contrôles réussis, deux vues distinctes par capture, dont titre, menus, pause, dialogues, annulation, persistance et réinitialisations. Progress.dat inchangé entre les trois processus de contrôle. Journaux locaux dans PCVR/build-vr/polish005-tests.log et PCVR/build-vr-tests.
- `Start-FullPolish.ps1 -Capture -Page cinema` déclenche le test de pose. 1 000 poses simulées, invariance bit à bit, disparité théorique pour 64 mm, lacet et tangage, dimensions personnalisées, recentrage, maintien du clic, changement de repère, fermeture, réouverture et retour VIEW réussis. Captures de la page dans les sept langues, surcharges 0 et 1 vérifiées.
- Scénarios supplémentaires réussis sur profils jetables, dont création, chargement, refus, annulation, écrasement, pause, capture par Sam et chaîne hub → 1 → hub → 2 → hub → roue. Chaîne et Sam rejoués avec HD active, HD=1 sur les six scènes. Capture française forcée en spatial avec atlas HD de 11 pages.
- Ces tests hors casque ne mesurent ni la dérive du runtime ni la perception du relief. Ils ne couvrent pas la lecture intégrale des cinématiques.

## Protocole de reproduction

Depuis la racine, lancer en PowerShell avec le pack local contenant retexture.

```powershell
$pack = Join-Path $env:LOCALAPPDATA 'SheepDogVR\windows-test\packs\upscale-v1-anime-hdv01-x4-7b245d58b494b56b4e6eb4b6dbc88fc36e6096e1607a25172656daeedbc06801'
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\PCVR\tools\Start-FullPolish.ps1 -TestProfile polish005 -HdPack $pack -EnableHd -Polish 1 -MenuPolish 1 -BackFix 1 -FullUI 1 -OptionsPolish 1 -DialogueFix 1 -TvAnchor 1
```

1. Tourner la tête, regarder ailleurs et revenir. Se décaler, se pencher et approcher. Contrôler stabilité, perspective, profondeur, sous-titres, bandes noires et CRT.
2. Recentrer avec F7 ou le clic du stick droit, vérifier un seul repositionnement. Tester une nouvelle ouverture dans une autre direction, une fin normale et un saut vers le jeu.
3. Relancer avec -TvAnchor 0 et vérifier le suivi historique. Comparer taille, hauteur, distance et scanlines dans les deux modes.
4. Retirer -TvAnchor et toute variable SDW_VR_TV_SPATIAL_ANCHOR héritée. Dans Interface et cinéma, changer le choix, relancer et vérifier la persistance puis les deux réinitialisations. La surcharge de lancement verrouille uniquement ce choix et ne remplace pas la préférence. Le profil de test est séparé du Manager.

## Clôture physique

Le 26 décembre 2026, le testeur confirme la validation intégrale de POLISH-005-001 sur Quest 3S en PCVR. Il a éprouvé les options, l'ancrage spatial et plusieurs niveaux sans constater de régression.

Binaire original copié sans recompilation dans `out/archive/polish-005-validated/SheepD3D.exe`. Le SHA-256 de la source et de la copie correspond à celui du build ci-dessus. Empreinte dans `SheepD3D.exe.sha256`. Tag local annoté `polish-005-validated`.

Le profil utilise le défaut spatial intégré au build. Un choix enregistré reste prioritaire hors surcharge. Le mode « Suit la tête » restaure le comportement historique.
Gel fonctionnel PCVR hors correctifs de bugs et POLISH-004. Attendre la livraison des 13 pistes remasterisées avant toute intégration audio.
