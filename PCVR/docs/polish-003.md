# POLISH-003 · Interfaces PCVR

Branche locale `feature/ui-polish`, base `5a3b8bc`. Le testeur confirme POLISH-001 et POLISH-002 sur Quest 3S en PCVR. POLISH-003-001 est validé physiquement sur Quest 3S en PCVR le 26 décembre 2026. Aucun port autonome ni changement du Manager.

## Essai

Depuis le dépôt unifié, avec SteamVR actif et le casque relié au PC, lancer

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File ".\PCVR\tools\Start-FullPolish.ps1" -FullUI 1 -OptionsPolish 1 -DialogueFix 1
```

Le script retrouve les données locales du Manager et le chargeur OpenXR. Pour une configuration manuelle, ajouter `-GameDirectory "…"`, `-OpenXrLoader "…\openxr_loader.dll"` ou `-HdPack "…"` (racine contenant retexture). Sans pack fourni, les textures restent originales. Le profil de jeu isolé `PCVR/build-vr-tests/POLISH-003-profiles/play` est réutilisé à chaque lancement. Choisir un autre nom avec `-TestProfile`. Les sauvegardes du Manager restent séparées.

Les six options du script prennent 1 ou 0. Polish, MenuPolish et BackFix conservent les trois commutateurs historiques. FullUI sélectionne SDW_VR_UI_POLISH_FULL, OptionsPolish sélectionne SDW_VR_OPTIONS_POLISH, DialogueFix sélectionne SDW_VR_DIALOGUE_PANEL_FIX. La nouvelle arborescence emploie la carte Segoe UI même si FullUI vaut 0. Pour retrouver les anciennes pages de pause, mettre FullUI et OptionsPolish à 0. Les traductions et la sécurité des confirmations sont partagées.

## Réglages

- Graphismes — Originales par défaut ou HD, 50 à 100 % par 5 (75 % initialement). Relance proposée si le lanceur autorise la reprise. Miroir désactivé par défaut, de 320 × 180 à 1280 × 720, quatre tailles. Aucun MSAA PCVR exposé.
- Audio — musique, voix et effets sur 255 (192, 255, 255). Aperçu immédiat, B annule. Le champ de bande-son est réservé à l'originale. Le remaster ne dispose ni du lecteur ni des ressources nécessaires.
- Confort — marche active, 8 mm (0–25), rotation fluide 100 degrés/s (30–240), accélération 360 degrés/s² (60–900) ou crans de 15 à 60 degrés (30). Corps par défaut ou tête. Recentrage en pause.
- Commandes — inversion désactivée, zone morte 15 % (0–40), guide Touch Plus déroulant.
- Interface et cinéma — taille des panneaux 80–120 %, recul 145–225 cm, hauteur ±25 cm. TV 75–125 %, recul 150–250 cm, hauteur ±30 cm. Valeurs initiales 100 %, 175 et 180 cm, hauteurs nulles. Couche OpenXR 4/3 en espace vue. Bandes CRT optionnelles désactivées initialement. Gadgets 100–200 % (150), mouton 15–100 % (50).
- Langues — inventaire dynamique des textes et voix, suivi du texte ou voix séparée. Changement de texte au chargement, voix au prochain extrait. Sous-titres activés par défaut.
- Bonus — Sam neutralisable pour la session, choix du niveau et de l'emplacement avec confirmation. La restauration des réglages ne prépare aucune partie.

A ouvre ou valide, gauche/droite modifie, B annule ou remonte. Les sept remises à zéro et la remise à zéro globale demandent confirmation. Les valeurs supplémentaires sont bornées dans PCPolishV1, à côté de PlayerV1 dans VrOptions.dat. Les canaux historiques utilisent leurs propres clés. Priorité aux valeurs enregistrées sur les valeurs initiales. Le script nettoie les surcharges SDW héritées avant de construire l'environnement enfant.

## Diagnostic des dialogues

Daffy récupère le texte de classe dans objects/daffyscene.cpp. Dialogue_Say synchronise la voix et Dialogue_Show attend LETTERBOX_OPEN dans engine/interface.cpp. ScrollText_Run dans engine/text.cpp sélectionne la page, développe ses jetons, puis soumet un texte 2D selon optionBits.gate. La liste de VR_GetHistoricalUiType dans engine/pause_menu.cpp ne désignait aucun panneau pour ce texte hors film. La présentation native ne transférait donc aucune page aux yeux.

Le code transmet la page déjà chronométrée à VR_QueueSpeech. PresentVR et PrepareVrPausePanel du renderer SDL3 présentent la carte aux deux yeux, hors CRT, hors transition et sans interface prioritaire. La file est vidée après présentation. Les questions de prompt.cpp, Daffy et Porky suivent Ui_DrawTextBox ou Ui_DrawMenuBox. Elles conservent leur Menu_Update et restent indépendantes des sous-titres. La copie en mémoire avant Text_ScrambleGlyphs évite que les variantes de police deviennent des symboles dans Segoe UI. Les réponses et le curseur restent ceux du jeu. Les portes, la carte, les jauges, les viseurs et la roue ne passent pas par la nouvelle mise en page.

## Journal technique

- 23a44c9 — préférences et application aux chemins PCVR.
- 8d3964e — pages temporisées et panneaux de lecture.
- efe892c — catégories, traductions, navigation.
- 0bcbdad — questions interactives et variantes de glyphes.
- 14d245e — sauvegarde, libellés de langue et vérifications du moteur.
- Release x64 SheepD3D.exe, 6 646 272 octets, SHA-256 `E56A0A317E2E2178F2A7AD9E0C94449D4CC699486134D755E3BD0880730D600E`.

Depuis la racine unifiée, exécuter `powershell.exe -NoProfile -ExecutionPolicy Bypass -File ".\PCVR\tools\Test-FullPolish.ps1" -AllLanguages`. Les sept jeux de textes doivent être présents. Les 34 scénarios ont produit chacun deux PNG D3D12 distincts. Le journal local de cette exécution se trouve dans `PCVR/build-vr/polish-tests.log`. Les captures utilisent le plateau comme décor de test, y compris pour les pauses et la carte mémoire. Les trois tests de dialogue, question et lecture injectent des libellés existants dans les fonctions du jeu, sans simuler une conversation complète.

Les processus seed, persist et verify ont relu un ancien PlayerV1, conservé une amplitude de 13 mm, fait passer la taille à 105 %, annulé un réglage audio et exécuté les réinitialisations. Le SHA-256 de Progress.dat avec trois emplacements synthétiques est resté `1A1108FA524EBBA42BDF56F712670212DF046E8D0AE5C9BB3280A762A1B8B3B2`. Essais complémentaires réussis pour le hub, son retour au titre, l’annulation du choix de niveau, la capture par Sam et le panneau d’entrée de niveau. Le test de chargement prévu pour une partie neuve a échoué sur un profil préparé pour un niveau avancé. Sur profil neuf, création, chargement, refus, annulation, écrasement et second chargement ont réussi.

La commande moteur level-pause échoue hors session XR car PauseMenu_VrLevelPanelEnabled exige VR_GameIsActive. Le test isolé de la page, des quatre entrées et du retour B passe. Aucun contournement du garde dans le moteur. Les cadres composites de trophées, des messages historiques et de certaines lectures à choix conservent leurs dessins et glyphes internes. La qualité des symboles de boutons, les textes atypiques, les polices de packs tiers et la couverture de toutes les interactions ne sont pas garanties par les captures.

## POLISH-003-001 · clôture physique du 26 décembre 2026

Le testeur confirme intégralement les paramètres, menus, panneaux, dialogues et tests de non-régression sur Meta Quest 3S en PCVR. Ce retour complète les essais hôte consignés plus haut, notamment pour la pause en niveau et les conversations en situation. Les trois étapes POLISH-001 (`1331d8d`), POLISH-002 (`5a3b8bc`) et POLISH-003 sont closes. Aucune conclusion supplémentaire sur Quest autonome.

Le SHA-256 et la taille du fichier Release correspondent au journal du commit `1fd22a18ef1507fa4b82b915f8b0720f4ad6fb16`. Entre `14d245e` et ce commit, seuls les scripts et le journal ont changé. La copie de `SheepD3D.exe` et son fichier `.sha256` sont conservés dans `out/archive/polish-003-validated/`, hors Git. Empreinte relue après copie. Aucun fichier moteur modifié ni recompilé à la clôture.

Le tag local `polish-003-validated` fixe la base de POLISH-004. Le profil de lancement PCVR active par défaut SDW_VR_TITLE_POLISH, SDW_VR_MENU_POLISH, SDW_VR_MENU_BACK_NAVIGATION_FIX, SDW_VR_UI_POLISH_FULL, SDW_VR_OPTIONS_POLISH et SDW_VR_DIALOGUE_PANEL_FIX. Chaque valeur peut être remise à 0. Le lancement direct du binaire sans ce profil conserve son comportement antérieur.

## Protocole physique validé

1. Vérifier le titre puis A/B maintenus, les quatre entrées du hub et du niveau. Refuser un écrasement.
2. Modifier miroir, marche, vitesse, crans, volumes et hauteur de panneau. Vérifier l’annulation, la persistance et le recentrage en pause.
3. Dialoguer avec Daffy et un second personnage. Comparer les sous-titres activés puis désactivés. Vérifier la lisibilité des réponses, la synchronisation et la disparition sans action supplémentaire.
4. Lire un panneau, visiter une porte, afficher la carte et la roue. Regarder puis sauter un film avec et sans balayage, vérifier masques, ratio, voix et retour des commandes.
5. Sauvegarder dans le profil isolé, relancer avec une autre résolution ou qualité de textures. Recharger et contrôler les autres emplacements.
