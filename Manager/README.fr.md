# SheepDogVR Manager 1.1.1

> **Archive du guide. Les instructions ci-dessous sont suspendues.** Le Manager 1.1.1 est suspendu. Ne le téléchargez pas et ne le lancez pas. La distribution indépendante reste en attente de vérification. [Suivi](../docs/security-002.md)

[Accueil](../README.fr.md) · [English](README.md) · [PCVR](../PCVR/README.fr.md) · [Quest](../Quest/README.fr.md)

## Installation sous Windows

Prévoyez Windows 64 bits, .NET Framework 4.8, Windows PowerShell 5.1 et un pilote graphique Vulkan à jour. Vous devez posséder un **exemplaire PC PAL extrait** du jeu. Le Manager ne lit pas les ISO.

1. Enregistrez `SheepDogVR-Manager.exe` dans un dossier accessible en écriture. Téléchargez le paquet de votre choix depuis la [même release](https://github.com/GuyVil1/SheepDogVR/releases/tag/manager-v1.1.1). Placez-le à côté du Manager sans le renommer.

   | Édition | Fichier |
   |---|---|
   | PCVR v1.1.6-rc.8 | `SheepDogVR-Windows-x64.zip` (à laisser compressé) |
   | Quest 0.0.9-polish.3 | `SheepDogVR-0.0.9-polish.3-arm64.apk` |

2. Lancez le Manager. Dans **Fichiers et stockage**, utilisez **Modifier** pour choisir où placer PCVR, les originaux importés et le cache HD. Cliquez sur **Importer** et choisissez le dossier parent de `Levels`, `References`, `Musics`, `Voices` et `Bonus`.
3. Pour Quest uniquement, [branchez le casque](../Quest/README.fr.md) puis cliquez sur **Détecter en USB**. Si ADB manque, le Manager peut télécharger les [outils Android](https://developer.android.com/tools/releases/platform-tools) avec votre accord. Si la vérification échoue, installez les outils officiels manuellement.
4. Cliquez sur **Installer** pour l’édition voulue. La première installation génère les textures Anime ×4 localement, même pour Quest seul. En cas d’interruption, relancez avec le même cache pour réutiliser les lots vérifiés. Les textures originales restent sélectionnables dans le jeu.

Tant que le dépôt est privé, connectez-vous à GitHub dans votre navigateur avec un compte autorisé pour récupérer les fichiers. Le Manager accepte les paquets locaux vérifiés même si la recherche en ligne échoue. Une fois installé, le jeu fonctionne hors ligne.

## Préserver vos parties

Fermez le jeu avant toute intervention. Dans **Maintenance**, sauvegardez les trois parties. Gardez le `.dat` et son `.sha256` ensemble et restaurez-les uniquement sur la même édition.

Les mises à jour et les réparations sont indépendantes. Pour PCVR, utilisez **Repérer un PCVR** si nécessaire. **Modifier** permet de déplacer l’installation après vérification de la copie. Si vous utilisez le raccourci Bureau, laissez le Manager à son emplacement.

Sur Quest, les mises à jour exigent la même clé de signature. Ne désinstallez jamais pour contourner un conflit. Vous risqueriez de perdre les sauvegardes et les données importées.

<details>
<summary>Stockage, diagnostic et vérifications</summary>

Le Manager contrôle l’espace libre et accepte les chemins avec espaces et accents. **Ouvrir le dossier du jeu** ouvre la version active. Les copies externes et les anciens dossiers de réparation peuvent subsister. Les préférences, utilitaires et téléchargements restent dans le profil Windows.

Les copies des parties se trouvent dans `%LOCALAPPDATA%\SheepDogVR\Manager\Backups`. La restauration conserve la progression remplacée si elle existe. Sur Quest cette copie de secours reste dans le dossier privé de l’application. **Exporter le diagnostic** produit un résumé sans journaux bruts, chemins locaux ni numéro de série.

Le Manager vérifie les empreintes SHA-256 des paquets. La [release](https://github.com/GuyVil1/SheepDogVR/releases/tag/manager-v1.1.1) fournit aussi `catalog.json` et `SHA256SUMS.txt`. Ces contrôles d’intégrité ne certifient pas l’identité de l’éditeur. Les 289 empreintes de la recette HD-v0.1 doivent correspondre avant installation. Un ancien pack RC6 peut nécessiter un réencodage local.

### Compilation

Depuis la racine, préparez [les deux éditions](../docs/build.md). Les outils HD proviennent du ZIP lors de la compilation du Manager. Un joueur Quest n’a pas à installer PCVR.

~~~powershell
.\Manager\Build.ps1
.\Manager\Audit.ps1
.\Manager\Test.ps1 -GameDirectory $game
.\Manager\Test-Quest.ps1 -Fixture $fixture
~~~

Définissez `$game` avec le dossier du jeu et `$fixture` avec le profil temporaire indiqué par Test.ps1. Le dernier test simule ADB. Test-Drive.ps1 utilise un lecteur logique temporaire. Test-Catalog.ps1 vise les releases publiques. Pour reproduire les tests de mise à jour de la stable, consultez les scripts du tag `manager-v1.1.1`.
</details>
