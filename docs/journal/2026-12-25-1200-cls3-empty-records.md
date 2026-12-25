# 2026-12-25: an empty `.cls` record took a model's collision away

Asked for: the falls under the map are still there; a working `.cls` converter and the format's description were given
(`CLS_FORMAT.md`, `cls2col.py`).

**Cause.** The description and the converter were compared with the reader, and the reader agrees with both on `CLST`
and on both `CLSF` kinds: the arrays are where their offsets say (`abs = value + 4`, as the game's own col files), the
vertices are `int16/128`, the triangles are 8 bytes and end the record, the group count is the 4 bytes before them,
and a `CLSF` body is either five counters or the shorter kind. What was wrong was what an *empty* record did.

6205 of BR's 17594 records have a bounding box and nothing in it, and that is what the data says, not damage. The
reader installed one as the model's collision: `HasColModel()` became true with no volumes in it, so the game's own
col file of that name was left out (`HasMeshCollision`), and the collision made from the model's mesh never ran
(`MakeVehicleCollision`). The model was then drawn with nothing to stand on, and the player fell
through it. A record that says it has spheres, boxes or triangles and cannot produce any of them did the same.

**Done**
- A record with nothing in it, or one whose shapes couldn't be read, is left out: the model keeps the collision it had
  (the game's col file, or the one made from its mesh). The first of a name that has something to hit still gets in,
  so a full record of the same name in another file is used.
- A record's name has its trailing spaces trimmed, as the ports do, so a name the archives pad with spaces matches its
  model.

**Tested**
Linux x86_64, the game's code in a harness: an empty `CLST` before and after the change (before, the model had an
empty collision and `HasMeshCollision` was set; after, it has none), a `CLST` with a sphere, a box, three vertices, a
group and a triangle, the same body through the game's own `COL3` reader, and both `CLSF` kinds. 24 checks, 0 failed.
The full build; `ctest`: 7 of 8, `crash_report` fails in this sandbox, as before.

**Not tested**: the user's own files, Windows.

**Next**: if a hole is still there, the start's `bpc:` line and the place.
