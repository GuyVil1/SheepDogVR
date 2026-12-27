# SheepDogVR · éditions indépendantes

## Distribution stable · Manager 1.1.1

Le canal stable `manager-v1.1.1` réunit le Manager 1.1.1, PCVR v1.1.6-rc.8 et Quest 0.0.9-polish.3. Les paquets reprennent à l’identique la candidate avec générique et Jungle. Les autres pistes restent facultatives et ne sont pas incluses. [Installation](README.fr.md) · [Notes](Manager/Release.md)

## Quest · QUEST-009-002 validé sur Meta Quest 3S en autonomie

La référence autonome locale est `quest-009-polish-validated` (APK ARM64 `0.0.9-polish.2`, moteur `043d8b9`). Le joueur confirme la bonne configuration des options et le fonctionnement des fonctionnalités testées. La musique additionnelle reste facultative et locale en attendant la clarification des droits.

[Journal et archive](Quest/docs/quest-009.md)

## PCVR · POLISH-004 validé sur Quest 3S en PCVR

Le 26 décembre 2026, le testeur confirme le changement de bande-son en temps réel, y compris en jeu. Référence locale `polish-004-validated`, binaire ae4519a et lanceur 3b2fd28. Gel fonctionnel PCVR rétabli hors correctifs. [Journal et archive](PCVR/docs/polish-004.md).

## PCVR · Référence gelée

Le 26 décembre 2026, le testeur confirme la validation intégrale de POLISH-005-001 sur Quest 3S en PCVR. Il a éprouvé les options, l'ancrage spatial et plusieurs niveaux sans constater de régression. La télévision est fixe par défaut. Le choix « Suit la tête » reste mémorisé. Gel fonctionnel PCVR hors correctifs de bugs. [Journal](PCVR/docs/polish-005.md).

La référence Windows publiée reste v1.1.6-rc.6. La base PCVR de POLISH-004 était le tag annoté `polish-005-validated`. Le 26 décembre 2026, le testeur a confirmé sur Quest 3S en PCVR les trois étapes de finition, y compris les paramètres, les menus, les panneaux, les dialogues et les contrôles de non-régression. [Journal et archive](PCVR/docs/polish-003.md). La référence autonome précédente était quest-008-hd-validated, APK 0.0.8-hd.1. Les deux arbres src restent indépendants. Les chemins CMake sont relatifs à la racine de chaque édition. Les outils communs orchestrent les builds et les manifestes.

[Compilation et mises à jour](docs/build.md) · [Contrôles de migration](docs/verification.md) · [Manager Windows 1.1.0](Manager/README.md)

Les installations des deux éditions par le Manager 1.0.1 ont été validées par l’utilisateur. Le Manager 1.1.0 finalise le stockage et la maintenance. La clôture des éditions Originale et HD attend le [dernier essai utilisateur](docs/manager-test.md). Le [journal](docs/manager-003.md) distingue les contrôles hôte et ADB des essais en casque. Enhanced restera un projet indépendant.
