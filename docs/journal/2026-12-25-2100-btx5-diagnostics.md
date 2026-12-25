# date: 2026-12-25 21:00: still white, but nothing is refused - instrumenting the silent paths

Asked for: still the same white patches after the NPOT resampling (4a7c4c4); the new log attached.

What the log shows: no BTX line at all - no format refusals (the three of the old log now decode), no
"graphics card didn't take", no cut-short. So the files are accepted end to end; the white is downstream of
`BtxDecode` or in a path that never logged. Two suspects eliminated by test first: our ASTC decoder is
bit-exact against basisu's `astc_decomp` on every block both accept (differential run, 7 block shapes), and
the chunk matches what RWMBR's D3D9-chunk reader (`_rwOpenGLNativeTextureReadD3D9`) parses - fields, level
size words, format mapping (`d3dToRQ`), R/B swap. Texture lifetime is also sound: `RwTextureRead` addrefs on
the find-callback path, so the `refCount == 1` eviction test is meaningful.

The remaining failures are the silent ones in `FindArchiveTexture`: a name that misses the archives returns
NULL without a word (material stays untextured - white), a preview the graphics card refuses returns NULL
before the full picture is even queued, and a plain-grey start never swapped would sit grey. Instrumented
(throttled): misses by name, missing previews, preview refusals, a counter of successful full-texture swaps,
and the first evictions. A two-minute walk in the next log separates the cases: misses or preview refusals
name the textures; swaps counting up with neither means the uploaded raster itself renders white, and the
hunt moves to the swap/upload side.

Next: user rebuilds, plays a couple of minutes, sends the log.
