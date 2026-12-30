# Manager 1.1.0 · Journal de clôture

> Archive · Le Manager est suspendu. N’exécutez pas ces procédures historiques. [Installation actuelle](../docs/classic-install.md) · [Sécurité](../docs/security-002.md).

## Référence physique 1.0.1 · MANAGER-002

Retour utilisateur sur 0a90adc. La connexion GitHub et les installations PCVR et Meta Quest ont réussi. Les deux éditions sont jouables sans problème signalé. L’exécutable testé porte le SHA-256 49638F2B1AEA219D3C600CAB57A6E3DFE7F2928A0452756F828131D3977DA601. La version système du casque n’a pas été communiquée pour cet essai.

Ce retour valide le parcours de la version 1.0.1. Les nouvelles commandes de maintenance de la 1.1.0 nécessitent leur propre essai utilisateur.

## Version candidate 1.1.0

- Tests Windows isolés, dossiers avec espaces et accents, espace insuffisant, déplacement des trois dossiers, réparation, sauvegarde et restauration, démarrage hors ligne, désinstallation avec ou sans conservation et export de diagnostic. Aucun lancement du générateur pendant la réutilisation d’un pack valide.
- Installation et réparation sur S: puis transfert vers E:. S: est un lecteur logique SUBST du dépôt, sur le même support physique. Un second disque physique reste à essayer.
- Mise à jour locale effective d’une copie du Manager 1.0.1 vers l’exécutable 1.1.0 avec le catalogue candidat, sauvegarde de l’exécutable précédent et préférences conservées. Test HTTPS autonome avec TLS 1.2 et contrôle normal des certificats.
- Quest 3S, Android 14 API 34. Lecture ADB sans écriture sur le casque. APK identique au produit livré, 563 originaux et 289 atlas conformes en noms et SHA-256. Les opérations de sauvegarde, restauration et désinstallation Quest ont utilisé un transport simulé. Aucun essai physique de la 1.1.0 revendiqué.
- Les composants et notices Anime, Python, Pillow, IJG, SDL, ImGui, HIDAPI et OpenXR sont conservés selon les paquets. Le contrôle vérifie les fichiers présents et leurs empreintes. Il ne constitue pas un avis juridique.

## Confiance et retour arrière

La vérification HTTPS utilise les certificats Windows. Le Manager compare le catalogue et les paquets aux empreintes annoncées par GitHub et refuse les versions inférieures à la référence embarquée pour chaque édition. Les empreintes et les fichiers proviennent du même compte GitHub. Il n’existe pas de signature indépendante du catalogue ni de signature Authenticode du Manager. Un ancien exécutable est conservé en .bak à la mise à jour.

APK signé en schéma v2 avec un certificat Android Debug. SHA-256 du certificat 926FFA3E1356FA3C4B568E5E18CEA5D93EF1F81424933B789C06F9E630BA36F7. Une autre clé empêcherait la mise à jour sur place. Les opérations d’installation utilisent install -r et ne déclenchent aucune désinstallation automatique.

| Artefact | SHA-256 |
| --- | --- |
| Manager 1.1.0 | 73370C1479279C4CDF88BF8BCCF27EA49339049626D834920FE7F41215895AC4 |
| PCVR RC6 | B9B539AB1B28167BFF098987459D5A60F71F2A34CB109BC6D8E7091CC8D861C5 |
| Quest HD | 206C0A6C3E66CB7CAE6F222B011A413D77017F7B459FBD3EB4FE007F233C7EC7 |
