# SheepDogVR · Passation

[État](PROJECT.md) · [Feuille de route](ROADMAP.md) · [SECURITY-002](docs/security-002.md)

## Référence de diffusion

[SheepDogVR 1.3.0](https://github.com/GuyVil1/SheepDogVR/releases/tag/v1.3.0) · 30 décembre 2026. Seule release publiée. Les 16 autres entrées sont en brouillon. Les tags et les branches restent consultables selon la visibilité du dépôt. Le changement de visibilité revient au propriétaire.

- Tag v1.3.0 sur `e4fd9987ea58eeae931bcfef8b6d02240e10728e`. Consolidation de construction locale D044 `b5fff8a7a63e60c027679519afb3477c1ae5b92b`. Les sources générées par GitHub au tag ne reproduisent pas ces binaires. Conserver les entrées de construction privées séparément.
- PCVR · `SheepDogVR-Windows-x64.zip` reconstruit, SHA-256 `37c1f71efc7825db483f9303f591b83939f1c3cc285ffd7e57b8a7291302b9f8`. Même version interne. Suivre la [migration manuelle](PCVR/README.fr.md) et conserver le profil. [Incident Windows](docs/security-002.md).
- Quest · `SheepDogVR-1.3.0-classic.10-code24-arm64.apk`, SHA-256 `5e2d6334953652827a1e86d3e4f61c5b3f544878706dc2f575610d01f46b46ce`. Identifiant `org.sheepdogvr.original`. Certificat Android historique de débogage, empreinte SHA-256 `926ffa3e1356fa3c4b568e5e18cea5d93ef1f81424933b789c06f9e630ba36f7`. Conserver la clé hors Git.
- Après ouverture, tester les téléchargements sans compte et les [recherches de mise à jour](docs/classic-updates.md) sur les deux plateformes. Maintenir les anciennes releases en brouillon. Les anciens liens directs ne conviennent plus aux joueurs.

## Packs et compatibilité

Les packs audio et textures de schéma 2 sont détectés au démarrage. La HD se prépare sur PC. Voir [installation](docs/classic-install.md). Le rendu Enhanced livré est intégré aux applications. Le type de pack externe Enhanced reste réservé.

## Historique de la distribution privée suspendue

Le tag `manager-v1.1.1` associait PCVR v1.1.6-rc.8 et Quest 0.0.9-polish.3 (code 17). Les procédures d’installation et de mise à jour du Manager sont archivées.

- L’installation et la réparation PCVR sur profil isolé ont réutilisé la HD. Sur Quest 3S, le passage du code 16 au code 17 par ADB a conservé la signature et les données contrôlées. Ces tests techniques ne confirment pas l’écoute dans le casque.
- Le [protocole 1.1.0](docs/manager-test.md) est historique.

## Musique

Le responsable du projet a confirmé l’inclusion de ces deux fichiers dans les distributions PCVR et Quest. Vérifier séparément la portée de l’autorisation pour les fichiers bruts. Le nom `Private` n’impose aucune restriction d’accès dans Git. Les deux WAV sont présents sur main et dans l’historique. [Empreintes](Tools/opening.json).

- `Private/Audio/Opening/Introduction_generique_trailer.wav` — générique synchronisé avec le logo.
- `Private/Audio/Opening/Jungle_v1_Remastered.wav` — transition du titre et une des treize pistes du pack complet.

## Références de comparaison

| Essai | Référence conservée | Provenance |
|---|---|---|
| [Interfaces PCVR](PCVR/docs/polish-003.md) | `polish-003-validated` | `1fd22a1` |
| [Télévision PCVR](PCVR/docs/polish-005.md) | `polish-005-validated` | `89b44e5` |
| [Musique PCVR](PCVR/docs/polish-004.md) | `polish-004-validated` | binaire `ae4519a`, lanceur `3b2fd28` |
| [Quest autonome](Quest/docs/quest-009.md) | `quest-009-polish-validated` | `043d8b9`, APK `0.0.9-polish.2`, code 16 |

Vérifier le SHA-256 des archives locales sous `out/archive/<tag>/` avant réemploi. Sur PCVR, laisser `-TvAnchor` et `-Remastered` absents de `Start-FullPolish.ps1` pour respecter les préférences. Pour isoler le comportement de la télévision, `-TvAnchor 1` fixe le cadre et `-TvAnchor 0` le fait suivre la tête.

Sauvegarder la progression avant intervention. Conserver la clé Android hors Git. Ne jamais désinstaller pour contourner un conflit de signature ni forcer une rétrogradation. Préserver les données de l’autre édition. Les [journaux historiques](docs/verification.md) restent disponibles.
