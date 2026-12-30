# Classic · Journal des distributions indépendantes

## Distribution 1.3.0 · 29 et 30 décembre 2026

- Retour utilisateur sur le lot candidat D044, PCVR sur deux PC et autonome sur Quest 3S. Ces essais ne couvrent pas chaque niveau sur les binaires finaux.
- ZIP PCVR remplacé le 30 décembre à la suite d’une [alerte sur le premier téléchargement](security-002.md). Contrôles sur profils jetables du lanceur, de l’import, de l’activation du ZIP avec métadonnées simulées, de la restauration et de la conservation des données de test. Tests moteur du titre, des deux morceaux avec sortie audio factice, des transitions, de la bascule sur les niveaux 1 à 3 et de la capture par Sam. Le testeur a confirmé le téléchargement et l’ouverture du nouveau ZIP sur son deuxième PC.
- Contrôles de distribution, 149 entrées Windows et 18 entrées Android. Deux WAV identiques au manifeste dans chaque paquet. APK code 24 inchangé, signature vérifiée. Après remplacement, les quatre fichiers GitHub ont été retéléchargés et comparés octet par octet. [Empreintes et limites](../HANDOVER.md).

## Journal du 27 décembre 2026

[Installation et packs](classic-install.md) · [Inventaire historique](packs.md)

## Périmètre et provenance

Essai privé sur `feature/classic-finalization` depuis `ae7ec9c`. Catalogue `33f5f7e`, lanceur `c0ec3be`, transfert `0bad94c`, assemblage `6480d6a`. Le premier ZIP Windows contenait des entrées de dossiers refusées par le lecteur de mises à jour. Candidat rejeté. Le correctif `6f28fc5` change l’emballage ZIP, sans recompiler le jeu. Les deux package.json identifient le code d’assemblage 6480d6a. Aucun changement dans les sources des deux moteurs. Le Manager reste suspendu.

Les deux sources conservées ont été comparées aux empreintes archivées avant assemblage. Les signatures Authenticode des outils Python et Roslyn ont été contrôlées.

| Fichier | SHA-256 |
|---|---|
| Source PCVR RC8, SheepDogVR-Windows-x64.zip | `3c9a5cb4e52ef45f587ec1b30c091548ebc9ceaa31cc19e8f4400a8fd226533c` |
| Source Quest polish.3, APK code 17 | `f8dfc69c9273725a5f54b5b281efedc9e61f4c1f482ee18adfbf0582a5f87c45` |
| SheepDogVR-Classic-PCVR-windows-x64.zip · 26 532 195 octets | `3156b7e77be863f6122abefd09e03e8999ee57728606af86e1025fd067711617` |
| SheepDogVR.exe · lanceur v1.1.6-rc.9 | `79c9c6485a22c13a36f03f3f906ee89db51323853221e7dc73de93936fc72e3f` |
| SheepD3D.exe · moteur RC8 | `8191beaeb6b5a0374431211098ee0da18e0b612e50141768970f99edd4ce4a82` |
| SheepDogVR-Classic-Quest-windows-x64.zip · 31 164 703 octets | `460ead0105d244cc484573fea66cde531f624f8293a62aec4b39a852f900b6f6` |
| SheepDogVR-0.0.9-classic.4-arm64.apk · code 18 · 13 074 950 octets | `be3b5174ef15cdc6100e6348f8677337ea31ee3fc2aae27cf964759a7afc569b` |

## Résultats techniques

- Les deux ZIP correspondent aux sommes attendues. Tous les fichiers hors manifeste sont couverts par package.sha256 et leurs empreintes correspondent. Licences incluses. Aucun WAV, pack du jeu, profil ou Manager embarqué. Une somme distribuée avec une archive ne suffit pas à en authentifier l’éditeur.
- Catalogue de packs externes de schéma 2, indépendant du cache HD historique de schéma 1. Douze tests du catalogue réussis, dont entrées incomplètes, corrompues, incompatibles, conflits et paire du titre. Six tests unitaires HD réussis. Les essais utilisent des atlas existants. Une régénération intégrale sur PC vierge reste à vérifier.
- PCVR sur Windows x64, profils isolés. Installation répétée avec espaces et accents, témoin de sauvegarde préservé. Contrôles de versions, formulaire, import, mode local et retour à la version précédente réussis. Le formulaire reconnaît les deux packs privés. Tests hors casque réussis sur titre, hub, niveaux 1 et 2, miroir D3D12, textures originales et HD, langue, options audio, reprise et trois emplacements de sauvegarde.
- Quest 3S sous Android 14. Certificat Android de débogage historique identique, SHA-256 `926ffa3e1356fa3c4b568e5e18cea5d93ef1f81424933b789c06f9e630ba36f7`. Les quatre bibliothèques ARM64 et les deux premiers DEX sont identiques. La comparaison de la sortie dexdump du troisième DEX ne montre que la version et le code modifiés, hors noms de fichiers temporaires.
- Installation ADB réelle avec remplacement sur place du code 17 par le code 18. Empreinte de l’APK installé vérifiée. Le profil, les 563 fichiers d’origine et les 289 atlas HD ont conservé leurs empreintes. Transfert séparé du pack privé de 13 morceaux et du générique, puis seconde synchronisation sans recopie. La copie privée des WAV ne fait pas partie des ZIP. Conserver la signature et l’accès run-as. Ne pas désinstaller ni forcer une rétrogradation.
- Les cinq alertes binaires du contrôle d’index concernent les JPEG de la galerie déjà présents dans ae7ec9c, inchangés et absents des ZIP. Le contrôle générique les signale toujours. Les deux WAV historiques du dépôt privé restent soumis à clarification des droits avant toute ouverture du dépôt.

## Sécurité et décision

Les deux signalements Wacatac sont inactifs. L’analyse complète a été interrompue (événement 1002). Aucune nouvelle analyse demandée conformément à la décision du responsable. Les deux installations rapportées sans nouvelle alerte ne prouvent ni l’innocuité de l’hôte ni un faux positif. Aucune certification antivirus des candidats. SECURITY-001 reste ouvert, sans exclusion, désactivation de protection ou restauration de quarantaine.

## Retour physique reçu · 27 décembre 2026

Le testeur confirme la validation physique des deux éditions actuelles sur Quest 3S, PCVR rc.9 via SteamVR et Quest classic.4 code 18 en autonomie. Le retour est global. Aucun résultat distinct par sous-test n’a été communiqué. Le nouveau parcours d’installation dans le casque fera l’objet d’un essai séparé.

PCVR reste inchangé. Pour Quest, conserver le code 18 comme référence, ne pas effacer l’application et ne pas imposer de retour à un code inférieur.

## Assistant autonome · candidat 0.0.9-classic.5

Le 27 décembre 2026, branche `feature/classic-finalization`, code `0731283`, APK ARM64 code 19 de 13 144 158 octets. SHA-256 `df349123429bcb82f7a7a9ec2c21790edd9a55c30cbd8b3f2d5899fd652ded84`. La seule évolution fonctionnelle porte sur l’installation et la détection des contenus dans le casque. PCVR reste inchangé.

- Préparation hors ligne via [Build-Android.ps1](../Tools/Classic/quest/Build-Android.ps1) avec `-GameDir` pointant sur la copie PAL de référence. L’index de vérification est produit à partir des noms, tailles, empreintes et dimensions. Aucun fichier du jeu ou pack dans l’APK. Les quatre bibliothèques natives ARM64 correspondent octet pour octet à la référence. Vérification du certificat historique, de l’alignement et du contenu de l’archive. Les deux menaces enregistrées sont inactives, antivirus et protection temps réel activés. Aucun nouveau contrôle antivirus lancé. Le verdict sur le Manager reste ouvert.
- Essai automatisé sur Quest 3S Android 14 sous l’identifiant de test isolé `org.sheepdogvr.assistantcheck`. Le premier enregistrement de l’instrumentation n’a pas résolu le nom de classe. Après qualification complète du nom, le résultat Android est PASS (code -1). L’ISO Joliet locale et le dossier extrait à partir de celle-ci produisent tous deux 563 fichiers correspondant à l’index de la copie PC indépendante, soit 438 924 981 octets. Les essais couvrent également 14 WAV privés, 289 atlas, deuxième démarrage sans recopie, suppression des packs de la source, absence de données, ISO invalide, récupération d’une interruption simulée et sauvegarde témoin. Le banc temporaire a ensuite été retiré. Il utilisait un accès local isolé et ne valide pas le sélecteur système.
- Installation réelle par mise à jour 18 → 19, sans désinstallation du jeu. SHA-256 de base.apk confirmé. Les arbres Infogrames, original, hd-v0.1 et Audio ont les mêmes empreintes avant et après. L’unique entrée MAIN/LAUNCHER pointe vers SetupActivity. La commande ADB implicite sans composant n’a pas résolu l’activité. Démarrage explicite réussi en fenêtre et journal `ClassicSetup: Installed PAL: true`. La copie PAL et les deux packs de test sont prêts dans Download/SheepDogVR. Aucun droit de dossier accordé automatiquement.
- Validation physique du code 19 en attente. Ouvrir depuis Sources inconnues, sélectionner SheepDogVR dans Download, valider la demande de lecture, observer la progression et le passage au jeu VR. Vérifier options, sauvegardes, absence de nouvelle demande ou recopie au lancement suivant. En cas de défaut, conserver les données et le code 19, recueillir le journal ClassicSetup et corriger par mise à jour signée de code supérieur. Ne pas forcer de rétrogradation. Voir le [guide autonome](classic-quest.md).

## Quest classic.6 · générique embarqué · 27 décembre 2026

**Retour physique sur classic.5** — Sur le Quest 3S, le joueur a installé le jeu avec uniquement l’APK et l’ISO, puis a pu jouer sans pack. Le générique et Jungle manquaient. L’empreinte de l’APK du casque correspond à classic.5. Son archive ne contient aucun WAV. L’assemblage Classic n’avait repris que les licences et l’index.

**Correction 3c98c13** — L’APK privé 0.0.9-classic.6 (code 20, ARM64) utilise les contrôles de Tools/Opening.ps1 pour inclure exactement les deux pistes dans assets/Audio/Opening. Le moteur consulte d’abord le contenu privé, puis cherche les deux morceaux dans les assets SDL de l’APK. Le logo reste piloté par Music_TitleSeconds. Aucun changement de programme natif, de gain, de boucle ou de temporisation. Les quatre bibliothèques, les licences et classic.tsv ont été comparés à classic.5. Signature Android historique de débogage inchangée. Droits de publication à clarifier.

| Fichier | Octets | SHA-256 |
|---|---:|---|
| SheepDogVR-0.0.9-classic.6-arm64.apk | 34 503 966 | `fa4e092e7e2743d21abc542fee16c5ae4bb1cfede06d382329feb7aa36b60b83` |
| Introduction_generique_trailer.wav | 11 595 544 | `7e17cb831810dd4ee8b4c522444a622124bb4e2f6071b67c562f941271693c69` |
| Jungle_v1_Remastered.wav | 9 763 912 | `0ed0985f0634211c675252dc95eb2fdf8c46c176a30b9f95453a4d15a6b3ae8e` |

### Essais techniques sur Quest 3S

Le profil temporaire org.sheepdogvr.titlecheck possède son propre stockage. Son APK de test inclut les bibliothèques natives et les assets identiques au candidat, avec une sonde supplémentaire. Le candidat de livraison n’embarque pas la sonde. L’APK classic.5 et le profil Infogrames du joueur ont conservé leurs empreintes. Le banc et les copies de transit ont été retirés.

1. L’importateur de production a extrait et vérifié les 563 fichiers de l’ISO PAL, sans dossier audio fourni. Le test intégré du moteur polish-original a réussi sur le titre, le hub et le niveau, avec intro=1, jungle=1, complete=0.
2. La sonde a exécuté le code de vr_music.inl avec SDL Android sur le casque, en faisant avancer le mélangeur hors temps réel. Lecture effective depuis assets://Audio/Opening des 2 898 875 trames du générique et 2 440 967 trames de Jungle. Horloge à 8,970 s pour 395 577 trames de sortie, fondu automatique sur 35 280 trames, signal non nul des deux pistes. En sortie du titre, clip 115 sur original et échantillons de référence restitués à l’identique.
3. Avec le pack privé, l’importateur a activé 14 WAV, générique compris. La sonde a constaté complete=1, sélection de Trip pour le clip 115 puis retour à original. Une boîte de dialogue système empêchait de relancer l’activité VR pour le test de menu avec pack. Le test du mélangeur en instrumentation a réussi. Le menu avec pack, l’écoute réelle, le rendu du logo et la mise à jour utilisateur 19 → 20 restent à confirmer.

**Essai physique** — Installer le code 20 par-dessus le code 19 sans désinstaller. Conserver l’ISO et laisser le dossier audio externe absent pour le premier essai. Laisser le titre jouer sans intervention environ 65 secondes, contrôler le logo et l’enchaînement vers Jungle, puis ouvrir une partie et vérifier les musiques originales et la progression. Ajouter ensuite le pack complet et relancer pour contrôler le sélecteur. En cas de défaut, conserver les données et le journal POLISH-004. Ne pas imposer de rétrogradation.


## Classic v1.1.6 · 27 décembre 2026 · Mises à jour

**Point de départ** · RC9 ne renseignait pas le dépôt de recherche. Le dernier tag quest-0.0.9-classic.6 ne suivait pas le format vX.Y.Z du lanceur. Le nom de ZIP attendu désignait RC8, tandis que RC9 utilisait un autre nom. La stable associe désormais le tag et le nom attendus au lanceur indépendant. Le Manager reste suspendu. [Parcours et limites](classic-updates.md).

| Artefact | Source | Octets | SHA-256 |
|---|---|---:|---|
| SheepDogVR-Windows-x64.zip | 1041093 | 46470674 | 020c6e41226456e510cc4b6fee20cff6e748765df73f95afd873ed9cc37d2d96 |
| SheepDogVR-0.0.9-classic.7-code21-arm64.apk | 9271ae8 | 34528506 | 4bb0771fb25e47c35df57dcd8cc9db0ed66246c452a4b8cc7da051be7084d660 |

- Windows x64, profil jetable. Test-PCVR et StandaloneChecks --upgrade ont vérifié le paquet, les versions, le transfert tronqué, corrompu ou hors ligne simulé, l’activation réelle depuis une extraction RC9, le retour arrière et la réactivation. Le test utilise le nouveau code avec des métadonnées locales. Il ne valide pas l’ancien onglet en ligne. Sur le runtime mis à jour, les tests automatisés D3D12 hors casque ont réussi, dont menus, sauvegardes, langues, audio, modes original et HD, hub et reprise après capture.
- Quest 3S, Android 14. Certificat SHA-256 926ffa3e1356fa3c4b568e5e18cea5d93ef1f81424933b789c06f9e630ba36f7 conservé. APK de diffusion contrôlé sans le déployer sur le profil du joueur. Deux variantes de test sous org.sheepdogvr.updatecheck avec les mêmes bibliothèques et ressources embarquées, code de contrôle présent dès le code 20. Import des 563 fichiers depuis ISO, puis remplacement ADB réel 20 → 21 sur ce profil. Les empreintes et les témoins de progression, paramètres, HD et audio sont restés identiques. Test UpdateCheck sur appareil avec réponses ou erreurs injectées pour version disponible, à jour, brouillon, préversion, redirection, panne réseau, interruption, altération, annulation et espace insuffisant. Le vérificateur de production a refusé un vrai APK signé avec un autre certificat avant toute tentative d’installation. Le profil temporaire a été retiré.
- Le système Quest signalait une boîte de dialogue bloquant le lancement VR. Pas de retour du moteur après la mise à jour de test. Aucune confirmation forcée. À vérifier physiquement sur la version diffusée, avec une future mise à jour publique et confirmation système, puis en rechargeant une partie et en contrôlant les packs, le générique et Jungle sur les deux éditions.
