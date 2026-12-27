# Classic · Journal des candidats indépendants du 27 décembre 2026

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

## Observation physique attendue

PCVR via SteamVR et Quest 3S autonome à tester séparément avec les packs privés. Vérifier générique et Jungle, menus, commandes, bascule musicale en cours de jeu, sauvegarde puis chargement sur un emplacement de test libre, textures HD et originales après relance. Noter la première divergence pour chaque édition. Aucun verdict physique sur ces candidats à ce stade. Attendre les deux retours avant la préparation publique et une autorisation explicite groupée avant toute publication ou tout retrait d’exécutable sur GitHub.
