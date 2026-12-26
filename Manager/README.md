# Manager · périmètre prévu

Aucun Manager commun n’est livré. Le point de départ est le [lanceur Windows RC6](../PCVR/tools/standalone/SheepDogVR.cs). Garder ce lanceur opérationnel pendant le développement.

| Besoin | Base existante |
| --- | --- |
| Profil Windows, import, cache HD | [LocalGame.cs](../PCVR/tools/standalone/LocalGame.cs) |
| Versions, vérification et restauration Windows | [Releases.cs](../PCVR/tools/standalone/Releases.cs) et [tests](../PCVR/tools/standalone/StandaloneChecks.cs) |
| Choix du casque et installation | [QuestDevice.ps1](../Quest/tools/quest-000/QuestDevice.ps1) et [Install-Engine.ps1](../Quest/tools/quest-006/Install-Engine.ps1) |
| Données locales | [Originaux](../Quest/tools/quest-003/Transfer-OriginalData.ps1) et [HD](../Quest/tools/quest-008/Transfer-HD.ps1) |

Première tâche proposée pour une prochaine mission, lire les deux manifestes locaux produits par [Export-Edition](../Tools/Export-Edition.ps1). Identifier chaque édition par son champ edition, contrôler taille et SHA-256, simuler une mise à jour et vérifier que l’autre édition reste inchangée. Un hash seul ne garantit pas la provenance. Définir la confiance et la signature avant toute distribution automatique.

Conserver le profil Windows sous %LOCALAPPDATA%\SheepDogVR\windows-test et le paquet Android org.sheepdogvr.original. La RC6 lit les releases Windows avec ses propres règles de nommage. Ne pas traiter une release Quest comme une mise à jour Windows.
