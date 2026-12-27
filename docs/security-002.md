# SECURITY-002 · Retour aux distributions indépendantes

Décision du 27 décembre 2026 · [État du projet](../PROJECT.md) · [Passation](../HANDOVER.md)

## Décision de pilotage

PCVR via SteamVR et Meta Quest 3 / 3S autonome retrouvent chacun leur propre distribution. Aucune des deux ne doit dépendre du Manager unifié. Les méthodes d’installation et les paquets indépendants restent à vérifier. Les anciennes validations physiques restent attachées aux versions effectivement testées.

Le développement et la diffusion du **Manager 1.1.1** sont suspendus pour une durée indéterminée. Conserver intégralement le code, les fonctionnalités, les références Git et l’historique, dont `manager-v1.1.1` (`d1a399b`). Ne pas lancer le Manager ni réutiliser son parcours d’installation. Le dossier **INCIDENT-SECURITY-001 reste ouvert** en attendant le verdict de Microsoft. Une reprise du Manager nécessitera une décision distincte. Enhanced reste un projet indépendant.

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
