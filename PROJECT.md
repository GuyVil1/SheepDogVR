# SheepDogVR · État du projet

[Présentation FR](README.fr.md) · [English](README.md) · [Décision de distribution](docs/security-002.md) · [Passation](HANDOVER.md)

## Distribution 1.3.0 · 30 décembre 2026

La [release de référence](https://github.com/GuyVil1/SheepDogVR/releases/tag/v1.3.0) réunit le [lanceur PCVR indépendant](PCVR/README.fr.md) et l’[APK autonome](Quest/README.fr.md) `1.3.0-classic.10`, code 24. Le Manager reste suspendu. Les joueurs apportent leur propre copie PC PAL. Original et HD restent disponibles. Les améliorations Enhanced intégrées concernent le tutoriel expérimental et les niveaux 1 et 2 sur PCVR, avec une sélection plus limitée des niveaux 1 et 2 sur Quest. Les modèles tiers privés sont exclus de cette distribution.

Les deux éditions candidates D044 ont été essayées sur deux PC et un Quest 3S. Avant le remplacement du ZIP Windows, le testeur a confirmé le téléchargement et l’ouverture de la nouvelle archive sur son deuxième PC. Les contrôles automatisés ne constituent pas une nouvelle validation complète en casque. Voir [journal](docs/classic-tests.md), [sécurité](docs/security-002.md) et [provenance](HANDOVER.md).

## Historique de la livraison unifiée

Le tag `manager-v1.1.1` (`d1a399b`) regroupe les paquets issus de `929b5da`. Les versions ci-dessous décrivent cette livraison historique.

| Édition | Paquet historique | Derniers retours physiques sur Quest 3S |
|---|---|---|
| [PCVR via SteamVR](PCVR/README.fr.md) | v1.1.6-rc.8 | Campagne terminée en PCVR. Menus, télévision et sélection musicale validés. Installation et jeu confirmés sur RC7. |
| [Quest autonome](Quest/README.fr.md) | 0.0.9-polish.3, code 17 | Plusieurs niveaux joués jusqu’au niveau 10, HD validée, options et fonctions testées confirmées sur polish.2. |

Ces retours portent sur les étapes précédant l’ajout des deux pistes aux paquets. L’écoute finale du titre sur ces paquets, la campagne autonome intégrale et les essais sur Quest 3 restent à confirmer.

## Références physiques et journaux

- PCVR, 26 décembre 2026 — [POLISH-001 à 003](PCVR/docs/polish-003.md) pour les interfaces, [POLISH-005](PCVR/docs/polish-005.md) pour l’ancrage et [POLISH-004](PCVR/docs/polish-004.md) pour le changement de bande-son en cours de jeu. Télévision fixe par défaut, suivi de tête mémorisé au choix.
- Quest — `quest-008-hd-validated` pour la HD puis [QUEST-009-002](Quest/docs/quest-009.md) pour les finitions autonomes.
- Installation — les deux éditions ont été testées par le joueur avec le Manager 1.0.1. Le [journal 1.1.0](docs/manager-003.md) couvre le stockage et la maintenance. Les [essais de la candidate 1.1.1](docs/private-opening.md) détaillent l’intégration des pistes et les contrôles sur hôte.

## Périmètre

Les deux moteurs restent indépendants. Les [instructions de compilation](docs/build.md) concernent les sources Classic archivées. Le code publié au tag v1.3.0 ne suffit pas à reconstruire les livrables D044. Les deux [pistes du titre](HANDOVER.md#musique) sont dans Git. Le pack audio complet et les textures HD restent séparés.

[Contrôles de migration](docs/verification.md) · [Feuille de route](ROADMAP.md) · [Mentions](NOTICE.md)
