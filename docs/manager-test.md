# Premier essai du Manager

Utiliser un profil de test. Conserver les sauvegardes existantes. Ne pas désinstaller l’application Android.

1. Démarrer SheepDogVR-Manager.exe sous Windows x64. Vérifier la langue française, passer en anglais puis revenir au français. Vérifier la liste de versions.
2. Importer le dossier du jeu PC PAL extrait. Vérifier que le dossier d’origine reste intact.
3. Tester Quest en premier sans PCVR. Casque en mode développeur, brancher l’USB et confirmer le débogage. Cliquer sur Détecter en USB. Vérifier la version détectée.
4. Lancer Installer / Mettre à jour. Après plusieurs lots GPU, choisir Pause HD et reprendre l’installation. Contrôler les lignes RESUMED dans le journal Anime. Attendre la fin des deux transferts et vérifier la présence de 0.0.8-hd.1.
5. Cliquer sur Jouer. Vérifier les langues, le titre, le suivi des deux yeux, les commandes, les textures originales puis HD, une sauvegarde et le retour au hub. Débrancher l’USB et relancer depuis les sources inconnues.
6. Fermer le jeu puis tester Réparer. Vérifier le rechargement du même profil. En cas d’erreur de signature ou d’espace disponible, arrêter et conserver les données.
7. Installer PCVR. Vérifier la réutilisation du pack, le lancement OpenXR, les textures et la progression. Réparer PCVR et confirmer que la version Quest et les sauvegardes restent intactes.
8. Déconnecter Internet, relancer le Manager et jouer à une édition déjà installée. Noter la version, l’appareil, la scène et la dernière étape réussie en cas d’incident.

## Preuves hôte

Le test de reprise a interrompu le traitement des 1 792 rectangles Anime. Neuf lots GPU complets ont été réutilisés. Les 289 PNG réencodés au niveau de compression 6 correspondent aux 289 SHA-256 de référence. Les tests Windows couvrent également la validation du catalogue, les paquets altérés, le démarrage hors ligne, l’import privé, la réparation PCVR et la conservation d’une sauvegarde témoin.

Le transport ADB simulé utilise les 563 fichiers originaux de la copie d’essai et les 289 atlas. Le test vérifie les commandes d’installation, de lancement et de réparation et le rejet d’un atlas corrompu. Aucune validation physique du Manager, aucune mise à niveau réelle depuis une version antérieure de ce nouveau Manager et aucune validation sur un deuxième GPU à ce stade.
