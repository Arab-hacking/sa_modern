# Limits

The most models, buildings, vehicles and so on the game takes, for maps and mods larger than 1.0's. They're
compile-time sizes: nothing to set, but `StreamingVehicleModels` and `StreamingMemoryMB` in [sa.ini](settings.md).

A line, model or file past a limit is left out, with a message on stderr where the table says so; PC wrote past its
table or crashed.

## Models and streaming

| What | Now | PC | Where |
| --- | --- | --- | --- |
| Model ids | any up to 2147483646; 200000 models | 20000 | `ModelInfo.h` |
| Object models (IDE `objs`/`anim`), timed, weapons, peds | no limit but the 200000 (the stores grow) | 14000, 169, 51, 278 | `Templates/Store.h` |
| Vehicle models | 2000 | 212 | `NUM_VEHICLE_MODEL_INFOS` |
| TXDs | 20000 | 5000 | `TxdStore.h` |
| Collision (COL) files | 65536 slots: the generic file's, up to 64511 `.cls` files of `mesh/`'s archives, then 1024 of the game's own | 255 | `ColStore.h`'s `NUM_*_COL_SLOTS` |
| Streamed IPLs, animation (IFP) files | 1024 each | 256, 180 | `Streaming.h`'s `RESOURCE_ID_*` |
| Animations, animation groups (animgrp.dat; message) | 10000, 500 | 2500, 145 | `AnimManager.h` |
| IMG archives | 100 | 8 | `Streaming.h` |

A model id up to 169999 is its own index in the tables, as on PC, but for 65536 and 131072. Those two and any larger id
get one of 29999 indices from 170000 up, in the order the IDEs give them (`CModelInfo::GetIndexFromId`), so an IDE may
have ids as large and as far apart as it likes. Past 29999 such ids, a model is left out with a message.

## The map

| What | Now | PC |
| --- | --- | --- |
| The world's edge | ±10000 m | ±3000 m |
| Buildings, dummies in memory at once (message) | 300000, 60000 | 13000, 2500 |
| Objects, collision models, matrices | 3000, 100000, 260000 | 350, 10150, 900 |
| The sectors' lists (`CPtrNode`) | no limit: past the pool, the heap | 70000, 3200 |
| Things drawn in a frame: visible, LODs | 30000 each | 1000 each |
| Occluders: outside, interior, in use | 8000, 1000, 64 | 1000, 40, 28 |
| Cull, tunnel, mirror zones | 8000, 1000, 1000 | 1300, 40, 72 |
| Zones: navigation, map (message) | 2000, 300 | 380, 39 |
| Entry/exits, garages, stunt jumps, car generators | 2000, 200, 1000, 5000 | 400, 50, 256, 500 |
| Time cycle boxes, audio zones: boxes, spheres | 256, 1000, 200 | 32, 158, 3 |
| Water: quads, triangles, vertices | 8000, 1000, 32000 | 301, 6, 1021 |

An IPL instance whose model no IDE has is left out, with a message for the first 20 (PC crashed). A model with no
collision at all gets an empty one: it's drawn, and nothing hits it.

## Peds and vehicles

| What | Now | PC |
| --- | --- | --- |
| In the world at once: peds, vehicles | 500, 500 | 140, 110 |
| Tasks, events | 5000, 1500 | 500, 200 |
| handling.cfg: names; bike, flying and boat lines (message) | 2000; 500 each | 210; 13, 24, 12 |
| pedstats.dat | 500 | 43 |
| pedgrp.dat, cargrp.dat: models in a group | 120 | 21, 23 |
| object.dat's kinds | 4096 | 160 |
| carcols.dat: colours; pairs for a car | 256; 8 | 128; 8 |
| carmods.dat: linked upgrades, wheels, paint jobs | 512, 256, 16 | 30, 15, 4 |

How many peds and cars the streets fill with is still the game's (popcycle.dat, `MaxNumberOfCarsInUse`): the pools are
only the room for them.

## What still ends at PC's size

- **Roads and ped paths**: the 64 `NODES*.DAT` files cover ±3000 m, so there's no traffic past it. A larger grid needs
  another file format.
- **The radar's picture**: the game's is 144 tiles for ±3000 m. One from `textures/` may have up to 32 by 32 tiles.
  Blips work further out.
- Pickups 620, car recordings 475, streamed scripts 82, script brains 70, groups in pedgrp.dat 57 and cargrp.dat 34:
  their number is in PC's saves, the scripts or the code.
- Colour 255 of carcols.dat can't be given to a car generator: 255 there is "any".

## Files

- **Saves** keep PC's layout. A game that fills none of the new room saves the same as before. One that does (more than
  500 car generators or 256 streamed IPLs, say) makes a save PC's exe can't load.
- **Replays** (`replay.rep`) don't: a model and a position take more bits now, so the header is `GtaSM01` and PC's
  replays, and those of the builds before, aren't loaded.
