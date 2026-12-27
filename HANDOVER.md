# Passation · SheepDogVR

## Distribution stable · Manager 1.1.1

Le Manager 1.1.1 utilise le tag stable `manager-v1.1.1` et le catalogue embarqué pour les installations locales. Les sources et l’historique contiennent les deux pistes du titre. Avant tout changement de visibilité, confirmer les droits de diffusion de ces pistes et les contenus historiques. Après ouverture, tester `Manager/Test-Catalog.ps1 -Download` et `Manager/Test-Upgrade.ps1 -Online` sur les profils jetables. [Versions et installation](README.fr.md).

## Quest · QUEST-009-002 validé sur Meta Quest 3S en autonomie

Référence locale `quest-009-polish-validated`, moteur `043d8b9`. L’archive hors Git `out/archive/quest-009-polish-validated/` contient `SheepDogVR-Q009.apk` (0.0.9-polish.2, code 16) et son fichier `.sha256`. Vérifier cette empreinte avant réemploi. Les WAV restent locaux en attendant la clarification de leurs droits. Ne pas les inclure dans les livrables.

[Journal et archive](Quest/docs/quest-009.md)

## PCVR · POLISH-004 validé sur Quest 3S en PCVR

Le 26 décembre 2026, le testeur confirme le changement de bande-son en temps réel, y compris en jeu. Référence locale `polish-004-validated`, binaire ae4519a et lanceur 3b2fd28. Gel fonctionnel PCVR rétabli hors correctifs. [Journal et archive](PCVR/docs/polish-004.md).

## Référence PCVR gelée · polish-005-validated

[POLISH-005-001](PCVR/docs/polish-005.md) validé le 26 décembre 2026 sur Quest 3S en PCVR. Binaire testé au commit 89b44e5, conservé dans out/archive/polish-005-validated/ avec son SHA-256. Gel fonctionnel PCVR hors correctifs de bugs.

Le profil PCVR laisse le moteur appliquer « Fixe dans l'espace » par défaut et relire TvSpatialV1. Laisser SDW_VR_TV_SPATIAL_ANCHOR et -TvAnchor non définis pour conserver le choix utilisateur. Pour un essai forcé, 0 sélectionne « Suit la tête » et 1 le mode fixe.

## Historique PCVR

Référence précédente conservée sous `polish-003-validated`. Le testeur a validé l’ensemble de POLISH-001 à 003 le 26 décembre 2026 sur Quest 3S en PCVR. Le commit d’essai `1fd22a1` et le [journal](PCVR/docs/polish-003.md) identifient le binaire conservé hors Git dans `out/archive/polish-003-validated/`. Vérifier son SHA-256 avant réemploi. Aucun nouveau build à la clôture.

Le profil PCVR `PCVR/tools/standalone/vr-defaults.txt` active les six options testées. Pour isoler une régression, utiliser les paramètres 0/1 de `PCVR/tools/Start-FullPolish.ps1`. Les éditions déjà installées restent inchangées. Aucun port autonome ni envoi distant à cette étape PCVR.

## Manager 1.1.0

Les versions de distribution du Manager 1.1.0 restent PCVR v1.1.6-rc.6 et Quest 0.0.8-hd.1. La 1.0.1 du Manager a été validée par l’utilisateur sur les deux éditions. La livraison 1.1.0 conserve les deux paquets et la génération HD.

Consulter le [journal](docs/manager-003.md), le [guide](Manager/README.md) et le [protocole final](docs/manager-test.md). Les sauvegardes exportées, profils locaux, clés et ressources restent privés. Conserver le certificat Android et sa clé hors Git pour les mises à jour. Ne jamais désinstaller automatiquement en cas de signature incompatible.

Après confirmation utilisateur, clore Originale et HD et passer à la communication publique et aux bandes-annonces. Enhanced reste séparé.
