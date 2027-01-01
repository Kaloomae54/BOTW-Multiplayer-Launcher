# Analyse de MilkBarLauncher.zip

## Fonctionnement d'origine (Windows + émulateur Cemu)
Launcher WPF (.NET 8) → tube nommé → `InjectDLL.dll` (x86-64) injectée dans `Cemu.exe`
→ lecture/écriture de la mémoire du jeu émulé (recherche de motifs) → TCP → serveur dédié.
Le **client multijoueur est InjectDLL.dll**, pas le launcher.

## Protocole (désassemblage de MBL.Server.dll 0.20.0, serveur 2.0.1)
- TCP, port 5050 par défaut. Le serveur lit au moins 6144 octets par requête (complétés par des zéros).
- 1er octet : 1 ping, 2 connexion, 3 mise à jour, 4 déconnexion.
- Ping : `01` + mot de passe. Réponse JSON puis fermeture : CorrectPassword, Description,
  PlayerList.Names, GameMode, PlayerLimit (32). **Vérifié sur le serveur d'origine.**
- Connexion : chaînes préfixées par leur longueur (pseudo, mot de passe, type de modèle, modèle).
  Les mises à jour contiennent positions, animations, équipement, ennemis, quêtes, monde.
- Aucune découverte automatique. Aucun numéro de version dans le ping : la compatibilité
  de version **ne peut pas** être vérifiée par le launcher.
- Pseudo : 18 caractères maximum (interface d'origine). Ici limité à l'ASCII, car le serveur
  écrit la longueur en caractères et les données en UTF-8.

## Mod
`BNPs/MilkBarLauncher.bnp` : version 2.0.1, plateforme **wiiu**, fichiers à fusionner avec BCML,
plus des patchs de code `patches/*.asm` au format **Cemu**.

## Pourquoi on ne peut pas jouer en multijoueur sur console avec ces fichiers
| Élément | Wii U réelle | Switch |
|---|---|---|
| InjectDLL.dll (client) | à réécrire en plugin Aroma (WUPS), PowerPC | à réécrire en module exefs, AArch64 |
| Patchs Cemu .asm | à porter en patchs Aroma, adresses à vérifier | inutilisables |
| Ressources du mod | utilisables après fusion BCML | à convertir (boutisme, formats) |

Les sources d'InjectDLL ne sont pas dans l'archive. Un launcher homebrew ne tourne pas en
même temps que le jeu : il ne peut donc pas remplacer le client. La Wii U est la piste la plus
réaliste (même jeu que sous Cemu). Avec les sources d'InjectDLL (à demander à MilkBarStudio),
l'étape suivante serait un plugin WUPS.
