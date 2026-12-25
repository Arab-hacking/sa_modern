# 2026-12-25: `.cls` read exactly as `cls2col.py` reads them

Asked for: the collisions still do not load; read them exactly as the converter says (`cls2col.py`: `CLST` -> `COL3`,
`CLSF` -> `COLL`, each by rewriting only the header).

**Cause.** The reader was written from another description (`BrCollisionFormat.h`) and agreed with the script on where
the counts and offsets sit only through its 32-byte name header. What differed:

- a `CLST`'s first array was expected at byte 104; the script's header is 120 bytes, and from `0x48` on the record is
  a `COL3` byte for byte;
- the triangle count was read as a 16-bit number where the script reads a 32-bit one at `0x4C` and refuses more than
  `0xFFFF` (a `COL3` stores it in 16 bits);
- a `CLSF` that was not a `COLL` body was retried as an invented shorter layout (two zero counters, then boxes or
  triangles to the record's end); the script has no such kind: from byte 72 a `CLSF` body is a `COLL` body, five
  counters and their arrays, to the exact end of the record;
- the bounds' order was taken from a float trick instead of each kind's own header (`CLST`: centre, radius, box;
  `COL3`/`CLSF`: box, centre, radius; `COLL`: radius, centre, box).

**Done**
- `CLST`/`COL3` are read field for field as `convert_clst_to_col3` leaves them: `u16` spheres at `0x48`, `u16` boxes
  at `0x4A`, `u32` triangles at `0x4C` (more than `0xFFFF` refused), `u32` flags at `0x50`, offsets at `0x54`/`0x58`/
  `0x60`/`0x64` with `abs = value + 4`, the first array at 120, spheres/boxes/vertices/triangle groups/triangles as
  in `COL3`.
- `CLSF`/`COLL` are read as `convert_clsf_to_coll` leaves them: a 72-byte header, then the `COL1` walk from 72
  (`u32` spheres of 20 bytes radius-first, lines of 24, boxes of 28, float vertices of 12, faces of 16). The
  invented shorter kind is gone.
- The empty-record rule of the previous change is unchanged: a record with header only, or with shapes that
  produced no volumes, leaves the model's own collision alone.

**Tested**
Linux x86_64. Synthetic records were built independently in Python from `CLS_FORMAT.md` (a `CLST` with a sphere, a
box, four vertices, two triangles and a group; one with an odd vertex count and its padding; boxes only; header
only; a `CLSF` with vertices beyond the `COL3` range) and the user's `cls2col.py` accepts every one of them. The
game's reader, in a harness linked with the whole game, reads the same files: counts, sphere/box values and surface
bytes, triangle indices, vertices as `int16/128` and as exact floats, the group, and each kind's bounds. 42 checks,
0 failed. The full build; `ctest`: 7 of 8, `crash_report` fails in this sandbox, as before.

**Not tested**: the user's own files, Windows.

**Next**: if a hole is still there, the start's `bpc:` collision line (records, empty, damaged, of no model) says
whether the records are read at all, and a map screenshot with the player's place says where.
