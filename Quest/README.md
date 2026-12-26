# SheepDogVR Quest

Standalone Quest 3S baseline · Version autonome 0.0.8-hd.1, code 14, org.sheepdogvr.original. Vulkan, OpenXR, Touch Plus, 100 % (1680 × 1760 par œil sur le Quest 3S testé), MSAA 4×, cible de 72 Hz. Le pack Anime ×4 est facultatif.

Pour une installation guidée, utiliser le [Manager Windows](../Manager/README.md). La procédure de développement reste disponible ci-dessous.

[Build first / Compiler](../docs/build.md). Use a developer headset with USB debugging authorized. Depuis la racine du dépôt, définir $game avec le dossier PC contenant References et $pack avec le dossier privé 06_Pack_HD si disponible.

~~~powershell
.\Quest\tools\quest-006\Install-Engine.ps1
.\Quest\tools\quest-003\Transfer-OriginalData.ps1 -GameDir $game
# Optional / facultatif
.\Quest\tools\quest-008\Transfer-HD.ps1 -PackRoot $pack
.\Quest\tools\quest-006\Start-Engine.ps1
.\Quest\tools\quest-006\Get-EngineLogs.ps1
~~~

The HD transfer requires the approved HD-v0.1 manifest. Les outils de transfert utilisent run-as sur un APK de développement. Conserver la clé Android privée pour les mises à jour. En cas de conflit de signature, arrêter et retrouver la clé précédente. Une désinstallation peut effacer les données. Ne jamais déposer ici de clé ni de données du jeu.
