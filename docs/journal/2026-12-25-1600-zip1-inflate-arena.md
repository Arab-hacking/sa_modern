# 2026-12-25: large `.bpc` entries read as damaged - the inflate arena ran out

Asked for: the collisions still do not load; look at the logs. The game's own log (`sa_modern.log`, see the
previous entry) now says what happens: 17481 `.cls` files, 19290 collision records read (7018 empty, 1 damaged,
922 of no model here) for 11655 models - and `roads3-0.cls in mesh\roads3-0.bpc is damaged`, the one file with
the roads' collisions in it. A file read as damaged is zeroed, so no record of it was ever seen: the ground had
no collision. Four car models and two textures were damaged the same way.

**Cause.** The ZIP reader inflates an entry with zlib 1.1.3 over an 80 KB arena whose allocations were never
given back (`ArenaFree` did nothing, to make zlib's double free on damaged input harmless). zlib frees its decode
tables at each block's end and takes new ones at the next block, so the arena is gone in a few blocks: entries of
a megabyte or more - four megabytes of roads, a megabyte car - failed to inflate and were reported damaged,
whatever their CRC would have said. The slot limit raised in the previous changes was not this (17481 `.cls`
files never reached even the old 32768), though at 65536 slots it stays harmless.

**Done**
- The arena has a free list in it: freed blocks are handed out again (first fit, the search bounded), so a stream
  of any length lives off its live allocations (~55 KB: window, state, two tables). A block freed twice by
  damaged input (CVE-2002-0059) can be given out twice to that one stream, which only garbles it - its CRC
  reports it - and cannot reach the heap outside the one arena block.

**Tested**
Linux x86_64. In a harness linked with the whole game, the reader's own `Inflate` against synthetic streams the
old code failed: 4 MB one-shot, 4 MB with a flush every 32 KB and every 256 KB, 1 MB with a flush every 16 KB -
all inflate byte for byte now; a truncated stream still fails and a corrupted one never passes for the right
bytes. 20 checks, 0 failed (before the fix: the four large cases failed). The full build; `ctest`: 7 of 8,
`crash_report` fails in this sandbox, as before.

**Not tested**: Windows, the user's archives. If `roads3-0.cls` is still damaged in the next log, its entry is
not deflate at all and the CRC is what fails - the log line is the same either way, so the next step would be
saying which (the reader can say inflate-failed or CRC-failed separately). The 922 records "of no model here"
and the models whose only record is empty (the "collision: model N has none" lines) are separate, and smaller.

**Next**: the next `sa_modern.log`: the damaged lines gone or not, and the collisions sum.
