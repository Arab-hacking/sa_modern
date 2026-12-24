# 2026-12-24: the .cls collisions of mesh/'s archives

Reported: with `common.bpc`'s map nothing can be stood on, and the vehicles of `mesh/` have only a made-up collision.
Their collisions are in `.cls` files in the same archives, which weren't read.

**The format**
Records as a `.COL`'s: a tag, the size of what follows, a name of 24 bytes (20 if `CED2` follows them) and no model
index. Known from the maintainer's reVC (`BrCollisionFormat.h`, whose comment counts 17606 records of 81 files) and from
notes on the client; no real file was at hand here.
- `CLST`: `COL3` with a header of 72 bytes, the sphere before the box. Arrays, groups of triangles as in the game's.
- `CLSF`: `COLL` with the box before the sphere, or a shorter kind with boxes or triangles only. The two sources don't
  agree on it, and only 12 real records are known, so it's read as the first if every array fits, else as the second.
- `COL3` and `COLL`: the game's own.

**Done**
- `CBpcFolder::Open` takes a second extension; `CStreaming::RegisterMeshFiles` gives each `.cls` a collision slot, and
  its streaming is the `.COL` files'.
- `CFileLoader::LoadMeshCollisionFile`: the first time it finds each record's models, and later only those are read
  again. Every offset, count and index is tested; a record that fails is left out. Surfaces past the game's 179 are the
  default one, a mesh vertex more than 256 m from the model's origin (`CLSF`, `COLL`) takes its triangles with it, and
  groups that aren't right are dropped (the triangles stay).
- Whose collision it is: the models with a file in `mesh/` or from `common.bpc`. The game's own model of the same name
  keeps its own, unless `mesh/` replaces it. The first of a name counts, and the game's `.COL` files don't replace it.
- A vehicle's stays in memory, as no place on the map asks for it. With no spheres in it the made-up one is used.
- `CCollision::ProcessColModels`: with groups of triangles, PC wrote past its list of 600 once it was full, one index
  for each further group. Fixed, and the lists hold 4096 triangles, 256 boxes and 512 spheres (PC: 600, 64, 128, the
  spheres with no test). A model's spheres past 496 are left out.

**Tested**
- Made-up files in a made-up archive, with the game's own code on Linux, linked whole but without a renderer: the
  archive, `CStreaming::Init`, the first load, instances, the slot's box, loading by position, a line down and a line
  through the model, unloading and loading again. All four kinds of record, 45 groups of 1800 triangles, 700 spheres.
- A million damaged records, against a page that can't be read, with undefined behaviour trapped: no crash.
- Not run: real `.cls` files, the whole game, Windows, MSVC. `ctest`: 6 of 7; `crash_report` fails in this sandbox and
  has none of the changed code.

**Next**
- The start's `bpc: ... collisions` line with the player's archives: a large number of damaged ones, or of no model,
  says that the format or the names are other than thought.
