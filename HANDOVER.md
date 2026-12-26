# Passation

Commencer par [les contrôles](docs/verification.md) et [les scripts](docs/build.md). Les identifiants dans [versions.json](Tools/versions.json) désignent les références historiques locales. L’historique Git public conserve sa propre lignée. Ne pas pousser les historiques privés ni leurs tags.

Le lanceur Windows reste dans PCVR/tools/standalone. La chaîne Quest construit Hello XR, réutilise son chargeur arm64 puis lance la configuration Gameplay. La licence OpenXR vient de cette même extraction. Les transferts ADB prennent des chemins explicites. Le cache partagé des outils Android doit conserver sa clé de développement locale.

Le [Manager Windows](Manager/README.md) est compilé avec Roslyn et .NET Framework. Le cœur réutilise LocalGame et Releases de la RC6. Les scripts Quest gardent leur mode de référence. Le Manager leur passe le dossier généré et la recette des atlas. Le chemin de réparation ne remplace un dossier privé qu’après vérification de son remplaçant.

Les tests d’installation Windows et de reprise GPU utilisent des données locales exclues. ADB a été simulé pour les contrôles de déploiement. Reprendre par le [protocole physique](docs/manager-test.md). Vérifier séparément la publication des cinq fichiers de release et la signature avant une future mise à jour Android.
