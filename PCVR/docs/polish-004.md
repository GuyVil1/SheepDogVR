# POLISH-004-001 · Ouverture et bande-son PCVR

Essai Windows du 26 décembre 2026. Branche locale `feature/vr-audio-opening-experience`, base `polish-005-validated` (75dcc06). Code `ae4519a8b4a5bf61f018f263d6ef84ef2c0945b5`. Retour physique et correctif du lanceur consignés en fin de journal.

## Installation manuelle facultative

Dans l’Explorateur Windows, ouvrir `%LOCALAPPDATA%\SheepDogVR-Audio\Audio`. Créer les sous-dossiers Opening et Remastered si nécessaire. Copier les WAV sous les noms exacts du tableau. Opening reçoit le générique et Jungle. Remastered reçoit les douze autres morceaux. Un pack autonome peut placer Jungle directement dans Remastered. Si les deux copies existent, la version valide dans Opening est prioritaire.

Le dossier est extérieur à l’installation PCVR et au stockage du Manager. L’examen des déplacements de versions et de caches dans Manager/Engine.cs et Manager/Storage.cs ne montre aucune suppression de ce dossier dans la configuration standard. Ne pas le choisir comme cible d’installation ou de cache. Aucune mise à jour destructive n’a été exécutée. Aucun changement requis du Manager. Aucun WAV suivi dans Git ou ajouté à une archive publique. Attendre la clarification des droits et une autorisation explicite avant toute éventuelle inclusion des deux pistes d’ouverture. Les douze autres restent externes.

Sans pack, les musiques originales restent actives. Sans générique, la pendule de secours conserve le départ à 8,970 s. Jungle remasterisée se lance dans le menu si disponible. Si le joueur attend, le générique se termine par un fondu vers Jungle. Au retour au titre, il ne redémarre pas.

Paramètres → Audio → Bande-son. Le choix de jeu, initialement Originale, est enregistré dans PCPolishV1 (VX_MUSIC). Un changement prend effet sans redémarrage. Le pack exige les treize pistes, indépendamment du générique. Le contrôle périodique vérifie RIFF, les tailles des blocs, le format PCM stéréo 16 bits et la fréquence 44,1 ou 48 kHz. Un fichier manquant ou illisible provoque le retour à l’original. La détection peut prendre environ deux secondes, puis le fondu. Un conteneur valide dont les échantillons sont altérés n’est pas détectable par le seul contrôle de structure.

## Inventaire et préparation

Les 14 copies locales ont le même SHA-256 que les masters. Détail complet dans `SheepDogVR-Audio/04_Final/Inventaire-POLISH-004.csv` hors Git. Le gain linéaire fixe est calculé par morceau, cible RMS globale −19 dBFS, avec plafond de 0,82 en amplitude échantillonnée avant le volume du jeu. Aucune compression dynamique ou réécriture des WAV. Les deux fichiers 48 kHz sont interpolés vers le mixeur stéréo 44,1 kHz. Le gain du flux musique reste celui du jeu.

| Fichier | Destination ou scène | Hz | Durée (s) | Gain | Bornes faibles début / fin (trames) |
|---|---|---:|---:|---:|---:|
| `DNBASS_v2_Remastered.wav` | 12 | 44100 | 183.950023 | 0.51182 | 15193 / 38687 |
| `FRONZYLAST_v3_remastered.wav` | X | 44100 | 179.67 | 0.4851 | 17389 / 28444 |
| `Introduction_generique_trailer.wav` | Opening · générique | 48000 | 60.393229 | 0.82 | non coupé |
| `JAMI Full_Remastered.wav` | 2 | 44100 | 192.43 | 0.55345 | 10336 / 9609 |
| `JAZZ90_v3_Remastered.wav` | 4 et 11 | 44100 | 193.51 | 0.54295 | 9675 / 1264 |
| `Jungle_v1_Remastered.wav` | Opening · menus, hub et tutoriel | 48000 | 50.853479 | 0.81967 | 0 / 0 |
| `JUNGLERHODES01_v2_Remastered.wav` | 8 | 44100 | 190.79 | 0.55009 | 13399 / 24329 |
| `JUNGLETUTORIAL_v2_Remastered.wav` | 14 | 44100 | 211.470023 | 0.53063 | 9043 / 20237 |
| `Luney_v2_Remastered.wav` | 5 et 6 | 44100 | 220.43 | 0.54956 | 11175 / 10157 |
| `Mix Jami_v2_Remastered.wav` | 3 | 44100 | 231.11 | 0.59177 | 10922 / 9867 |
| `NEWS1LAST_v2_Remastered.wav` | 13 | 44100 | 233.27 | 0.57251 | 9451 / 29723 |
| `ROAD MARECAGE_v2_Remastered.wav` | 9 et B2 | 44100 | 199.27 | 0.52266 | 15261 / 21190 |
| `Trip_v1_Remastered.wav` | 1 et B1 | 44100 | 232.27 | 0.57493 | 8475 / 34391 |
| `Zilla_v2_Remastered.wav` | 7 et 10 | 44100 | 184.95 | 0.55429 | 8879 / 5449 |

Les treize boucles utilisent les bornes mesurées sur les remasters (seuil de 64 unités PCM), puis un recouvrement linéaire de 62,5 ms à vitesse constante. Jungle conserve ses extrémités. Le générique est lu une fois du début sans coupe ni fondu initial. Le fondu vers le menu dure 800 ms. L’ancien flux continue en arrière-plan pour conserver les notifications et le repli. Aucune substitution des voix ou du son des vidéos.

## Preuves techniques

- Release x64 D3D12, `PCVR/build-vr/Release/SheepD3D.exe`, 6 665 216 octets. SHA-256 `0DDF25324D88A2F857DB8665AA35FB054A0292B07DD679BD25A57C2276DDCE5D`.
- `PCVR/tools/Test-AudioPack.ps1` sur profils temporaires. 11 contrôles réussis. Huit configurations (vide, introduction, Jungle, ouverture complète, partiel, complet, autonome sans générique, fichier tronqué), bus de mixage, lecture avec sortie SDL simulée et saut anticipé. Les cas de détection utilisent des WAV synthétiques sauf le pack complet. Le test du bus charge les vrais fichiers, vérifie les 18 indices historiques pour les 13 morceaux, les raccords, le fondu et la fin du générique.
- Seuil logique à la trame 430 560 de la source 48 kHz, soit 395 577 trames de mixage. Lecture SDL observée à 8,97129 s au premier sondage après seuil. Saut testé à 0,26651 s avec retour à Jungle puis à l’original. L’horloge interpole dans le bloc rendu en tenant compte de la file SDL. La latence jusqu’aux écouteurs et au compositeur VR est à mesurer au casque.
- Captures GPU hors casque avec horloge imposée, deux yeux distincts, dans `PCVR/build-vr-tests/POLISH-004-001/`. Noms en millisecondes, −1 pour le titre précédent. Logo absent à 8969, départ à 8970 à 6,05 m, approche à 9280, rebond à 9700 à 1,678 m, retour à 1,75 m à 9910, invite progressive à 10500 et visible à 10900. L’épaisseur utilise des silhouettes décalées en profondeur et le reflet module la luminosité du PNG. La caméra reste inchangée.
- `PCVR/tools/Test-FullPolish.ps1 -AllLanguages` avec chemin HD, 34 contrôles réussis. Sélecteur, persistance, réinitialisation, captures stéréo des interfaces, ancrage TV simulé, sauvegarde témoin inchangée. Quinze scénarios supplémentaires réussis sur profils isolés, dont transitions, pause, capture par Sam, création, chargement, refus et écrasement. Journaux locaux `PCVR/build-vr/polish004-*.log`.
- Pour reproduire une capture, utiliser `Start-FullPolish.ps1 -Capture -Page title -OpeningCaptureMs 9700 -Opening 1`. Les scripts Windows partent de la configuration locale du Manager. Le script de lancement accepte -AudioDirectory pour une racine d’essai, -Opening et -Remastered pour les surcharges 0 ou 1. Sans surcharge, le choix du joueur est modifiable. Variables équivalentes du moteur, SDW_VR_TITLE_OPENING et SDW_VR_REMASTERED_AUDIO.

## Protocole initial sur Quest 3S en PCVR

1. Ouverture avec HD. Observer le studio et Daffy, tourner la tête, vérifier le départ du logo sur la rupture musicale, le relief, le reflet, le rebond, le confort puis l’invite. Attendre la fin, revenir au titre, vérifier la lecture unique. Relancer puis passer immédiatement en maintenant A. Vérifier le fondu et une seule action. Comparer avec -Opening 0.
2. Pack. Sans forcer -Remastered, écouter Jungle dans le menu puis le hub et le tutoriel en Originale. Passer en Remasterisée depuis la pause, contrôler le volume, les dialogues, les vidéos et les raccords sur la durée. Changer de niveau, relancer et réinitialiser. Tester une racine vide avec -AudioDirectory. Vérifier aussi la disparition d’une piste sur une copie de test.
3. Ne pas fusionner ni publier avant retour physique et décision du responsable. Rétablir le gel après validation. La référence de retour reste polish-005-validated.

## Retour physique POLISH-004-001 et essai correctif POLISH-004-002 · 26 décembre 2026

Sur Quest 3S en PCVR (ae4519a), le testeur confirme le bon fonctionnement de l’ouverture, du rendu et de la bande-son. Seule réserve, le sélecteur était bloqué depuis les paramètres, y compris en jeu. Le premier lancement échouait sans -Remastered. Le lancement effectué avec -Remastered 1 imposait le remaster pour ce processus.

**Diagnostic reproduit.** Hors capture, le script réaffectait la valeur absente de SDW_VR_REMASTERED_AUDIO au paramètre soumis à ValidateSet, provoquant ValidateSetFailure avant le lancement. Le script corrigé écarte toute surcharge héritée et ne transmet cette variable que pour -Remastered 0 ou 1 explicite. La lecture facultative de la variable Opening évite aussi de réaffecter une chaîne vide au paramètre validé. Aucun changement de comportement du générique.

**Contrôles hôte.** Même exécutable et même SHA-256 que ci-dessus. Aucun moteur recompilé. Sous Windows PowerShell, contrôle du ProcessStartInfo du lancement normal avant démarrage du lanceur, sur répertoire de test vide. Absence de variable enfant sans argument, même si le terminal impose 1. Valeurs explicites 0 et 1 transmises, même face à une valeur héritée contraire. Lancement préparé aussi sans aucun des deux arguments facultatifs.

Dix captures sur profil isolé avec HD et pack complet. Les modes forcés affichent respectivement Originale et Remasterisée. Sans surcharge, le test d’accueil modifie la ligne, relit Remasterisée au lancement suivant et rétablit Originale par réinitialisation. Empreinte de Progress.dat inchangée. Les tests de pause du hub et du niveau vérifient l’accès aux paramètres et le retour. Les deux entrées utilisent le même FullInput et la même condition Music_Available() && Music_Forced()<0, indépendamment de fromPause. Ces tests de pause ne changent pas eux-mêmes la piste. Journal local dans PCVR/build-vr/polish004-002.log.

**À confirmer au casque.** Lancer Start-FullPolish.ps1 avec -TestProfile polish004, -Opening 1 et le pack HD, sans -Remastered. Choisir Remasterisée depuis l’accueil, entrer dans un niveau, choisir Originale depuis la pause puis reprendre. Faire le trajet inverse et relancer pour contrôler la persistance. Le générique et Jungle dans les menus restent indépendants du choix de jeu. Aucune fusion ou publication.

## Clôture · 26 décembre 2026

Le testeur confirme sur Quest 3S en PCVR la validation de POLISH-004-002. Il peut basculer librement entre Originale et Remasterisée en temps réel, y compris en pleine partie. Ce retour complète la validation du générique et du rendu de POLISH-004-001.

Le SHA-256 du binaire archivé sans recompilation correspond à celui de ae4519a indiqué ci-dessus. Aucun changement de source moteur entre ae4519a et 3b2fd28. Empreinte du lanceur testé 3b2fd28 : `8FA2FDBB0B7E8F53735EEB5385D25EB8EC928E8A455AD8625AE550A3511FC89B`. Archive locale `out/archive/polish-004-validated/` avec exécutable, empreinte, script et profil. Aucun WAV. Tag annoté local `polish-004-validated`. Gel fonctionnel PCVR rétabli.
