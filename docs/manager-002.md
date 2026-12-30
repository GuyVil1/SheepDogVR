# MANAGER-002 · Catalogue HTTPS · 26 décembre 2026

> Archive · Le Manager est suspendu. N’exécutez pas ces procédures historiques. [Installation actuelle](../docs/classic-install.md) · [Sécurité](../docs/security-002.md).

Premier essai utilisateur de la version 1.0.0 sous Windows. L’interface française démarre et reconnaît le chemin du jeu. La vérification GitHub échoue avec SecureChannelFailure.

Le test initial par chargement dans PowerShell héritait de SystemDefault. Dans un processus .NET Framework x64 autonome, le binaire 1.0.0 sans cible Framework déclarée utilise Ssl3 et Tls (TLS 1.0). Le test reproduit l’erreur. Le même appel avec TLS 1.2 réussit. La simple affectation de SystemDefault dans cet hôte ancien produit une ArgumentException.

La version locale 1.0.1 sélectionne TLS 1.2 à l’initialisation du service réseau du Manager. Aucun changement de registre, de magasin de certificats ou de validation des certificats. Les moteurs et les paquets PCVR et Quest sont inchangés.

SHA-256 de SheepDogVR-Manager.exe
`49638F2B1AEA219D3C600CAB57A6E3DFE7F2928A0452756F828131D3977DA601`

Depuis la racine, lancer Manager/Test-Catalog.ps1 après compilation. Le test charge le binaire local dans un processus distinct, utilise un profil jetable et appelle la vérification en ligne du Manager. Le catalogue et les empreintes des trois entrées sont vérifiés. Résultat obtenu sur la machine de test avec le catalogue public Manager 1.0.0, PCVR v1.1.6-rc.6 et Quest 0.0.8-hd.1.

Essai utilisateur attendu dans out/Manager/1.0.1. Ouvrir le Manager, vérifier les versions proposées et le chemin existant. Ne pas réimporter les données. Le binaire 1.0.0 reste disponible dans son propre dossier. Aucune publication pour cet essai.
