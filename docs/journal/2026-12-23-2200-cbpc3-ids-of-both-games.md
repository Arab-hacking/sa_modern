# 2026-12-23: a crash in the first script's pickups with common.bpc: ids that both have under other names

Reported: x64 Windows, `13d7079`, a read of 0 in `CPickup::GiveUsAPickUpObject` (pickups.cpp:1762) from the main
script's CREATE_PICKUP, frame 462: the pickup's model was none.

**Cause**
A model of common.bpc's took the index of the game's with the same id, name included. The scripts and the code look
models up by name: a script's object whose name was gone had -1 (`UpdateObjectIndices`), and the code's
(`MI_PICKUP_HEALTH`, `MI_MONEY`) had 0, another model without a word.

**Done**
- `CModelInfo::KeepGameModels` takes down the game's models and names before the archive's IDEs. A name the game has is
  its own model's, for the scripts, the code and `.col` files.
- `GetCommonIndexFromLine`: a car, ped or weapon still goes over the game's of its id and type, any other model only
  over one with the same name too. With another name it gets an index of its own, and the archive's IPLs show that one
  (`GetCommonIndexFromId`). The game's own map keeps its models.
- A day and a night model are paired within the game's or within the archive's only.
- A pickup with no model gets no object. A script's object that no IDE has is named on stderr.

**Tested**
- The x86-64 port's harness (null renderer), SA's data files and an archive that gives 505 of the 545 ids that the
  scripts' sources and the code name another name. Before: 503 names not found, health, money and save pickups with
  model 0, and a pickup with the script's index crashed on the report's line. After: every name has its id, each object
  model makes a pickup, and all of both maps' instances have their own side's model.
- The last entry's seeds again: 40 with an archive, 15 without, 4 with the game's map off.
- Not run: the game itself, the real common.bpc, a Windows build. The minidump doesn't have the pickup's model, so that
  the report's crash is this one is read from the code and the same line, not shown.

**Next**
- Other script commands still pass -1 on for a missing model, as PC's: only a pickup is guarded.
