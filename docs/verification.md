# Contrôles de migration · 26 décembre 2026

Le parent public est 27a5e3ca00d0dc172c6c1e8db86a3bfcc4bcf5ca. Les tags locaux restent dans leurs dépôts de référence. Les identifiants des arbres Git permettent de contrôler le contenu indépendamment des différences d’historique.

| Édition | Référence | Arbre src |
| --- | --- | --- |
| PCVR | v1.1.6-rc.6 · 0a52826d | a625dced13a857c00aa9cd9ac44170cdfacc6e75 |
| Quest | quest-008-hd-validated · ff4cc61 | 8af03a121fef1797d73add7995fc1d8e7e89f95f |

Les quatre fichiers binaires du dépôt sont les trois PNG et l’icône du lanceur déjà présents dans assets/branding à la RC6 publique. L’audit contrôle leur identité Git. Aucun dossier de données du joueur, archive HD, ISO, sauvegarde, clé ni journal de test n’a été importé. Les tables et chaînes historiques du code restent soumises aux réserves de [NOTICE](../NOTICE.md). L’audit technique ne tranche pas les droits de tiers.

| Produit local reconstruit | Octets | SHA-256 |
| --- | ---: | --- |
| Windows x64 Release | 25064513 | B9B539AB1B28167BFF098987459D5A60F71F2A34CB109BC6D8E7091CC8D861C5 |
| Quest ARM64 0.0.8-hd.1 | 11488066 | 206C0A6C3E66CB7CAE6F222B011A413D77017F7B459FBD3EB4FE007F233C7EC7 |

Compilations sur Windows avec les dépendances locales, depuis le clone avant commit de migration. La version Git intégrée aux exécutables et la signature de développement peuvent changer lors d’une reconstruction. L’APK historique validé avait pour SHA-256 710F6F3B5085EED93BDD95CE298E9CBB2442A2C26A5549A5F34C9C4AE8400F3B.

[Tests hôte](build.md) réussis. Le script PCVR a produit 20 lignes PASS, dont sa synthèse, pour les options, le rendu D3D12, les trois profils, les transitions, la fumée et Sam. Les contrôles du lanceur couvrent versions, import, profil, interface, paquet et retour arrière. Les six tests HD ont réussi. L’APK a passé les contrôles ARM64, bibliothèques, alignement, contenu et signature v2.

Aucun nouvel essai physique. Pour valider en casque, comparer chaque édition à sa référence avec des profils jetables. Vérifier les deux yeux, le suivi, les commandes, la sélection des textures, la reprise, une victoire, le retour au hub et la recharge après fermeture. Vérifier ensuite que les données de l’autre édition sont intactes. Les tests ADB de campagne et la génération HD intégrale restent séparés.
