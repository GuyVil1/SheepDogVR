# Passation

Commencer par [les contrôles](docs/verification.md) et [les scripts](docs/build.md). Les identifiants dans [versions.json](Tools/versions.json) désignent les références historiques locales. L’historique Git public conserve sa propre lignée. Ne pas pousser les historiques privés ni leurs tags.

Le lanceur Windows reste dans PCVR/tools/standalone. La chaîne Quest construit Hello XR, réutilise son chargeur arm64 puis lance la configuration Gameplay. La licence OpenXR vient de cette même extraction. Les transferts ADB prennent des chemins explicites. Le cache partagé des outils Android doit conserver sa clé de développement locale.

Pour reprendre le futur Manager, consulter [le plan](Manager/README.md). Le premier test doit utiliser des profils jetables et des sorties distinctes. Aucun changement de sauvegarde ou de signature n’est nécessaire pour lire les manifestes.
