# Terrain looks smeared: landscape layers blended, anisotropy on

By the screenshot: every texture is there, but the ground is a soft smear
even right under the camera. Two causes, both from how BR terrain works:

1. A terrain material is MapViewer's MatFX type 9 (or Generic landscape
   slots): five textures — R, G, B, A layers and a weight mask. The engine
   drew only the one base texture stretched over the cell. MapViewer
   tiles the layers 8x over the mask and blends them; its docs say a
   512 texture over 100 m "looks like soap" without it.
2. Archive textures carried the anisotropy plugin's default of 1 (off),
   so the ground smeared at any grazing angle too.

Checked first that the preview-to-full swap itself works: RWMBR caches
the GL texture on the raster (`RASTEREXTFROMRASTER(raster)->tex`), and
`GiveTexturePicture` swaps raster pointers, so full pictures do replace
previews (as the log's 3600 swaps said). The softness was the missing
blend, not a stale preview.

## The blend (`src/RenderWare/plugin/matfx`, `src/Game/RwStuff/TxdStore.cpp`)

- `rpMatFXMaterialData` gains `landscape[5]` (R, G, B, A, mask). A full
  set read from type 9 or from the Generic `landscapeMapR/G/B/A` +
  `landscapeMask` slots is kept with the material (destructor and copy
  handle it); a partial set is dropped as before. New API:
  `RpMatFXMaterialGetLandscapeTexture` / `...ClearLandscapeTextures`.
- `CTxdStore::RegisterLandscapeMaterial`, called from
  `CStreaming::ConvertBufferToObject` for every material of a mesh model,
  waits until all five layers have their full picture unpacked (pending
  entries hold references so the eviction leaves them alone), then
  `TryCompositeLandscape` blends them — MapViewer's mode 2: base A, then
  B by the mask's blue, G by green, R by red, layers tiled 8x, mask once
  per cell — into one texture at mask resolution and swaps it into the
  material's base texture. Pixels come from the archive files through
  the new `BtxDecodePixels` (level 0 to RGBA); the raster is written
  B,G,R,A as 8888 requires, with AUTOMIPMAP. The same recheck runs from
  `UpdateArchiveTextures` when a layer finishes unpacking.
- `TextureFromChunk` sets anisotropy 16 on every archive texture
  (preview and full; `GiveTexturePicture` carries it over).

Known cost: the final layer of a terrain finishing its unpack blends on
the main thread (five file reads and decodes). Bounded by terrain count
and only once per material (`gCompositedDiffuses`).

Zig-compiled clean: `rpmatfx.c`, `TxdLoad.cpp`, `TxdStore.cpp`,
`streaming.cpp`. Visual check pending on the user's build: the ground
should turn into readable grass/sand/dirt patches instead of one smear,
and the grazing-angle shimmer should drop.
