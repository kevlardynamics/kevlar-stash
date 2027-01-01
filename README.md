<img src="docs/logo.png" width="96" align="right" alt="KD">

# KEVLAR Stash dynamics

**A tactical inventory that replaces GTA VI's weapon wheel.** Guns, clothes, pockets, food and car trunk on one screen.
Story mode, PC build **1.0.2.1**, as a ViceHook / VISE plugin. Made by **djan9o**. *[Français plus bas](#français)*

[Join us on Fluxer](https://fluxer.gg/Ff42xCJX)

![The open car trunk, in game](docs/trunk.jpg)

## What it does

- Hold the weapon wheel key: time slows down and the inventory opens. A short press still does what the game does.
- Guns, melee, explosives, torch, medicine, clothes and pockets on one page. Click or drag.
- At an open car trunk or a gun locker: take, store and swap guns, four saved outfits, supplies and loot bags.
- Keep food and drinks in your pockets for later. A six-pack gives one beer at a time.
- Drop a gun on the ground.
- English, French and Spanish. Keys and language are changed in game with **F2**.

| Food in the pockets | Store your meal for later |
|---|---|
| ![Food in the pockets](docs/food.jpg) | ![Storing a meal](docs/store.jpg) |

## Install

You need your **own copy of the game**, build **1.0.2.1**, with **ViceHook / VISE** already working (tested with Tequila in Native mode).

1. Close the game.
2. Download `kevlar-stash-v0.1.0.zip` from *Releases*.
3. Copy `KEVLAR.asi` and the `KEVLAR` folder into `native\plugins`.
4. Start the game. "KEVLAR is ready" appears.

To remove it, close the game and delete `KEVLAR.asi` and the `KEVLAR` folder.

## Controls

| Key | What it does |
|---|---|
| Weapon wheel key, held | open the inventory (let go or Esc: close) |
| Click | take, wear, use |
| Drag | move, swap, store |
| Right click | gun you carry: into the trunk, or the DROP button without one; gun in the trunk: hide it; outfit: save what you wear |
| **B**, over a gun | drop it |
| **R**, food or drink in the hand | store it in the pockets |
| **F**, behind an open trunk | larger view of the loot bags |
| **F2** | keys and language |

## State of this version

| Feature | In the real game |
|---|---|
| Opening, mouse, slow time, guns in hand, trunk, gun locker, loot bags page, outfits | works |
| Storing food, having it later, pictures of food and drinks | works |
| Dropping a gun, one beer out of a six-pack, language switch, finished drinks are not stored | works |
| Moving a whole loot bag | being tested |

**Known limits**

- Melee weapons cannot go into the trunk.
- A half-finished drink or meal is full again after you store it.
- Controllers cannot open the inventory.
- Online play is not supported. Do not try it.

## Your saves

KEVLAR uses the game's own commands and never writes save files itself. It **copies** the save folder to `KEVLAR\sauvegardes` before the first change of each
session (5 copies are kept). What you change in the inventory is then saved by the game, like everything else. This is a young project: keep your own backups too.

## Your own gun pictures

To use other pictures, put a transparent PNG named `gun-CODE.png` into `KEVLAR\images`. The codes are in `third_party/kerosene/weapons.txt`.

## Build

On Linux, with `g++`, `g++-mingw-w64-x86-64` and `python3`:

```sh
sh build.sh                      # tests, then dist/KEVLAR.asi
sh tests/play.sh                 # optional, with Wine: the real plugin in a stand-in for the game
python3 tools/package.py 0.1.0   # the zip to share
```

## Licence and thanks

Code under **GPL-3.0-or-later** ([LICENSE](LICENSE)). Parts made by others keep their own licence: [THIRD_PARTY.md](THIRD_PARTY.md), and for the pictures [images/CREDITS.txt](images/CREDITS.txt).

Unofficial fan project. Not affiliated with or endorsed by Rockstar Games, Take-Two Interactive, Battlestate Games or DuPont. The gun pictures are cut out of screenshots of the game and remain the work of Rockstar Games.

---

## Français

**Un inventaire tactique à la place de la roue des armes de GTA VI.** Mode histoire, version PC **1.0.2.1**, plugin pour ViceHook / VISE.

- **Installer** : jeu fermé, copiez `KEVLAR.asi` et le dossier `KEVLAR` dans `native\plugins`. Il faut votre propre copie du jeu.
- **Utiliser** : maintenez la touche de la roue. Clic pour prendre, mettre ou utiliser, glisser pour déplacer. Devant un coffre ouvert, prenez, rangez et échangez les armes, les tenues et les sacs.
- **Touches** : **B** jette l'arme sous le pointeur, **R** range la nourriture en main, **F** montre les sacs, **F2** change les touches et la langue.
- **Sauvegardes** : KEVLAR ne les modifie jamais lui-même et les copie avant le premier changement. Gardez aussi les vôtres.
- **Retirer** : supprimez `KEVLAR.asi` et le dossier `KEVLAR`.
