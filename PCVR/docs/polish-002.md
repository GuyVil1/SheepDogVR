# POLISH-002 — Accueil PCVR

26 décembre 2026 · feature/ui-polish · base 1331d8d. Le testeur confirme la validation visuelle du titre POLISH-001 sur Quest 3S en PCVR.

## Essai Windows x64 Release D3D12

Lancer SteamVR puis exécuter depuis la racine unifiée dans PowerShell.

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File ".\PCVR\tools\Start-MenuPolish.ps1" -Polish 1 -MenuPolish 1 -BackFix 1
```

Le script active SDW_VR_TITLE_POLISH, SDW_VR_MENU_POLISH et SDW_VR_MENU_BACK_NAVIGATION_FIX, respectivement. Chaque option accepte 0. Attention, -BackFix 0 rétablit la sortie directe historique. Profils isolés dans PCVR/build-vr-tests. Données et chargeur facultativement configurables par -GameDirectory et -OpenXrLoader.

Le plateau utilise les libellés existants et des panneaux 3D ancrés à 1,75 m, avec un fondu de 135 ms par page. Segoe UI est fournie par Windows. Les panneaux historiques servent de repli. Aucun changement de la pause en jeu.

SHA-256 de SheepD3D.exe livré
`5DE81FBDD885D7C52BC3B80E7CB9244715D822AE8FCD75A9CB180285B2C444C7`.

## Vérifications techniques

Ajouter -Capture -Page suivi de title, main, slots, load, options, overwrite ou quit. Ces sept vues et les variantes main -BackFix 0 et quit -MenuPolish 0 ont réussi avec le même exécutable final (18 PNG locaux, deux yeux simulés par essai). Le premier contrôle du repli a révélé une coupure de la question, corrigée sur deux lignes puis revérifiée. Les images du titre et de 1331d8d ne diffèrent que dans la zone de l'invite pulsée.

Les tests appellent les gestionnaires du titre, du retour, des emplacements et de la confirmation, y compris le choix Non par défaut, l'accord explicite et l'annulation. Le test des options ouvre Langues et audio puis maintient le retour pour vérifier que la racine reste ouverte. La capture overwrite impose un état visuel sans écriture de partie.

## Protocole en casque

Vérifier la scène animée, les personnages, le confort, la lisibilité et les transitions. Au titre, B puis Non doit rendre le titre. Valider pour ouvrir le menu, maintenir B pour revenir une seule fois. Vérifier les retours des sous-menus, Quitter puis B et Non depuis le menu, puis Oui et la fermeture effective du processus. Vérifier aussi Entrée et Échap et la manette classique. Validation physique complète confirmée sur Quest 3S en PCVR. [Clôture du 26 décembre 2026](polish-003.md).
