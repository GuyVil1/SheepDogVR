# POLISH-001 — Titre PCVR

26 décembre 2026 · feature/ui-polish · base f0c9aa8 · Windows x64 Release D3D12.

L'essai remplace uniquement le panneau d'attente du plateau. Le PNG officiel est intégré au binaire VR. Son plan et le texte partagent un ancrage sur le plateau à 1,75 m. Apparition sur 400 ms, pulsation du texte et retrait du logo sur 140 ms au passage au menu. SDW_VR_TITLE_POLISH=1 active l'essai. La valeur 0, l'absence de variable ou un échec du chargement conservent le titre historique.

Depuis la racine du dépôt unifié, avec les données originales configurées et SteamVR prêt, lancer dans PowerShell un profil isolé par essai.

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File ".\PCVR\tools\Start-TitlePolish.ps1" -Polish 1
```

Utiliser -Polish 0 pour comparer. Si nécessaire préciser -GameDirectory et -OpenXrLoader. Ajouter -Capture pour produire deux vues de test sans casque dans PCVR/build-vr-tests.

Compilation Release réussie. SHA-256 de SheepD3D.exe pour cet essai
`E3D3A7CB5ACC18FC01A0BECA0B8AB6C87EABF8A6498A3ECC1539FDEA4E0DC0B1`.

Les deux essais gameplay-gpu avec -Capture ont réussi. Deux vues synthétiques 1280 × 1280 par mode. Contrôle visuel du plateau statique, du logo détouré et du texte, puis du panneau d'origine en mode 0. Captures locales exclues de Git.

Validé physiquement sur Quest 3S en PCVR, clôture consolidée le 26 décembre 2026. [Journal final](polish-003.md). Protocole de référence sur la scène animée après la sélection de langue. Vérifier la lisibilité des deux yeux, le personnage dégagé, les projecteurs et reflets, l'ancrage en bougeant la tête et la pulsation. Appuyer une fois, contrôler la disparition du logo et la navigation normale du menu. Refaire en mode 0 pour comparaison.
