# BOTW Multiplayer Launcher 1.0 (Switch / Wii U)

## État réel
| Fonction | État |
|---|---|
| Profils, serveurs, favoris, récents, sauvegarde | Implémenté, testé sur PC |
| Vérification serveur (statut, mot de passe, joueurs) | Testé contre le serveur dédié d'origine |
| Activation / vérification / restauration de mods | Testé sur PC |
| Rejoindre une partie, reconnexion, synchronisation | **Non disponible** (voir documentation/analyse.md) |
| Écran GamePad distinct, animations | Non réalisés |
| `.nro`, `.elf` | **Non compilés ni testés sur console** (toolchain inaccessible à la génération) |

## Compiler
Le plus simple : pousser ce dossier sur GitHub ; l'onglet *Actions* produit les binaires.
Avec devkitPro installé :

    dkp-pacman -S switch-dev switch-sdl2 switch-sdl2_ttf
    make -C switch          # switch/botwmp.nro
    dkp-pacman -S wiiu-dev wiiu-sdl2 wiiu-sdl2_ttf
    make -C wiiu            # wiiu/botwmp.elf et botwmp.rpx

Test PC (Linux : libsdl2-dev, libsdl2-ttf-dev) : `make -f Makefile.pc`
(touches : flèches, Entrée=A, Retour=B, X, Y, P=+, M=-).

## Installer
- Switch : `sdmc:/switch/botwmp.nro`.
- Wii U (Aroma) : `sd:/wiiu/apps/botwmp.rpx`. Aroma ne lance pas les `.elf` : utilisez le `.rpx`.

## Mods
Dossier `botwmp/mods/<id>/` (Switch : `switch/botwmp/`, Wii U : `wiiu/botwmp/`) :

    mod.ini
    content/...        (Switch : contenu du romfs)

mod.ini :

    name=Milk Bar Launcher
    version=2.0.1
    platform=wiiu
    required=1
    description=Ressources du mod (sans le client multijoueur)

Facultatif : `depends=<id>`. Le `.bnp` n'est pas installable tel quel : fusionnez-le avec BCML
(mode Wii U) puis copiez le dossier `content` obtenu. Il est basé sur votre copie du jeu :
ne le redistribuez pas. **Sans les patchs de code ni le client, ce mod n'apporte pas de
multijoueur** et n'a pas été essayé sur une vraie console : sauvegardez avant.
Wii U : SDCafiine doit être actif. Switch : Atmosphère (LayeredFS).

## Utiliser
←/→ onglets, A choisir, X/Y actions, - favori, + quitter. Les mots de passe sont stockés
en clair sur la carte SD.
