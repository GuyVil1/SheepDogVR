# SheepDogVR Classic · Installation privée

- [Installation PCVR](../PCVR/README.fr.md) avec le ZIP v1.2.0 et son lanceur indépendant. Le Manager reste suspendu.
- [Installation Quest](classic-quest.md) avec classic.9 code 23 et votre ISO ou dossier PC PAL.
- [Mises à jour des deux éditions](classic-updates.md) et solution manuelle pour la livraison privée.

- [English PCVR guide](../PCVR/README.md) · [English Quest guide](../Quest/README.md)

Gardez vos installations et vos profils. Vérifiez le SHA-256 du fichier choisi avant toute installation. En cas d’alerte, arrêtez la procédure.

[Essai de la caméra Toon et retour à Classique](classic-toon.md)

## Packs

Sur PCVR, décompresser dans `%LOCALAPPDATA%\SheepDogVR\windows-test\packs`. Sur Quest, copier les packs dans `Download/SheepDogVR/packs`. L’assistant les importe au prochain lancement. Le casque réutilise ses arbres privés `files/Audio` et `files/hd-v0.1`. Le mode Enhanced est réservé et inactif.

Structure : `packs/<audio|textures|enhanced>/<id>/<version>/pack.json`. ID en minuscules ASCII, chiffres ou tirets. Version numérique sur trois composantes. Les modèles du dossier templates sont indicatifs. Le script New-Pack.ps1 calcule les tailles et empreintes d’un dossier local, sans modifier les contenus ni écraser un manifeste. Pour PCVR ou Quest, l’utiliser sur Windows depuis le dossier du kit PCVR. Le paramètre -Packs permet de désigner le dossier de préparation.

- Exemple audio local : placer les 13 WAV dont les noms sont listés dans `runtime/upscale/tracks.json` sous `audio/remastered/1.0.0/Remastered`. Jungle peut être fourni une seule fois sous Opening. Le générique est facultatif, sous `Opening/Introduction_generique_trailer.wav`. Le couple générique et Jungle seul sous Opening est accepté pour le titre, sans débloquer les 13 titres. WAV PCM stéréo 16 bits, 44,1 ou 48 kHz. Exécuter `.\New-Pack.ps1 -Type audio -Id remastered -Version 1.0.0 -Author 'Auteur' -Origin 'Local' -License 'Privé'`.
- Textures : placer les 289 atlas RGBA ×4 sous `textures/mon-hd/1.0.0/retexture/<scène>/page_NN.png` puis exécuter `.\New-Pack.ps1 -Type textures -Id mon-hd -Version 1.0.0 -Author 'Auteur' -Origin 'Local' -License 'Privé' -GameDir 'D:\Jeux\Sheep'`. Le générateur PCVR existant conserve son format historique.
- Un seul pack compatible par catégorie est choisi automatiquement. Pour en départager plusieurs, copier le modèle selection.json à la racine de packs et préciser les valeurs `id/version`. La valeur `original` désactive la catégorie. Sur PCVR, `legacy` donne priorité au dossier historique. Un pack invalide ou un conflit entraîne le repli de la catégorie. Les données existantes restent séparées.
- Redémarrer pour redétecter les dossiers. Choisir les textures dans les paramètres graphiques et la bande-son dans Audio. La musique peut ensuite changer en temps réel en pause. L’activation des textures demande une relance. Aucun composant propriétaire ne doit être redistribué sans autorisation. Les licences et crédits sont conservés dans licenses.

Voir les [modèles](../Tools/Classic/templates) et le [journal des essais](classic-tests.md).
