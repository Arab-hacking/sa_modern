# date: 2026-12-24 21:00 UTC; lods1: common.bpc's config.dat lines with a #, and lods.info

Reported: lines of `common.bpc`'s `data/config.dat` with a `#` before them are to be ignored, and `data/lods.info` is to
be read.

**Cause:** the `IDE` and `IPL` lines with a `#` were skipped already, as they don't start with the keyword. The archives
of `mesh/` came in a guessed order, whatever the `CDIMAGE` lines said, and one with a `#` was opened as any other.
Nothing read `lods.info`, so the map ended at each building's own draw distance.

**Done:**

- `LoadCommonFiles` skips a line with a `#` by itself, with spaces before it or several of them too, and prints how many
  it left out. Two slashes in a row in a path count as one.
- `ListCommonArchives`: the `CDIMAGE` lines give the order of `mesh/`'s archives (`CBpcFolder::ListArchive`). One with a
  `#` isn't opened, one that isn't listed comes last; the start prints both. `texdb.dat` still isn't read, so
  `textures/` keeps the guessed order.
- `LoadCommonLods` reads `lods.info`. As in the game it comes from, a LOD has to be known, atomic and drawn further than
  the one before it. Not from there: a timed model's LOD has to be timed as well. A LOD without a collision takes its
  building's, for its bounds.
- `AddCommonLods` puts the LODs of a file's instances at their places (turn, scale, area), linked as an IPL's LODs are.
  If the IPL has the LOD there itself, that one is used. An object that can be knocked away gets none.
- A model of `common.bpc` drawn further than 300 m is no longer a "big building" if it has a collision, as nothing hits
  those.
- `GetFogDrawDistance` takes a model without a collision to be as large as its mesh, not 100 m.
- Room for 300000 buildings (200000) and 260000 matrices (160000).

**Tested** on Linux x86_64 (null renderer), a harness with the game's own code and a made-up `common.bpc`: 0 failed.
It has `#` before `IDE`, `IPL` and `CDIMAGE`, the archives' order, one and two LODs, turned and scaled buildings, bad
lines, a LOD that isn't drawn further, one the IPL has itself, timed models, and collisions of models drawn far. With
100806 instances and as many LODs the IPLs load in 0.4 s. The port builds; ctest 7 of 8 (`crash_report` fails in this
sandbox as before). Not built with MSVC, not run on Windows or with the real `common.bpc`, so how it looks and the
frame rate with LODs aren't known.

**Next:** the user's look at it, and the start's `common.bpc: lods.info has LODs for ...` line.
