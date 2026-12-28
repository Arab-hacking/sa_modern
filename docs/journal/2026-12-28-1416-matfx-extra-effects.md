# MatFX: the exporter's own effects (7, 8, 9) read, and the terrain's base texture

The reference is a separate map viewer for the same `.mod`/`.btx` data (its
`rwformat.cpp`'s `readMaterialMatFX`, `formats.cpp`'s `decryptMod` / `loadBtxFile`,
`render.cpp`'s `MODEL_FS`). It reports one thing these models do that ours didn't:
a terrain material keeps **no texture of its own** — the five layer textures live in
MatFX effect **9**, in the order red, green, blue, alpha (the ground's base picture)
and the mask, each behind a float that says how much of the layer the blend takes.

## Done (`src/RenderWare/plugin/matfx/rpmatfx.c`)

- The block of effects beyond the SDK's (7 to 10) now dispatches **by the effect's own
  type** instead of only handling 10:
  - 7 — BR's emissive: a present flag and one texture;
  - 8 — a shader description the game doesn't read: 13 bytes skipped;
  - 9 — the terrain's five slots: `RwStreamReadReal` + `_rpMatFXStreamReadTexture` per
    slot, counted by index, so an empty slot doesn't move the ones after it;
  - 10 — the generic dictionary, unchanged.
- The base texture is promoted from an effect's slots when the material's own chunk has
  none (effect 9: the alpha slot, else red, green, blue; effect 7: its own texture),
  through `MatFXPromoteBase` / `MatFXReleaseTexture`: the material takes a reference of
  its own, ours is released, and the missing-assets checker is never promoted or freed.
- Two passes are walked (`slot < 2`), bounded by the chunk's own end, so a material whose
  mask word names something else still starts its next chunk where it should. The same
  four types are also accepted inside the SDK-mask switch: the viewer reads effects by
  type and ignores the mask word, so a material with an SDK-looking mask and a type-9
  pass must not desynchronise the rest of the DFF.
- The layer floats are read but not kept: nothing in the engine blends the layers by the
  mask yet, so only the base picture has a consumer.

## Learned

- `.mod` needs no porting: `CStreaming`'s `DecryptModel` (streaming.cpp) already has the
  same 28-byte header, magic `0xAB921033`, TEA with 8 rounds, delta `0x9E3779B9`, the same
  four keys, `0x800`-byte blocks and the same tail handling (the viewer's own count is
  `header[2]`, the number of encrypted blocks, not a size division — ours takes the same).
- `.btx` needs none either, and ours is ahead: `TxdLoad.cpp` decodes ASTC on the CPU and
  transcodes to DXT1/DXT5/8888, handles BR's mislabelled ASTC block size from the first
  level's stored size, pads/unpads unpadded rows and resamples NPOT sizes; the viewer only
  parses the header and hands the blocks to the driver. One rule of the viewer's we lacked
  is added: `btxFlags & 0x0C` means plain pixels whatever `glType` says, so a zero
  `glType` under those bits is byte pixels, not a compressed format.
- So the whole gap is the terrain's five slots and the 4-layer blend, not the containers.

## Verified

- `gcc -fsyntax-only -std=gnu99` on `rpmatfx.c` → exit 0. `TxdLoad.cpp` can't be
  syntax-checked here (its platform headers want the port's include order).
- Nothing is run: there's no game data (no `.mod`, `.btx` or `.bpc`) and no build in this
  environment. The next check is the user's rebuild on the real archives.

## Next

- The blend itself: base A, then B, G and R mixed over it by the mask's own channels
  (`mix(res, cX, wX)` with the mask's alpha channel only when the `.btx` has one), layers
  tiled per landscape cell and the mask taken once per cell. That is a renderer change
  (RWMBR shader plus the pipeline that binds five textures), so it's a step of its own.

## The slot's flag: the exporter's effect 9 has none (added 15:20)

`_rpMatFXStreamReadTexture` reads a `RwBool` "present" word before the texture's chunk. The SDK's own files do have it;
the exporter's effect 9 does not: the reference's reader takes a float and then the chunk (`rwformat.cpp`, case 9), and
the models' bytes show it — `06 00 00 00` (rwID_TEXTURE) where the flag would be. Read as a flag, that 6 says "present",
the chunk search then starts at the length word, finds `type = 0x48`, and skips 0x1803FFFF bytes: past the end of the
stream, `MatFXMaterialStreamRead` fails, `_rpMaterialListStreamRead` fails, and the whole model is lost — so the tiles
vanished rather than merely losing their pictures. Effects 1, 2, 4 and 7 do carry the flag (the same reader's cases
1/2/4/7), so only the layer slots needed the new shape.

`ReadExtraTexture` tells the two apart by the first word: `rwID_TEXTURE` means the chunk's type has just been read and
its header's rest follows (`_rwMark`'s length and library id, babinary.c), another non-zero word is the SDK's flag (the
chunk is found whole), and 0 is an empty slot. Effect 9's five slots and effect 7's one texture both read through it.

`MatFXPromoteTexture` also lost its `RwTextureAddRef`: `RpMaterialSetTexture` already takes a reference of its own
(`world/bamateri.c`: `texture->refCount++`), so each promoted texture was keeping its rasters alive for good.
