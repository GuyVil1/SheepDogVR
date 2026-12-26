# Publier une version de SheepDogVR

Le dépôt de développement et [le dépôt public SheepDogVR](https://github.com/GuyVil1/SheepDogVR) ont des historiques indépendants. La publication ajoute un instantané audité au `main` public. Rewooled reste l’amont de développement.

## Préparer l’instantané

1. Relever le commit fonctionnel local, le tag local, les réglages distribués, le résultat de la validation physique et les SHA-256 du paquet. Vérifier les manifestes, la version embarquée et le commit de chaque composant réutilisé. Garder l’archive validée en lecture seule. Sauvegarder la liste des références locales avec `git for-each-ref --format="%(refname) %(objectname)" refs/heads refs/tags` pour la comparer après l’opération.
2. Cloner le dépôt public dans un dossier de publication séparé. Relever le SHA de son `main`, ses tags et releases, et vérifier que le numéro prévu est disponible. Vérifier le propriétaire du dépôt et le compte authentifié avant toute écriture.
3. Prendre le delta depuis la dernière référence locale publiée jusqu’au tag local à livrer, en listant explicitement les chemins approuvés. Copier les nouveaux fichiers nécessaires, comparer leur contenu avec le tag et relire le diff sur le clone public. Conserver les ajustements publics de portabilité et les mentions Rewooled. Documenter les divergences intentionnelles. Examiner aussi les dépendances épinglées et leurs conditions de redistribution.
4. Auditer l’instantané, le ZIP, les archives imbriquées et les fichiers à joindre. Exclure les données du jeu, textures dérivées, sauvegardes, diagnostics, secrets, chemins personnels et sorties de build. Vérifier la liste de fichiers, les SHA-256 internes et externes, les notices et les crédits. Interrompre la publication si la provenance ou la redistribution d’un composant reste incertaine.
5. Créer un commit sur le `main` public isolé, avec le dernier commit public comme parent. Compiler et tester ce commit en Release dans un environnement séparé. Pour PCVR, contrôler les cibles Windows x64 classique et VR, le lanceur autonome et les réglages du paquet sur un profil de test. Vérifier la version, les cibles et les empreintes des fichiers réellement testés.

## Publier et vérifier

1. Rédiger les notes avec les essais matériels rapportés, les limites, les instructions d’installation et les références locales et publiques. Identifier le ZIP ou l’APK réellement testé et ses composants réutilisés. Placer les noms des fichiers et leurs empreintes à côté du paquet.
2. Créer le tag annoté public dans le clone isolé et vérifier à nouveau que le `main` distant correspond au parent attendu. Pousser uniquement le `main` du clone et ce tag, de façon atomique. Une divergence ou un tag occupé bloque l’opération.
3. Créer une Release brouillon, marquée préversion pour une RC, sur le tag vérifié. Joindre le paquet validé et les manifestes. Comparer les tailles et digests SHA-256 annoncés par GitHub avec les fichiers locaux. Publier le brouillon uniquement après concordance.
4. Retélécharger les assets, recalculer leurs empreintes et vérifier les liens, le tag, le statut de la préversion et les releases précédentes. Comparer les références du dépôt de développement avec le relevé initial.

## Futurs paquets Meta Quest

Utiliser la même procédure avec l’APK réellement testé sur Quest. Documenter alors la version Android, l’ABI ARM64, les versions Vulkan et OpenXR utilisées, les outils de construction Android, l’identité du signataire et les instructions d’installation et de transfert des données. Publier les empreintes des APK et les notices de leurs composants. Les clés privées, fichiers de signature et secrets de publication restent dans l’environnement de construction.
