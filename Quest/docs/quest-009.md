# QUEST-009 · Finitions autonomes

## Référence et périmètre

Le 26 décembre 2026, sur la branche locale `feature/quest-ui-audio-polish` issue de `69953aa` (tag PCVR `polish-004-validated`). PCVR, Manager et leurs profils restent indépendants. Aucun changement de progression ou de format des sauvegardes prévu.

- Le logo officiel utilise la scène du plateau et l'horloge du mixeur SDL. Avec le générique, le mouvement commence à 8,970 s et l'invite apparaît à partir de 10,50 s. Sans générique, l'accueil reste accessible.
- Les menus, la navigation arrière, les confirmations, les dialogues et les paramètres utilisent les mécanismes PCVR. Android dessine les cartes de texte en cache avec Canvas et la police système. Les métriques peuvent différer de Windows. Le miroir PC est exclu. Les réglages propres au Quest restent accessibles, notamment les textures originales ou HD, la résolution et le MSAA.
- La télévision utilise un repère spatial OpenXR LOCAL ou le suivi de tête VIEW selon le réglage. Vérifier également le recentrage.
- La musique originale reste disponible et constitue le choix de jeu par défaut sur un profil neuf. Les 13 pistes de jeu permettent la sélection de la version remasterisée à l'accueil et en pause. Le générique et l'ambiance du menu sont indépendants du choix en jeu. Sans pack complet, les niveaux utilisent les originaux. Les dialogues passent toujours par le mixeur du jeu.
- Les WAV restent locaux dans `files/Audio/Opening` et `files/Audio/Remastered` sous `org.sheepdogvr.original`. Le script de transfert compare les SHA-256, ignore les fichiers identiques et refuse de remplacer un fichier différent. Ne jamais déposer les musiques dans Git, l'APK ou un paquet de distribution.

## Journal des essais · Quest 3S, Android 14, API 34

### QUEST-009-001 · 0.0.9-polish.1

Essais techniques sur appareil par ADB, profils isolés. Avant transfert, `polish-original` a confirmé le repli sans aucun WAV. Avec le pack, tests des cartes Android, du titre, des choix de musique depuis l'accueil et la pause, de la persistance et des poses TV. Décodage, changements de piste, lecture réelle du mixeur à 8,97190 s, transitions et restauration HD après redémarrage réussis. L'injection de trois actions A en mode `xr-new` atteint l'introduction stéréo CRT. Cet essai XR réduit la résolution à 75 % sur son profil uniquement.

La capture initiale en projection native montre l'invite avant le logo. La variante historique du shader Vulkan ignore l'opacité des cartes. Build intermédiaire remplacé, ne pas l'utiliser comme référence.

### QUEST-009-002 · 0.0.9-polish.2, code 16

Commit moteur `043d8b9`. Une variante de fragment dédiée aux éléments d'interface applique le fondu, avec omission de l'invite à opacité nulle. Le monde conserve son pipeline. APK de test ARM64 `Quest/build-quest-008/SheepDogVR-Q009.apk` (répertoire de compilation historique), 13 075 362 octets.

- SHA-256 du fichier et de la copie relue depuis Android `7BB39E83E0E48880F15421FD7713E6FC6BE6899A049EFB3D2EE9FCDD281CFD26`.
- Vérification APK, alignement, bibliothèques, absence de WAV et signature v2. Empreinte SHA-256 du certificat de test identique à la version installée antérieure `926ffa3e1356fa3c4b568e5e18cea5d93ef1f81424933b789c06f9e630ba36f7`.
- Installation par mise à jour ADB sans désinstallation ni effacement. Volumes observés inchangés pour `files/original` (429 940 Kio) et `files/hd-v0.1` (111 608 Kio). Les 14 fichiers audio ont été vérifiés par SHA-256, générique compris. Ces mesures ne constituent pas une vérification exhaustive de chaque sauvegarde.
- Le PNG du logo et le nouveau SPIR-V de panneau ont été retrouvés octet pour octet dans la bibliothèque ARM64 de l'APK relu. Les scripts PowerShell passent l'analyse syntaxique. Les relances sur l'appareil se sont arrêtées avant l'activité du jeu, le verrouillage Meta `SensorLockActivity` conservant le focus. La suite automatisée et la capture du fondu n’ont donc pas été répétées sur .2. Les résultats de .1 restent propres à ce premier build.

## Reproduire localement

Depuis la racine unifiée, en PowerShell 5.1 avec le SDK configuré et le Quest déverrouillé en USB. Le premier appel réutilise le binaire contrôlé. Omettre `-TransferAudio` pour laisser les fichiers audio du casque en l'état. Le transfert requiert un APK de développement autorisant `run-as`. Source par défaut `%LOCALAPPDATA%\SheepDogVR-Audio\Audio`, personnalisable avec `-AudioRoot`.

```powershell
$script = '.\Quest\tools\quest-009\Invoke-Polish.ps1'
& $script -Install -TransferAudio -Launch
# Contrôles sur profils de test après installation du pack complet
& $script -TestWithPack
# Nouvelle compilation uniquement si nécessaire, avec le cache SDK local
& $script -Build -Offline -SdkRoot 'E:\gaming\VR PROJECT\SDK'
```

Le test `polish-original` du deuxième build utilise un chemin audio isolé vide, sans déplacer le pack installé. Pour isoler une régression audio, repasser à Originale dans les options. Pour tester la TV, alterner les deux modes. Ne pas désinstaller l'application ni effacer ses données en cas d'échec. Ne pas forcer de rétrogradation Android.

## Clôture · 26 décembre 2026

Le joueur valide physiquement QUEST-009-002 sur Meta Quest 3S en autonomie. Il confirme que les options sont correctement configurées et que les fonctionnalités testées fonctionnent. Ce retour porte sur son essai. La campagne intégrale et les performances prolongées ne sont pas établies par cette confirmation.

Le manifeste Android confirme `org.sheepdogvr.original`, version `0.0.9-polish.2`, code 16, ABI `arm64-v8a`. Le SHA-256 ci-dessus concorde entre le fichier de compilation, la copie relue depuis le casque lors du déploiement, le fichier d’empreinte et la copie archivée. Aucune recompilation ni modification fonctionnelle à la clôture.

Intégration locale par avance rapide dans `main` et tag annoté `quest-009-polish-validated`. Archive hors Git `out/archive/quest-009-polish-validated/SheepDogVR-Q009.apk` avec son fichier `.sha256`. Les WAV restent locaux et exclus de l’archive dans l’attente d’une clarification des droits. Aucune publication. Enhanced reste séparé.

## Protocole de validation physique de référence

1. Démarrer depuis les sources inconnues, sans PC. Laisser jouer le générique puis contrôler le départ du logo, la synchronisation, la lisibilité et l'absence d'invite prématurée. Refaire en sautant le générique, sans double validation.
2. Tester A, B, les confirmations, les options, les traductions et les dialogues avec les deux Touch Plus. Vérifier le retour au titre.
3. Depuis l'accueil choisir Remasterisée, entrer dans un niveau puis passer à Originale et revenir en pause. Vérifier l'écoute réelle après reprise, les boucles, les voix, les effets et la mémorisation après relance.
4. En cinématique, tourner la tête puis se déplacer, recentrer et vérifier l'ancrage et le suivi de tête séparément. Tester la fin et le saut, puis la reprise des commandes.
5. Contrôler HD et textures originales en respectant le redémarrage indiqué, sauvegarde sur un emplacement libre, recharge, retour au hub, veille et reprise. Comparer la fluidité à 100 % et MSAA 4×, cible 72 Hz. La stabilité prolongée et la campagne entière restent à confirmer.
