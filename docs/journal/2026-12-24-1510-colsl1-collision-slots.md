# 2026-12-24: a crash at the start with many .cls files

Reported: a crash while the game starts, `0xc0000005` reading `0xc` in `FurnitureManager_c::LoadFurniture`
(`InteriorInit_overlay.cpp:112`), in a build linked the same day as the `.cls` files' reading was added.

**Cause**
`AddFurniture` takes an item's size from its model's collision with no test. The dump's stack has the item,
`shlf4_cablft` of `IT_SHOP`, and `0xc` is the box's `max.x` with no collision model.
The likely reason it had none: each `.cls` file takes a collision slot, there were 1024, and `mesh/`'s files are listed
before the images. With about 1000 of them or more, the game's own `.COL` files found no slot, so its models had no
collision. How many `.cls` files the reporter has isn't in the report, so this is by the code and the test below, where
3000 files do just that; nothing else found takes a game model's collision away.

**Done**
- `NUM_COL_SLOTS` is 1024 and 32768 for `mesh/`'s files (`NUM_MESH_COL_SLOTS`); those can't take the 1024. The streaming
  ids after the collisions' moved; a saved game has PC's, which are converted as before.
- `bpc: no room for the collision file` is said once.
- A furniture model with no collision gets an empty one of one tile, and stderr says so. Leaving the item out isn't
  safe: the shops, kitchens and lounges use `GetFurniture`'s result with no test.

**Tested**
Linux x86_64, with the game's code in a harness and made-up archives (`furnitur.dat` is the game's):
- 3000 `.cls` files: before, the shelf has no collision and the harness crashes; now it has its own. With 40000,
  7233 are left out and the shelf still has its own.
- The shelf in no `.COL` at all: without the change a crash in the same function; now one tile.
- A frame's collision checks go through all the slots: about 0.1 ms.
- `ctest`: 6 of 7; `crash_report` fails in this sandbox, as before.

Not run: Windows, MSVC, the real archives.

**Next**
The start's `bpc:` lines from the reporter: the number of `.cls` files, and any `furniture:` line.
