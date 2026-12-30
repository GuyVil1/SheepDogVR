# Candidate privée · générique et Jungle

> Archive · Le Manager est suspendu. N’exécutez pas ces procédures historiques. [Installation actuelle](../docs/classic-install.md) · [Sécurité](../docs/security-002.md).

Le joueur a validé sur PCVR et Quest la candidate précédente, tag `private-rc-pcvr-1.1.6-rc.7-quest-0.0.9-polish.2`. Cette référence reste intacte. La nouvelle candidate requiert un nouvel essai physique.

## Intégration du 27 décembre 2026

Commit de construction `929b5da`, base `d2cd7ae`. Manager 1.1.1 avec nouveau catalogue local, PCVR v1.1.6-rc.8 et Quest 0.0.9-polish.3 code 17. Les scripts contrôlent les deux fichiers autorisés avec [leurs empreintes](../Tools/opening.json). Les titres restent privés, y compris dans l’historique Git. Les douze autres WAV ne sont pas distribués.

Les moteurs sondent d’abord les emplacements personnels existants. Pour les deux pistes absentes ou illisibles, ils utilisent `runtime/Audio/Opening` à côté du moteur PCVR ou `assets://Audio/Opening` dans l’APK via SDL. Aucun changement de mixage ni d’écriture de profil. La paire suffit pour le titre. Jungle compte aussi parmi les treize musiques de jeu si les douze autres sont disponibles. Sans le pack complet, les niveaux gardent leur bande-son originale.

## Contrôles techniques

- Contrôle des empreintes des WAV dans Git, le ZIP, l’installation PCVR temporaire et l’APK. Seules les deux pistes prévues sont incluses. Le Manager embarque leurs références de paquet, sans troisième copie des pistes.
- Lecture sur hôte via le mixeur SDL avec profil audio vide puis pack complet. Décodage des deux pistes, fondu automatique vers Jungle et retour au jeu avec vérification des treize sélections. Capture PCVR sur installation du Manager avec intro=1, jungle=1 et complete=0.
- Tests du Manager sur profil isolé, installation et réparation PCVR, cache HD conservé, sauvegardes de test et simulation ADB. APK ARM64 signé avec le même certificat que la version 16. Aucun effacement de données ni désinstallation de l’application existante.

## Essai à effectuer

Installer les fichiers d’une seule candidate via son Manager. Laisser le titre jouer 65 secondes, contrôler le départ du logo puis le fondu vers Jungle. Recommencer en validant avant la fin. Entrer dans un niveau, contrôler la musique et la recharge d’une partie. Refaire avec le pack complet et basculer en pause. Un ancien dossier personnel Opening peut masquer l’origine de la piste lue. Utiliser un profil vierge pour isoler le chemin intégré sans effacer de fichiers.

Conserver l’ancienne candidate. Ne jamais forcer un retour à un code de version inférieur sur Android ni désinstaller pour contourner un refus de signature.
