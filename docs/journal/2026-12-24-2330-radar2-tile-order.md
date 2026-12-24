# 2026-12-24: the archives' radar tiles stand in their places

Reported: the map's tiles from `.btx` load, but "they stand wrongly, as if shuffled".

**Cause**
The code took the archives' tiles as SA's: 12 to a line, `radar00` in the north-west, counted to the east and then to
the south. Another map's picture has another number of tiles to a line (the client's 256 path files are a 16 by 16
grid), so every line after the first was cut in the wrong place. No real tiles were here, so the layout itself is
inferred, not read.

**Done**
- Radar.cpp's `FindTileLayout`: at the start the colours along the edges of tiles that would be neighbours are compared
  for each line length from 4 to 32, each way of counting the tiles and the lines, and a first number of 0 or 1. The
  order with the least difference is taken, if it's below 0.85 of the usual order's. `CTxdStore::GetArchiveTextureEdges`
  reads only the edges' blocks.
- From 64 tiles on, and with at least half of the numbers there, they're another map's picture: the grid, the tiles' size
  and the picture's width are then the archives', on the radar and the menu's maps, and a missing tile is sea. Fewer
  tiles replace SA's one by one as before.
- `RadarMapSize` in sa.ini's `[Game]`: the picture's width in metres. 0 is 500 m a tile, 6000 m at least.

**Tested**
Linux x86_64, the game's code in a harness, made-up pictures: 16x16, 12x12, 24x24, 10x10 from number 1, by columns, south
to north, and both ways reversed with 6 tiles missing; ASTC and plain. Every tile in its place, 11 to 66 ms at the start.
With 3 tiles only, SA's 12 by 12 is kept. The full build.

Not run: the real archive, the picture on the screen, Windows and MSVC. A picture whose edges are all one colour (sea)
can't be told and keeps the usual order.

**Next**
The reporter's `bpc: the radar's N tiles fit best as` line, and whether the player's arrow is on the right street.
