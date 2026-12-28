# Classic v1.2.0 · Caméra Toon et reflet du hub

PCVR Windows x64 v1.2.0 et Quest 3 / 3S ARM64 1.2.0-classic.9, code 23. Le joueur a validé sur PCVR le correctif HubFix avec -CameraOnly, y compris le sol, la position et le reflet. La caméra ignore les poses inversées de Ralph. Le rendu conserve le sol existant. Les binaires finaux restent à essayer en casque.

## Essai

- PCVR · Décompresser le ZIP dans un nouveau dossier, conserver tous les fichiers ensemble et lancer SheepDogVR.exe. Choisir le jeu existant et utiliser SteamVR comme environnement OpenXR.
- Quest · Installer l’APK signé par-dessus Classic. Conserver les données de l’application. En cas de conflit de certificat, arrêter. Une première installation utilise toujours l’assistant du casque.
- Dans Paramètres → Confort VR → Mode caméra, choisir Toon ou Classique et confirmer. Toon utilise le cou animé de Ralph, y compris les mouvements prononcés de course et de saut. Commencer à l’arrêt. En cas d’inconfort, revenir à Classique, qui conserve son balancement de 0 à 25 mm.
- Vérifier les deux yeux, le suivi naturel en se penchant, le recentrage, la pause, la reprise et le masque du visage dans le hub, au passage de la porte et en revenant du niveau 1. Contrôler aussi les vues externes disponibles, les accessoires et le portage.
- Recharger les deux préférences après fermeture. Écouter le générique et la transition vers Jungle sans pack. Confirmer le retour aux musiques originales en jeu et le fonctionnement d’un pack facultatif existant.
- Le retour à Classique est immédiat dans le même build. Android peut refuser une baisse de version. Garder les données et le certificat. La release v1.1.6 reste inchangée.

## Implementation and checks

The camera follows the final translation of joint 4 on the standard 31-joint Ralph skeleton. A fixed eye-height correction preserves the original rest clearance. Tracking and yaw remain independent. Other rigs, missing poses and scene changes use the existing fallback. The per-scene pose expires on each collection. The optional key ToonCameraV1 overrides the default when present, including an explicit zero. Existing amplitude and graphics records keep their layouts.

Both renderers keep head triangles until the final pass. Only the first-person eyes skip those batches. External views that use the complete geometry retain it. No new reflection pass or Enhanced content is added. Quest uses its existing Vulkan pipelines, stereo MSAA resolve and Android private storage. Its release variant is non-debuggable and retains the historical signing certificate. A debug signing identity remains a distribution limitation. The separate QA build has its own package and profiles.

Use Tools/Classic/Build-Native.ps1 for each edition before packaging. The independent PCVR launcher is built with Tools/Classic/Build.ps1 -Edition PCVR. For Android use Tools/Classic/quest/Build-Android.ps1 -GameDir with the verified PAL directory. The optional -ResolveDependencies switch permits Gradle to populate an empty cache. -CameraCheck builds a private QA variant. Only use Tools/Classic/Test-CaptureQuest.ps1 on that variant with isolated original files. Test-Capture.ps1 checks the PC runtime. All smoke tests use disposable profiles.

The two original project WAVs remain byte-identical under Audio/Opening. Their reference hashes are in Tools/opening.json. No other remixes or game files are supplied. The project owner authorized inclusion of these two opening WAVs in the builds.
