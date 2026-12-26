# SheepDogVR · éditions indépendantes

## POLISH-004-001 · Essai PCVR en attente

La branche PCVR expérimente une ouverture synchronisée et un pack musical local facultatif. Originale reste la bande-son de jeu par défaut. La référence validée reste polish-005-validated. [Journal, inventaire et protocole](PCVR/docs/polish-004.md).

## PCVR · Référence gelée

Le 26 décembre 2026, le testeur confirme la validation intégrale de POLISH-005-001 sur Quest 3S en PCVR. Il a éprouvé les options, l'ancrage spatial et plusieurs niveaux sans constater de régression. La télévision est fixe par défaut. Le choix « Suit la tête » reste mémorisé. Gel fonctionnel PCVR hors correctifs de bugs et POLISH-004. [Journal](PCVR/docs/polish-005.md).

La référence Windows publiée reste v1.1.6-rc.6. La référence PCVR locale pour POLISH-004 est le tag annoté `polish-005-validated`. Le 26 décembre 2026, le testeur a confirmé sur Quest 3S en PCVR les trois étapes de finition, y compris les paramètres, les menus, les panneaux, les dialogues et les contrôles de non-régression. [Journal et archive](PCVR/docs/polish-003.md). La référence autonome est quest-008-hd-validated, APK 0.0.8-hd.1. Les deux arbres src restent indépendants. Les chemins CMake sont relatifs à la racine de chaque édition. Les outils communs orchestrent les builds et les manifestes.

[Compilation et mises à jour](docs/build.md) · [Contrôles de migration](docs/verification.md) · [Manager Windows 1.1.0](Manager/README.md)

Les installations des deux éditions par le Manager 1.0.1 ont été validées par l’utilisateur. Le Manager 1.1.0 finalise le stockage et la maintenance. La clôture des éditions Originale et HD attend le [dernier essai utilisateur](docs/manager-test.md). Le [journal](docs/manager-003.md) distingue les contrôles hôte et ADB des essais en casque. Enhanced restera un projet indépendant.
