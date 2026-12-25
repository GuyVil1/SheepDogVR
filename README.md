# SheepDogVR

SheepDogVR est une adaptation VR pour Windows x64 qui s’appuie sur le projet communautaire [Sheep, Dog ’n’ Wolf: Rewooled](https://github.com/SDW-Community/Sheep-Dog-n-Wolf-Rewooled). Le joueur fournit sa copie PC du jeu et ses fichiers de données.

## Jouer à la préversion

1. Téléchargez le ZIP Windows x64 depuis les Releases GitHub et extrayez-le en entier dans un dossier utilisateur.
2. Ouvrez `SheepDogVR.exe`, puis sélectionnez le dossier de votre jeu qui contient `Levels`.
3. Configurez Quest Link et SteamVR comme indiqué dans le guide. Lancez en **Originales** ou préparez le pack **Anime ×4** pour jouer en **Upscalées**.

Le paquet Windows embarque les outils de génération. Le mode Anime utilise un pilote GPU Vulkan et produit ses atlas localement. Les archives du jeu, les sauvegardes et les textures générées restent sur le PC du joueur.

- [Guide Windows](docs/standalone-windows.md)
- [Compiler le code et préparer un paquet](BUILDING.md)
- [Préversion PCVR v1.1.6-rc.5 / Release notes](docs/release-provenance-v1.1.6-rc.5.md)
- [Provenance du paquet v1.1.6-rc.4](docs/release-provenance-v1.1.6-rc.4.md)
- [Procédure pour publier une version](docs/publication.md)
- [Provenance du paquet v0.3.4](docs/release-provenance-v0.3.4.md)
- [Provenance du paquet v0.3.3](docs/release-provenance-v0.3.3.md)
- [Licences et notices](NOTICE.md)

## Crédits

Merci aux auteurs et contributeurs de Rewooled, ainsi qu’à la communauté pour les essais. Les [crédits amont](res/credits.txt) et la [licence du projet](LICENSE) accompagnent la source. Les composants Anime ont leurs propres [notices et références de provenance](tools/standalone/anime-notices/PROVENANCE.md).
