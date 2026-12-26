# Passation · SheepDogVR

## POLISH-004-001 · Essai PCVR en attente

Tester la Release ae4519a sur Quest 3S en PCVR, d’abord le générique puis le choix du gameplay. Les WAV sont installés hors Git dans `%LOCALAPPDATA%\SheepDogVR-Audio\Audio`. Ne pas forcer -Remastered pour tester la persistance. [Journal, inventaire et protocole](PCVR/docs/polish-004.md).

## Référence PCVR gelée · polish-005-validated

[POLISH-005-001](PCVR/docs/polish-005.md) validé le 26 décembre 2026 sur Quest 3S en PCVR. Binaire testé au commit 89b44e5, conservé dans out/archive/polish-005-validated/ avec son SHA-256. Gel fonctionnel PCVR hors correctifs de bugs et POLISH-004.

Le profil PCVR laisse le moteur appliquer « Fixe dans l'espace » par défaut et relire TvSpatialV1. Laisser SDW_VR_TV_SPATIAL_ANCHOR et -TvAnchor non définis pour conserver le choix utilisateur. Pour un essai forcé, 0 sélectionne « Suit la tête » et 1 le mode fixe.

## Historique PCVR

Référence précédente conservée sous `polish-003-validated`. Le testeur a validé l’ensemble de POLISH-001 à 003 le 26 décembre 2026 sur Quest 3S en PCVR. Le commit d’essai `1fd22a1` et le [journal](PCVR/docs/polish-003.md) identifient le binaire conservé hors Git dans `out/archive/polish-003-validated/`. Vérifier son SHA-256 avant réemploi. Aucun nouveau build à la clôture.

Le profil PCVR `PCVR/tools/standalone/vr-defaults.txt` active les six options testées. Pour isoler une régression, utiliser les paramètres 0/1 de `PCVR/tools/Start-FullPolish.ps1`. Les éditions déjà installées restent inchangées. Aucun port autonome ni envoi distant.

## Manager 1.1.0

Les versions fonctionnelles de référence restent PCVR v1.1.6-rc.6 et Quest 0.0.8-hd.1. La 1.0.1 du Manager a été validée par l’utilisateur sur les deux éditions. La livraison 1.1.0 conserve les deux paquets et la génération HD.

Consulter le [journal](docs/manager-003.md), le [guide](Manager/README.md) et le [protocole final](docs/manager-test.md). Les sauvegardes exportées, profils locaux, clés et ressources restent privés. Conserver le certificat Android et sa clé hors Git pour les mises à jour. Ne jamais désinstaller automatiquement en cas de signature incompatible.

Après confirmation utilisateur, clore Originale et HD et passer à la communication publique et aux bandes-annonces. Enhanced reste séparé.
