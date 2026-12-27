# SheepDogVR · Passation

[État](PROJECT.md) · [Feuille de route](ROADMAP.md) · [SECURITY-002](docs/security-002.md)

## Prochaine intervention

Attendre le retour physique de l’essai PCVR indépendant sur le deuxième PC. Consigner le résultat sans assimiler l’avertissement SmartScreen à une alerte Wacatac. L’analyse complète a été interrompue. Vérifier le poste avant toute compilation ou publication et appliquer les [contrôles propres à chaque édition](docs/security-002.md).

Laisser le Manager 1.1.1 en sommeil et conserver son historique. L’incident SECURITY-001 reste ouvert dans l’attente du verdict de Microsoft. Garder Enhanced séparé.

## Packs et compatibilité

Consulter [l’architecture des packs](docs/packs.md) avant de définir les deux installateurs. Préserver les dossiers HD existants, les fichiers audio personnels et les chemins privés de Quest. Le schéma proposé et le sélecteur de rendu Enhanced restent à concevoir et à valider. Aucun transfert, changement de format ou déplacement automatique n’est engagé.

## Historique de la distribution privée suspendue

Le tag `manager-v1.1.1` associait PCVR v1.1.6-rc.8 et Quest 0.0.9-polish.3 (code 17). Les procédures d’installation et de mise à jour du Manager sont archivées.

- L’installation et la réparation PCVR sur profil isolé ont réutilisé la HD. Sur Quest 3S, le passage du code 16 au code 17 par ADB a conservé la signature et les données contrôlées. Ces tests techniques ne confirment pas l’écoute dans le casque.
- Garder le dépôt privé. Le [protocole 1.1.0](docs/manager-test.md) est historique.

## Musique

Ces deux fichiers figurent dans l’historique privé depuis `929b5da` et dans les deux paquets. Voir les [empreintes](Tools/opening.json).

- `Private/Audio/Opening/Introduction_generique_trailer.wav` — générique synchronisé avec le logo.
- `Private/Audio/Opening/Jungle_v1_Remastered.wav` — transition du titre et une des treize pistes du pack complet.

Le responsable du projet doit clarifier leurs droits de diffusion avant toute ouverture. Examiner aussi les anciens commits, archives de sources et releases. Retirer les fichiers de la seule version courante les laisserait dans l’historique. Aucune décision sur les droits n’est consignée ici.

Le PC cherche les deux pistes intégrées dans `runtime/Audio/Opening` et l’APK dans `assets/Audio/Opening`. Un dossier personnel peut avoir priorité. Pour [tester les paquets](docs/private-opening.md), utiliser un profil isolé sans pack, attendre 65 secondes au titre puis entrer dans un niveau et vérifier la musique originale. Les douze autres pistes restent locales. Avec le pack complet, contrôler le changement en pause.

## Références de comparaison

| Essai | Référence conservée | Provenance |
|---|---|---|
| [Interfaces PCVR](PCVR/docs/polish-003.md) | `polish-003-validated` | `1fd22a1` |
| [Télévision PCVR](PCVR/docs/polish-005.md) | `polish-005-validated` | `89b44e5` |
| [Musique PCVR](PCVR/docs/polish-004.md) | `polish-004-validated` | binaire `ae4519a`, lanceur `3b2fd28` |
| [Quest autonome](Quest/docs/quest-009.md) | `quest-009-polish-validated` | `043d8b9`, APK `0.0.9-polish.2`, code 16 |

Vérifier le SHA-256 des archives locales sous `out/archive/<tag>/` avant réemploi. Sur PCVR, laisser `-TvAnchor` et `-Remastered` absents de `Start-FullPolish.ps1` pour respecter les préférences. Pour isoler le comportement de la télévision, `-TvAnchor 1` fixe le cadre et `-TvAnchor 0` le fait suivre la tête.

Sauvegarder la progression avant intervention. Conserver la clé Android hors Git. Ne jamais désinstaller pour contourner un conflit de signature ni forcer une rétrogradation. Préserver les données de l’autre édition. Les [journaux historiques](docs/verification.md) restent disponibles.
