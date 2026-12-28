# SheepDogVR · État du projet

[Présentation FR](README.fr.md) · [English](README.md) · [Décision de distribution](docs/security-002.md) · [Passation](HANDOVER.md)

## Distributions indépendantes · 28 décembre 2026

La [livraison privée Classic](https://github.com/GuyVil1/SheepDogVR/releases/tag/v1.2.0) regroupe PCVR v1.2.0 et Quest classic.9 (code 23). Les [mises à jour](docs/classic-updates.md) se demandent depuis chaque édition. Pendant la phase privée, les téléchargements nécessitent un compte GitHub autorisé et une installation manuelle. Les validations physiques PCVR RC9, Quest code 18 et installation vierge classic.5 avec ISO sont antérieures à ces versions. Voir le [journal](docs/classic-tests.md).

Le joueur confirme sur PCVR que HubFix en mode caméra seule rétablit le sol et le reflet. [Toon](docs/classic-toon.md) est le défaut des nouveaux profils. Le test physique du portage Quest reste à faire.

### Architecture de référence

PCVR conserve son lanceur Windows. [Quest](docs/classic-quest.md) importe depuis Download/SheepDogVR avec un accès Android limité à ce dossier. Le format commun de packs est le schéma 2. La génération HD reste exclusivement sur PC. Enhanced reste séparé. Le Manager 1.1.1 est suspendu et [son incident](docs/security-002.md) reste ouvert.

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

Les moteurs conservent leurs arbres de sources et leurs projets CMake indépendants. Les [outils communs](docs/build.md) gèrent la compilation et les manifestes. Le périmètre Originale et HD reste gelé hors correctifs. Enhanced reste séparé.

Les deux musiques du titre figurent dans les anciens paquets et l’historique privé. Les deux paquets privés v1.2.0 les incluent aussi. Les douze autres pistes du pack facultatif restent hors dépôt. Le responsable a confirmé leur [inclusion dans les builds](HANDOVER.md#musique).

[Contrôles de migration](docs/verification.md) · [Feuille de route](ROADMAP.md) · [Mentions](NOTICE.md)
