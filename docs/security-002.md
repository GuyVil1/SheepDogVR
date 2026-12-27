# SECURITY-002 · Retour aux distributions indépendantes

Décision du 27 décembre 2026 · [État du projet](../PROJECT.md) · [Passation](../HANDOVER.md)

## Situation du 27 décembre 2026 après contrôle de la livraison

La préparation de la release privée a confirmé un blocage de lecture de la copie locale de SheepDogVR-Manager.exe. Defender a enregistré Wacatac.B!ml à 15 h 37 min 08 et une remédiation réussie à 15 h 37 min 27. Les deux menaces enregistrées sont inactives et Defender ne signale pas d’exécution. Des événements Wacatac.C!ml antérieurs mentionnent l’empreinte du Manager 1.1.1. Ces constats ne déterminent pas si la détection est fondée. Aucun nouveau contrôle antivirus complet demandé. Aucune exclusion ni restauration de quarantaine.

**SECURITY-001 reste ouvert.** Ne téléchargez pas et ne lancez pas le Manager 1.1.1 des anciennes releases. La nouvelle livraison privée exclut cet exécutable. Le binaire concerné est SheepDogVR-Manager.exe de 1.1.1 (18 358 784 octets, SHA-256 C37096E6B67ED103A414F5573D8E3752D8F284EB886919D967C7AB3ADC456A1F). Le lanceur indépendant s’appelle SheepDogVR.exe. Pour jouer, utilisez le [lanceur PCVR v1.1.6](../PCVR/README.fr.md) ou [l’APK autonome](../Quest/README.fr.md). En cas de blocage par Windows, arrêtez la procédure.

Les sections suivantes conservent la chronologie et les consignes initiales. Les retours ultérieurs figurent dans le [journal Classic](classic-tests.md).

## État des vérifications

| Périmètre | Constat | Conclusion |
|---|---|---|
| Deuxième PC, distribution PCVR indépendante | Le testeur rapporte uniquement un avertissement SmartScreen « application non reconnue ». Aucune alerte Wacatac signalée lors de ce premier essai. | Résultat physique en attente. L’avertissement de [réputation SmartScreen](https://learn.microsoft.com/windows/apps/package-and-deploy/smartscreen-reputation) ne permet pas de conclure à l’innocuité du fichier. |
| Machine de développement | Analyse complète lancée à 13 h 01, heure de Bruxelles, après mise à jour des signatures 1.467.197.0. Interruption signalée par l’utilisateur. À 13 h 19, aucune fin d’analyse complète confirmée. | Sécurité du poste à vérifier avant toute nouvelle compilation ou diffusion publique. |
| Manager sur ce poste | Après les alertes Wacatac.C!ml, Defender a également signalé Wacatac.B!ml sur `SheepDogVR-Manager (2).exe`. Quarantaine réussie à 13 h 16 min 44 (événement 1117). Identité exacte de cette copie non établie. | À 13 h 19, les deux entrées indiquaient `IsActive=False` et `DidThreatExecute=False`. Aucun verdict sur la nature des détections. |

Un faux positif propre au Manager demeure l’hypothèse privilégiée du pilote du projet. Elle reste à confirmer. Conserver les protections actives et les quarantaines, sans exclusion, autorisation ni restauration.

## Conditions de reprise des éditions VR

1. Attendre le compte rendu du test physique PCVR sur le deuxième ordinateur. Consigner la référence exacte du paquet testé et son empreinte lorsqu’elles seront disponibles.
2. Avant toute nouvelle compilation ou distribution publique, terminer les contrôles du poste, vérifier la fin effective de l’analyse complète, les détections et les remédiations. Si une alerte persiste, suspendre la préparation. Toute analyse hors ligne nécessitant un redémarrage reste soumise à accord préalable.
3. Vérifier séparément la provenance, les dépendances, les SHA-256 et les résultats Defender des paquets indépendants. Préserver les fonctionnalités, les sauvegardes et la signature Quest. Ne pas reprendre par défaut les numéros des paquets de la livraison unifiée.
4. Consigner les tests physiques de chaque édition avant diffusion. Le traitement du Manager suit son propre calendrier.

Cette intervention se limite à la documentation. Aucun paquet indépendant n’a été fabriqué ou approuvé à cette occasion.
