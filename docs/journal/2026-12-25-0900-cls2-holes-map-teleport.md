# 2026-12-25: falling through the map, the map's marker teleports, no squares and no legend

Asked for: no light-blue squares over the map's unexplored zones, no Map Legend, a teleport when the marker is placed,
and another look at the reading of `.cls`, as the player falls under the map in places.

**Cause** of the falls. No `.cls` file is here, so these are the holes the code could make, found by reading it and by
tests with made files; which of them the user met isn't known.
- An instance in the map's IPL files can have a size. The collision tests inverted its matrix as one that only turns,
  so nothing of it was where it's drawn.
- A `CLSF` triangle with a vertex further than 256 m from its model's origin was left out (16 bits a coordinate).
- An empty record of a name kept the full one in another file out.
- One wrong index, box or sphere took the whole record with it, and so did wrong bounds.
- Triangles outside of their record's bounds, or of their group's box, were never tested.
- The collisions were streamed by areas. A `.cls` is one for a whole archive, whose models stand all over the map; one
  not loaded in time is a hole.
- A LOD's own collision was turned off though its building had none.

**Done**
- `.cls` collisions are read once at the start and stay in memory. The `bpc:` line has their size in KB.
- A model gets the first record of its name with something in it. A wrong triangle, box or sphere is left out alone.
  Bounds are made to hold all that's in the record, and are worked out when the record's aren't numbers.
- Collision vertices and planes are floats (`CompressedFloat.h`), as Android's are. The game's col files are
  converted.
- `Invert` knows a matrix with a size, and `Collision.cpp` tests such an instance with a copy of its collision that
  has the size, one for each size (`GetScaledColModel`).
- A LOD with a collision, of a building with none, leaves it to an instance that isn't seen (`AddCommonLods`).
- The map: `PrintMap` doesn't draw the squares, and short-range blips are shown everywhere. `ZonesVisited` is still
  kept and saved. The legend, its L key, its HUD row and `MapLegend` are gone; space still has the kinds of blips to
  hide.
- `CCheat::RequestMapTeleport`, from the map's marker, and `TeleportToMap` once the menu has closed: the place's IPLs
  and collisions, the highest ground or the water, the scene, then the player or his vehicle. From an interior he's
  taken out of it first.

**Tested**
Linux x86_64, the game's code in a harness with made files: `CLST` and `CLSF` records (840 m long, a wrong index,
empty then full, bounds too small, bounds that aren't numbers), COL2 and COL3 with a shadow mesh, instances of 3 by 2,
of half and of double size, turned and tilted, the ground under many points of each and a sphere's depth on one; 20000
damaged records read; the teleport on foot to ground, to the higher of two levels, to water, to nothing, out of an
interior, in flight, dead. 155 checks, 0 failed. The full build; `ctest`: 7 of 8, `crash_report` fails in this
sandbox, as before.

**Not tested**: the user's own files, the teleport in a vehicle, the menu on a screen, Windows.

**Next**: if there's still a hole, the start's `bpc:` lines and the place (a screenshot of the map with the player on
it).
