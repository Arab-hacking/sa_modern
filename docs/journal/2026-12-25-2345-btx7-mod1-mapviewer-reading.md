# .mod/.btx reading replicated from MapViewerCpp

By request: the engine's reading of BR `.mod` and `.btx` now repeats the
MapViewerCpp reader (`src/formats.cpp`, `src/rwformat.cpp`) fully, with no
unnecessary differences. TEA (.mod header, 8 rounds, same keys) was already
byte-identical in `CStreaming::DecryptModel`.

## .mod / MatFX (`src/RenderWare/plugin/matfx/rpmatfx.c`)

- The BR MatFX block is read as the client's `readMaterialMatFX` reads it:
  an effects type, then exactly two slots, each parsed by its own type
  (1 bump, 2 env, 4 dual, 7 emissive, 8, 9 five landscape layers, 10
  Generic). Before, only the first slot was read and type 9 was skipped
  wholesale, so a layers-first or Generic-second material lost textures.
- Type 9 has no present flag: a float and a texture chunk per layer, an
  empty slot an empty name (now treated as no texture).
- Candidates by priority: bump 30, dual 40, layers 50..54, env 70,
  emissive 80, bump's normal map 90; with no Generic dictionary the layers
  are tried A, R, G, B first. Effect textures are still stored as effects
  for rendering.
- Generic selection as the client's: the nine never-loaded slots are not
  read; diffuseTex (albedoTex first on a terrain), then the first loaded
  texture of list 1, of list 2, then landscapeMapA. The earlier
  baseColorTex/colorTex/diffuse2/albedo2/layer0 candidates are gone (the
  first-loaded fallbacks cover them).
- Supersedes `07d8c99`'s priority list.

## .btx (`src/Game/RwStuff/TxdLoad.cpp`)

- `loadBtxFile`'s header rules: faces must be 1, at most 16 mip levels,
  size at most 8192, key/value must leave room for levels.
- Compressed vs plain by MapViewer's formula (`flags & 0x0C` or glType);
  the ASTC block size is the enum's, never inferred from a level's stored
  size (the corpus validates the enum exactly).
- Level slicing as MapViewer's: a level is taken when the file holds at
  least its computed size; the next level sits past the size word aligned
  to 4. The unpadded-row (rowPitch) fallback is removed.
- 0x83F0 is BC1. Plain 565/5551 expand by bit replication (as GL does when
  MapViewer uploads them raw); 565_REV is read byte-swapped (before, its
  channels were swapped instead, which is wrong).

## Kept adaptations (the sink differs, the reading doesn't)

- ASTC is decoded on the CPU to the native raster chunk (MapViewer hands
  ASTC blocks to GL); our ASTC decoder is bit-exact against basisu.
- ETC2/EAC/PVRTC are decoded fully on the CPU (MapViewer uploads blocks
  to GL, its CPU path is ETC1 colour only).
- Missing mip levels are made by halving and NPOT sizes resampled to POT
  (the native chunk reader needs both; MapViewer's potDim is the same
  formula).
- Plain RGB8/RGBA8 named by internal format instead of glFormat stays
  accepted (MapViewer errors on those; a superset, kept deliberately).

Landscape layer *blending* remains the viewer's shader feature; the
engine takes the single base texture the viewer itself picks for such a
material (`mat.texture`), now by the identical rules.

Verified with `zig cc/c++ -target x86_64-windows-gnu`: rpmatfx.c and
TxdLoad.cpp exit 0. Visual check is the user's rebuild.
