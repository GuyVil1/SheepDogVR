# SheepDogVR · Architecture des packs

Décision du 27 décembre 2026 · [État du projet](../PROJECT.md) · [Passation](../HANDOVER.md) · [Sécurité](security-002.md)

**Référence définitive Classic.** Le [guide autonome](classic-quest.md) décrit le contrat actuel. PCVR conserve son lanceur. Quest est livré sous forme d’un APK qui lit Download/SheepDogVR/game et packs sur autorisation du joueur. Schéma 2 commun, génération HD uniquement sur PC, sélection des modes dans le jeu, emplacements Enhanced réservés. La suite du document conserve l’étude initiale et ses hypothèses, y compris les anciennes procédures de transfert.

Le dossier `packs` devient le point d’entrée des contenus optionnels. Les sauvegardes, préférences, données originales, exécutables et clés restent à l’extérieur. Les installateurs peuvent partager des spécifications, des recettes et des tests. Aucune dépendance à un service commun n’est prévue.

**État de cette intervention.** Inventaire statique du dépôt unifié à `ae7ec9c`. Seule la section 1 décrit le code existant. Les sections suivantes proposent une organisation à valider avant implémentation. Aucun dossier de contenu créé, aucune migration, aucun build ni essai sur appareil. Les [références physiques](../HANDOVER.md#références-de-comparaison) restent inchangées. Le Manager reste en sommeil et Enhanced conserve son propre projet.

## 1. Ce qui existe déjà

| Fonction | PCVR | Quest autonome |
|---|---|---|
| Repérage HD | Le lanceur retrouve un dossier calculé à partir du jeu, du schéma et de la méthode. | L’application ouvre une seule racine privée fixe. |
| Textures | Originales ou HD, méthode choisie côté lanceur. | Originales ou HD, une version HD déployée à la fois. |
| Audio | Deux répertoires à noms fixes et des pistes de titre intégrées dans la livraison historique. | Même lecteur, fichiers privés et ressources intégrées à l’APK historique. |
| Choix dans le jeu | Musique à chaud, textures au prochain démarrage. | Mêmes principes, avec préférences propres à Android. |
| Catalogue de packs, sélection par identifiant, profils de rendu fournis par des packs | Absents du moteur de référence. | Absents du moteur de référence. |

### PCVR · Packs de textures

Le [lanceur indépendant](../PCVR/tools/standalone/SheepDogVR.cs) propose « Packs locaux », « Préparer le pack… » et les choix Selon les Options VR, Originales ou Upscalées. [LocalGame.cs](../PCVR/tools/standalone/LocalGame.cs) sépare `packs`, `save-data`, `logs` et `launcher.json` sous `%LOCALAPPDATA%\SheepDogVR\windows-test`. La méthode choisie est mémorisée dans `TexturePackMethod`.

```text
packs/
  upscale-v1-<méthode_de_dossier>-<source_key>/
    pack.json
    retexture/<scène>/page_NN.png
```

| Méthode du manifeste | Nom dans le chemin | Usage |
|---|---|---|
| `anime-hdv01-x4` | `anime-hdv01-x4` | Génération locale Anime ×4 avec GPU Vulkan |
| `reference-hdv01` | `reference-hdv01` | Import d’un HD-v0.1 existant, empreinte vérifiée pour chaque atlas |
| `local-cpu-x4` | `cpu` | Aperçu interpolé ×4, distinct de la restauration Anime |

- `SourceKey` calcule une empreinte sur les noms et SHA-256 des 46 fichiers DAV/WAR de 23 scènes. [upscale.py](../PCVR/tools/standalone/upscale.py) reprend cet ordre, contrôle les sources et écrit le manifeste de schéma 1 dans un dossier temporaire avant activation. La [recette HD-v0.1](../PCVR/tools/standalone/hd-v01-recipe.json) décrit 289 atlas. Les [outils de production HD](../Tools/HD/README.md) sont distincts du générateur du lanceur.
- `PackFor` construit un chemin connu. `PackReady` vérifie le répertoire `retexture`, le schéma, la méthode et la clé source, avec une exception pour les anciens aperçus CPU sans clé. Ce contrôle rapide ne vérifie pas chaque PNG. Il n’existe pas de découverte générale des dossiers tiers.
- `GameStart` nettoie les variables `SDW_*` héritées puis fournit `SDW_VR_HD_PACK_DIR` si le pack est prêt. `SDW_VR_INITIAL_TEXTURE_QUALITY` peut enregistrer 0 ou 1 dans les préférences. Si le joueur force « Upscalées » sans pack prêt, le lanceur refuse de démarrer. Avec le choix des options VR, le moteur sait revenir aux originales.
- L’ancien [Manager](../Manager/Engine.cs) permettait aussi un cache HD déplacé, des contrôles complets et une [reprise de génération](../Manager/resume.py). Ces emplacements personnalisés sont à reconnaître sans exécuter le Manager. La reprise n’est pas à présumer dans les deux installateurs indépendants.

### Quest · Stockage et transfert

Dans [platform_sdl.cpp](../Quest/src/platform/platform_sdl.cpp), `files/` désigne le stockage interne de `org.sheepdogvr.original`. Le jeu d’origine est dans `files/original/`. Le profil VR configure les racines `files/hd-v0.1/` et `files/Audio/`. Les options et parties restent gérées par [save_store.c](../Quest/src/platform/save_store.c).

- [Transfer-HD.ps1](../Quest/tools/quest-008/Transfer-HD.ps1) accepte le candidat HD de référence avec manifeste approuvé, ou un pack Anime généré et sa recette. Il contrôle les 289 chemins et SHA-256 sur PC et sur casque, reconnaît un transfert identique et vérifie une zone temporaire avant bascule. Seule l’arborescence des atlas est nécessaire au moteur. Un dossier communautaire arbitraire ou un aperçu CPU ne satisfait pas ce contrat.
- [Transfer-Audio.ps1](../Quest/tools/quest-009/Transfer-Audio.ps1) connaît 14 noms, ignore les fichiers absents, compare les SHA-256, conserve un fichier identique et refuse d’écraser une version différente. Il ne valide pas à lui seul la complétude musicale.
- Ces outils utilisent ADB et `run-as`. Ils nécessitent un APK qui l’autorise, comme indiqué dans le [journal Quest](../Quest/docs/quest-009.md). Cette voie de développement n’est pas acquise pour une future distribution de production. Aucun accès général au stockage privé depuis l’explorateur Windows ne doit être supposé.

### Comportement commun des moteurs

**Textures.** Au démarrage, [options.c PCVR](../PCVR/src/platform/options.c) et [options.c Quest](../Quest/src/platform/options.c) vérifient la présence du répertoire `retexture`. `PolyBatcher_LoadFittingPng` recherche les pages de la scène et vérifie le facteur entier d’échelle. Une page manquante ou incompatible laisse la page d’origine. Ce repli local peut produire un rendu partiellement HD. Voir [PCVR](../PCVR/src/engine/polybatcher.cpp) et [Quest](../Quest/src/engine/polybatcher.cpp).

**Musique.** Les lecteurs [PCVR](../PCVR/src/platform/vr_music.inl) et [Quest](../Quest/src/platform/vr_music.inl) sont identiques dans la révision inspectée. Ils sondent les noms prévus au plus une fois toutes les deux secondes pendant leur utilisation. Ils attendent du WAV RIFF PCM stéréo 16 bits à 44,1 ou 48 kHz. Les réglages de gain et de coupe des versions connues dépendent de la longueur des pistes.

| Contenu | Règle actuelle |
|---|---|
| 13 morceaux du jeu | Table `masters`, indices de banque `MusicVoice.BSV` 104 à 116. Jungle compte parmi les 13. Le sélecteur remasterisé exige les 13 pistes valides. Une piste absente ou invalide rend la sélection complète indisponible. |
| Générique | `Opening/Introduction_generique_trailer.wav` est une introduction distincte, hors des 13. Son absence n’invalide pas le pack musical. |
| Jungle | Recherche de `Opening/Jungle_v1_Remastered.wav`, puis de la même piste dans `Remastered/`. Les douze autres morceaux sont attendus dans `Remastered/`. |
| Écran titre | Le générique et Jungle sont gérés séparément du choix musical en jeu. Les versions historiques RC8 et polish.3 peuvent fournir ces deux WAV si les fichiers locaux manquent. Sans fichier utilisable, le lecteur dispose de la musique historique. |

Sur PC, `SDW_VR_AUDIO_DIR` désigne le dossier parent de `Opening` et `Remastered`. Par défaut, le lecteur utilise `%LOCALAPPDATA%\SheepDogVR-Audio\Audio`. Sur Quest, la racine est `files/Audio`. Les derniers recours du titre sont `runtime/Audio/Opening` sur PC et `assets://Audio/Opening` dans l’APK. Ces chemins décrivent une livraison privée passée, sans préjuger des droits de diffusion.

**Préférences.** Les menus [PCVR](../PCVR/src/engine/vr_settings.inl) et [Quest](../Quest/src/engine/vr_settings.inl) séparent déjà les textures et la musique. Dans `VrOptions`, `PlayerV1` sur PC et `PlayerQ007` sur Quest conservent notamment le choix HD. `PCPolishV1` contient `VX_MUSIC`. Les textures changent après relance. La musique peut changer au titre et en pause sans redémarrage. Une surcharge `SDW_VR_REMASTERED_AUDIO=0/1` verrouille ce choix. Le [script de test PCVR](../PCVR/tools/Start-FullPolish.ps1) laisse cette surcharge absente par défaut. `SDW_VR_TITLE_OPENING` contrôle la présentation musicale du titre.

**Enhanced.** Le projet séparé a expérimenté la substitution d’atlas, la végétation 3D et un modèle de plateau privé. Des paramètres de pilote comme `SDW_ENHANCED_VARIANT`, `SDW_MEADOW` et `SDW_AGORA_MODEL` pilotent des fonctions propres à ces builds. Copier des ressources ne donne pas ces capacités aux moteurs validés. Aucune compatibilité automatique avec Quest n’est établie.

## 2. Architecture proposée

### Une racine par installation

Les deux installateurs reconnaîtraient la même structure logique, chacun dans son propre espace. Sur PC, réutiliser par défaut le dossier `packs` du profil existant et permettre de désigner une racine locale. Sur Quest, viser `files/packs/` dans le stockage privé de l’application. Le PC de préparation peut conserver les contenus à transférer. Le casque doit fonctionner seul après installation.

```text
packs/
  audio/<id>/<version>/pack.json
  audio/<id>/<version>/Remastered/…
  textures/<id>/<version>/pack.json
  textures/<id>/<version>/retexture/<scène>/page_NN.png
  enhanced/<id>/<version>/pack.json
  enhanced/<id>/<version>/resources/…
```

Cette arborescence est illustrative. Les dossiers HD de schéma 1 déjà à la racine restent lisibles. Un pack communautaire utilise la catégorie de son contenu, avec son propre identifiant et son auteur. Il n’obtient aucun privilège particulier.

Pour les versions actuelles, conserver les emplacements historiques comme sources reconnues. Aucun déplacement silencieux, renommage ou effacement. Traiter un ancien dossier compatible comme une entrée du catalogue local sans réécrire son manifeste. Ne pas dupliquer les 289 atlas pour les rendre visibles. Tant qu’un moteur ne sait pas résoudre un nouvel emplacement, le simple dépôt dans cette arborescence n’a aucun effet.

### Manifeste et découverte

Proposition de schéma 2 pour les nouveaux `pack.json`. Le schéma 1 HD conserve sa signification. L’identifiant stable, la version et le type distinguent deux contenus qui auraient le même nom affiché.

| Champs proposés | Rôle |
|---|---|
| `schema`, `id`, `version`, `type`, `name`, `author` | Décrire un pack audio, textures ou Enhanced. |
| `platforms`, `requires`, `source_key` | Limiter les éditions, capacités et versions compatibles. Utiliser la clé du jeu pour les ressources qui dépendent de ses archives. |
| `files` | Associer chaque rôle ou identifiant de piste à un chemin relatif exact, une taille et un SHA-256. Un même fichier peut servir au titre et en jeu. |
| `method`, `recipe`, `origin`, `license` | Tracer fabrication, provenance et conditions déclarées. Une mention de licence ne suffit pas à autoriser la redistribution. |

1. À l’installation, au démarrage et sur demande, repérer les manifestes et les emplacements historiques. Conserver un index local reconstruisible, séparé des contenus. Éviter de parcourir ou hacher les ressources à chaque image.
2. Contrôler le schéma, la plateforme, la source, les rôles obligatoires, les formats, les limites de taille, la casse et les empreintes. Refuser les chemins absolus, les sorties de dossier, les liens redirigés et les doublons ambigus. Accepter uniquement des données dans les formats autorisés. Aucun script, exécutable, bibliothèque ou shader fourni par un pack.
3. Afficher l’état et le motif éventuel : disponible, actif, incomplet, incompatible ou conflit. Deux exemplaires de même identifiant et même version avec des empreintes différentes restent en conflit. La détection n’active pas automatiquement un nouveau contenu tiers.
4. Installer une mise à jour dans une zone temporaire de la même édition. Vérifier intégralement avant bascule, conserver la dernière version valide en cas d’échec et ne pas réutiliser une installation interrompue. La suppression d’un pack ne touche jamais aux parties ni à l’autre édition.

### Trois choix indépendants

| Axe | Choix envisagé | Repli sans extension valide | Quand appliquer |
|---|---|---|---|
| Textures | Originales ou un pack compatible | Pages originales du jeu | Au démarrage, conformément au moteur actuel |
| Bande-son | Originale ou un pack complet | Musique historique du jeu | À chaud, en conservant le mixage et les dialogues |
| Rendu | Référence ou profil Enhanced pris en charge | Rendu VR validé de l’édition | Au démarrage dans un premier temps |

Mémoriser par profil et par édition le choix demandé et afficher le choix effectivement actif. Une seule sélection par axe dans la première version. L’absence d’un pack n’efface pas la préférence. Un profil Enhanced incompatible avec les textures demandées revient au rendu de référence, sans modifier la musique ni imposer un autre pack HD. Distinguer ce choix artistique des modes techniques de secours, de la résolution et du MSAA.

Le comportement cible doit notamment éliminer le blocage du lanceur PCVR lorsqu’un pack explicitement demandé manque. Pour un pack marqué complet dont un fichier obligatoire manque, revenir à la référence pour cet axe et indiquer le motif. Garder le repli par page du moteur comme protection si une texture devient illisible après vérification. Si les données originales obligatoires manquent, indiquer ce qui doit être importé.

**Exemple.** Un joueur utilise Anime ×4, les 13 remix et le rendu de référence. S’il retire le pack musical, les textures restent HD. Le jeu reprend sa musique originale. La présentation du titre conserve ses règles propres. Si aucun WAV du titre n’est installé ni autorisé dans le paquet, le titre utilise les ressources d’origine.

### Droits et génération locale

- Distribuer séparément les outils et recettes autorisés. Générer localement les textures à partir de la copie PC PAL du joueur, vérifier la clé source et réutiliser le résultat valide. Le futur installateur Quest doit pouvoir le faire sans installer le jeu PCVR.
- Pour les 13 remix, prévoir l’import local de fichiers dont l’utilisateur dispose légitimement. Le moteur actuel ne produit pas de remix à partir de la musique originale. Permettre à Jungle de servir aux deux usages sans duplication. Le générique reste facultatif et hors des 13.
- Aucun WAV privé, atlas dérivé, modèle tiers ou fichier original du jeu dans un paquet public sans autorisation appropriée. Les [deux WAV de la livraison privée](../HANDOVER.md#musique) restent soumis à cette revue. Ne pas déduire un droit de diffusion de la possibilité technique d’importer ou de générer un pack.
- Sur Quest, étudier un import par l’application qui copie et vérifie les contenus dans son espace privé, sans dépendance permanente au PC. Vérifier les contraintes de stockage, de mémoire et de signature. Ne pas modifier le nom de paquet Android ni désinstaller pour contourner un conflit de signature.

## 3. Critères pour une future validation

| Essai à réaliser sur chaque plateforme applicable | Résultat attendu |
|---|---|
| Démarrage hors ligne, données originales seules | Jeu accessible sans Manager ni génération additionnelle obligatoire. |
| Ancien pack HD, pack importé, cache déplacé | Reconnaissance sans régénération ni déplacement. Aucune altération du profil. |
| 13 pistes sans générique, puis générique et Jungle seuls | Sélecteur complet dans le premier cas. Dans le second, titre disponible et musique de jeu originale. |
| Pack absent, corrompu ou incompatible | Motif visible, repli limité à l’axe concerné, préférence conservée. |
| Retrait puis réinstallation, mise à jour interrompue, version concurrente | Aucune perte de parties, aucun mélange de versions, choix déterministe. |
| Quest seul, PCVR seul, deux éditions sur le même PC | Aucune installation croisée obligatoire. Transfert vérifié, jeu autonome sans câble. |
| Ressource Enhanced sur un moteur sans capacité correspondante | Rendu de référence conservé. Aucun chargement de code depuis le pack. |

Les contrôles de sécurité et le retour physique PCVR prévus dans [SECURITY-002](security-002.md) restent en attente. Cette proposition ne remplace aucune validation physique et n’autorise aucune distribution.
