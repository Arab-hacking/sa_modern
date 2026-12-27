# 2026-12-27: terrain materials blend their four layers by the mask

## Done
- `ReadGenericMaterial` (`src/RenderWare/plugin/matfx/rpmatfx.c`) keeps the texture slots landscapeMapA, landscapeMapB,
  landscapeMapG, landscapeMapR and landscapeMask. With any of them present, it asks `TerrainSplatTexture` for one texture
  and uses that as the material's; without them, the old choice (diffuse, albedo, the second list's first) stands.
- `BtxTerrainSplatChunk` (`src/Game/RwStuff/TxdLoad.cpp`) reads the full pictures of the layers and the mask from
  textures/'s archives (not the grey stand-ins), blends them per pixel, and writes a 512 x 512 chunk.
- `TerrainSplatTexture` (`src/Game/RwStuff/TxdStore.cpp`) caches one texture per set of names.

## Learned
- The blend is done on the CPU, not in a shader. The render queue has shaders for GL ES 2, Vulkan and Metal, and the
  Vulkan one is compiled to SPIR-V with glslc in the nix shell, which isn't here. A blend in four shaders couldn't be
  built and checked here, and a CPU blend works on every renderer as it is.
- The per-file rejection the other tool does has no counterpart here: `CanVideoCardDoDXT` is always true, and a bad BTX
  only fails its own texture.

## Decided
- Mask channels R, G, B, A weigh landscapeMapA, B, G, R in that order (the order the slots are listed in).
- Layers repeat 4 times across the chunk. The material doesn't say the repeat, so this is a guess.
- A layer that can't be read gives its weight to the first one that can. A material with no readable layer keeps the old texture.
- 512 px and no mip chain: distant ground will alias.

## Not verified
- The channel order, the repeat count and the look on a real map: no build run, and no game files here.
- The loading cost of baking on the main thread at model load.

## Not done
- Six loading threads, forward preloading and a wider unload radius: those belong to the other tool's streaming, not to
  this repository's CStreaming. The hover panel isn't in this game either.

## Next
- Compare a lnd_* material's baked texture with the game's look, and adjust the repeat and channel order.
