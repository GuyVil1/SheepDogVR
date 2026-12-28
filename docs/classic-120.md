# Classic v1.2.0 · 28 décembre 2026

[Release et empreintes](https://github.com/GuyVil1/SheepDogVR/releases/tag/v1.2.0) · [Guide](classic-toon.md) · [Mises à jour](classic-updates.md)

## Périmètre et provenance

- Base de capture bfa8dd4. Correctif 30f11f2 et sources natives c5425d6. Le script d’assemblage Android conserve --offline dans un tableau pour Windows PowerShell 5.1. Le tag inclut cette correction de script et le présent journal.
- Retour physique du joueur en PCVR sur HubFix avec -CameraOnly, binaire b5572d3bf47f43f0a5960871cee235087fe417a700d5c5b626ae19d3b01d71a5. Position dans le hub, sol et reflet validés. Les deux éditions sélectionnent le squelette direct avant de mettre à jour le cou et la hauteur des yeux. Le miroir continue de dessiner la géométrie inversée. Aucune couche translucide ajoutée.
- Les nouveaux binaires n’ont pas reçu de validation physique. Le responsable confirme l’autorisation des deux WAV de présentation dans les builds. Les morceaux, leurs crédits et les notices sont conservés. Le pack complet reste séparé.
- PCVR Windows x64 Release SteamVR, D3D12. Quest 3 / 3S ARM64 Release Vulkan, org.sheepdogvr.original, 1.2.0-classic.9 code 23. Même certificat de développement historique que sur le casque, SHA-256 926ffa3e1356fa3c4b568e5e18cea5d93ef1f81424933b789c06f9e630ba36f7. APK non débogable. Installation par-dessus la version existante uniquement.

## Tests automatisés

Les sept scénarios de Test-Capture et Test-CaptureQuest réussissent sur le moteur Windows livré et sur Quest 3S Android 14 API 34 avec org.sheepdogvr.tooncheck. Les bibliothèques et assets de cette variante sont identiques à ceux de la Release. Le paquet, le manifeste et la configuration Java diffèrent.

| Scène | Caméra | Empreintes pixels PC G / D | Quest G / D |
|---|---|---|---|
| Hub | Toon | 4718fefc / 55428b79 | f56da36b / 02ea1d68 |
| Hub | Classique | 6a70b823 / 68a7eae4 | 83676f62 / eb1b8678 |
| Niveau 1 | Toon | 01fc4e69 / 671d619d | f734c969 / 7b54b4d8 |
| Niveau 1 | Classique | 198f1eb2 / bee4ca74 | 3a122e05 / 6c83b4f7 |

- Yeux simulés, 121 triangles de tête identifiés. Au hub, Y du cou à −105,15 avant et après ajout des 952 triangles réfléchis. Même point de vue Toon sur les deux moteurs. Paramètres rechargés en Classique à 25 mm puis Toon. Création de trois slots jetables et enchaînement hub, niveau 1, hub, niveau 2, hub, titre.
- Exactement deux WAV vérifiés contre Tools/opening.json. Sans pack, le mixeur lit le générique à 8,97104 s sur PC et 8,97113 s sur Quest, puis Jungle après déclenchement de fin de présentation, puis revient aux originaux. Ce test ne couvre pas l’écoute complète.
- PCVR, démarrage SteamVR dans le hub, 227 maillages chargés, profil Oculus accepté, session sans focus. Les deux profils Meta suggérés renvoient −22 sur SteamVR. Pause hub et retour au titre réussis en lançant réellement la scène −3. Le premier essai depuis le titre ne remplissait pas cette condition. Le test level-pause hors session XR échoue également sur v1.1.7, limitation [déjà documentée](../PCVR/docs/polish-003.md). Tester en immersion sans contourner le contrôle VR_GameIsActive.
- Quest, essai OpenXR isolé avec les deux Touch Plus actifs et focus, deux vues, entrée A simulée. Mesures courtes de 69,35 puis 71,96 images/s au titre. Pas de conclusion sur la cadence en jeu.
- Lanceur Windows testé sur copie de v1.1.6 avec catalogue simulé et vrai ZIP, dont interruption, altération, installation, retour et réactivation. Sur Quest 3S, mise à niveau ADB de la variante isolée 22 vers 23, 10 fichiers de profil et 563 données PAL identiques par SHA-256, puis réouverture du hub Toon. La variante de test a été retirée. L’application personnelle est restée en code 20.
- À confirmer en casque sur les binaires finaux, suivi et recentrage, confort, pause et commandes physiques, dialogues, parties existantes et transitions. Le téléchargement anonyme et l’installation depuis les applications restent à vérifier après ouverture du dépôt. Les clients ne contiennent aucun identifiant.

## SHA-256

- catalog.json · 841 octets · a30c6fe26ea890115b2ae828fb46f2152b51d041b1055250e3126c1e2fe9fefb
- SHA256SUMS.txt · 282 octets · 5c3c260b2ecb05ae189b55a753723a5f083e5c2b61c56724beb9025e4a622fc7
- SheepDogVR-1.2.0-classic.9-code23-arm64.apk · 30070403 octets · 055ef93fdd15083403477d292812893bbb04ab059d84a65af5c93e347a7cc19d
- SheepDogVR-Windows-x64.zip · 46475622 octets · c7bc10bdf40b41d07ea1e4809b9cec627bb1f04cadee866c672367844b285786
