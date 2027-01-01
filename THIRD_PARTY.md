# Third-party material

kevlar-stash is GPL-3.0-or-later. These parts come from others and keep their own licences; the full texts are in each folder.

| Part | From | Licence | Used for |
|---|---|---|---|
| `third_party/deeppockets` | Deep Pockets contributors | MIT | drawing, actions, the names of things |
| `third_party/kerosene` | ACDevkit and the Kerosene contributors, https://github.com/ACDevkit/Kerosene | MIT | lists of things, the shape of the inventory, dressing |
| `third_party/smarttrunk` | NaveeleaL (Merge Da Bags), Jonas (Smart Trunk) | MIT | bags and trunks |
| `third_party/vicehook` | Ethan Aldrich | MIT | the plugin interface |
| `third_party/vicehook/inc/natives.h` | GTA VI NativeDB, from ScriptHook VI, https://github.com/modpapi/scripthook-vi | CC BY 4.0 | names and numbers of the game's commands |
| ideas in `src/bags.cpp` | Real Garages VI by korpsicle; ViceNET by trevaun23 | MIT | asking for a bag; a bag on the back |
| `images/` | see `images/CREDITS.txt` | CC0, CC BY 4.0, Pexels, Fab Standard License, own work | pictures |

The four pictures made from Quixel Megascans (`food-apple`, `food-donut`, `food-bun`, `food-meat`) the milkshake and burger photographs, and the gun pictures (`gun-*`, screenshots of the game) are **not** under the GPL.

## Changes

- Deep Pockets and Kerosene: the words `KV_TRY` and `KV_EXCEPT` (`src/guard.h`), the name in the log, and the condition that picks the real dressing code
  in `metaped.cpp`. `art.cpp` has one function more, `art::image()`, which draws a picture at a given place and size.
- Other files there are as they were. `tests/commands.py` pins the larger ones by checksum.

kevlar-stash began as part of KEVLAR, a modified version of [Tequila](https://github.com/recompdev/tequila) (GPL-3.0-or-later, by recompdev and Xmarc).
It contains no code of Tequila; it reads Tequila's key settings (`bindings.ini`) to find the wheel's key.
