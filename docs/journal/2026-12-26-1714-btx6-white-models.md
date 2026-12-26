# 2026-12-26: BTX textures that come out white on the models

## Done
- `KTX_MAX_TEXTURE_SIZE` 4096 → 8192 (`src/Game/RwStuff/TxdLoad.cpp`): a BTX over 4096 was refused, so its model kept
  the grey preview or no texture at all.
- Texture archives resolve names the way reVC's texture database does (`src/Game/Core/Directory.cpp`): a `.btx` entry
  also registers its name without the first extension (`name.astc.btx` → `name`), and any name over 31 characters also
  registers its 31-character cut. `CBpcFolder::FindTextureFile` tries those forms for a model's name; `CTxdStore`
  (`FindArchiveTexture`, `IsArchiveTexture`, `GetArchiveTextureEdges`) uses it.
- Removed `LowerCaseName` from `TxdStore.cpp` (now unused).

## Learned
- A white model is a texture never bound: `TextureFromChunk` returned NULL, or the archive name lookup missed.
  `TxdStoreFindCB` turns a NULL into an untextured material.
- The size cap was the one confirmed reject that differs from reVC. Its header layout, D3D format and raster fields
  otherwise match, and the native reader accepts them (the raster is created from the header's format).
- Before this change the key of an archive entry was its whole name minus `.btx`, so `name.astc.btx` never matched
  `name`.
- ASTC sRGB: reVC's decompressor takes an sRGB flag; ours decodes linear. That changes colours a little, not white.

## Decided
- Derived keys are inserted only where no exact name is registered yet. A derived key from an earlier archive can
  therefore take a name a later archive has exactly. Kept, since the first archive's name is the rule already.

## Not verified
- The Linux port build wasn't run here (no cmake; the sandbox's `windows.h` shim lacks the Win32 calls). The edited
  code has no errors of its own in a syntax pass, but a real build and a game run are still needed.

## Next
- Build all platforms (`gates`); check a model whose BTX is 4096 to 8192 and one with a long name in the game.
- ASTC sRGB decode, if the colour shift is visible.
