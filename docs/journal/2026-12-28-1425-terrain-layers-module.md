# Landscape layers: the weights a mask gives, the four blends, and the shader that runs them

The step before the renderer: a landscape material is MatFX effect 9 (five slots — red, green, blue,
alpha and the mask, read now in `rpmatfx.c`), and what's left is how the mask weighs them where it is
drawn. That arithmetic is worth having apart from the GL: it's what the acceptance frames are judged
against ("grass on sand, not the other way round"), and it can be pinned by tests here.

## Done

- **`src/Game/Pipes/TerrainLayers.h/.cpp`** — no GL, no engine state:
  - `TerrainLayerWeightsFromTexel` — a mask texel's four weights in 0..1. A `.btx` without an alpha
    channel gives **no** alpha weight: its fourth byte is opaque filler (255), not "all of the base",
    which is the viewer's rule too (it reads `btxFlags & 0x02`).
  - `TerrainLayerBlend` — the viewer's four blends, by the same formulas: 0 the weighted mean divided by
    the weights' sum (`0.02` floors it, else the base), 1 the layers one over another from red up to the
    base, 2 **the default**: the base alpha, then blue, green and red over it, 3 the inverted weights.
  - `TerrainLayerFragmentSource` — the fragment shader for these materials in RWMBR's own dialect (GLSL
    ES 1.00, the builder's `Out_Tex0` / `Out_Color` varyings, `Diffuse` as the base layer's sampler):
    five samplers, the weights from the mask's own channels, layers repeated `TerrainTile` times over the
    cell and the mask once per cell, `res * Out_Color.rgb` at the end as every material has.
- **`port/linux/tests/terrain_layers.cpp`** plus its CTest target — the weights (including the no-alpha
  case), each mode's edge cases (a red-only mask is the red slot's layer, a black mask is the base, equal
  weights are the mean, all-inverted is finite black), 512 random masks per mode staying inside the box
  the four layers span, and the shader's text naming the uniforms and formulas the tests just checked.
- `ide/vs2025/gtasa.vcxproj` and its `.filters` list the new unit.

## Learned

- **The `float` before each of the five slots is not a weight multiplier in the viewer.** It's read into
  `Material::layerParam[5]` and printed by `mod_read` / `MV_DBG_LAYERS=1`, and that's all: `grep layerParam`
  finds it in `rwformat.cpp` (read), `formats.cpp` (copied to the model) and the utilities' print, never in
  `render.cpp`'s uniforms. The values are 1.5 on the red slot and 1.0 on the rest of a landscape model,
  which looks like a strength an exporter once had, but the data that would show what it means (a mask whose
  red channel is saturated where the red layer should be only 2/3 in) isn't in the archives here.
  Ours reads and drops it (`ReadExtraLayers`), so nothing pretends to use it.
- The viewer's `landOrders()` (which mask channel feeds which slot) is a *debug* cycle of all 24
  permutations; the one it starts with — and the one its comment calls main — is alpha→A, blue→B, green→G,
  red→R, which is simply the channels by name. That's what the module does; no permutation switch is needed
  in the engine.
- Naming: `TerrainLayerBlend` as both the enum and the function doesn't compile (`-Wall` caught it in the
  test build), so the enum is `TerrainLayerBlendMode`.

## Verified

- `g++ -std=gnu++17 -Wall -Wextra` on the unit and its test, then the test: **6181 checks, 0 failures**.
  (The sandbox's `dma.h` needs `-D__int64='long long'`; the port's own build has the compiler's spelling.)
- The shader is **not** compiled: there's no GLSL validator here (`glslangValidator`, `glslc` absent) and no
  GL context in the tests. Its formulas are the tested ones line for line, and the strings its checks look
  for are in it; a driver's opinion comes with the renderer step.
- Nothing is run in the game: no `.mod`/`.btx`/`.bpc` data here.

## Next

- The renderer step, behind a key or a config line with the old path as the fallback: bind the five
  textures for a material that has them (the layer set `rpmatfx.c` reads and currently releases), add
  `SHADERFLAG_TERRAINLAYERS` to `RQES2ShaderBuilder.cpp` with this source appended, a pipeline that sets
  the mask's samplers and `TerrainTile`, and the acceptance frames: a landscape frame beside the game at
  the same point, plus a frame with an artificial mask of pure R/G/B/A squares to see that channel 0 really
  is the red slot's layer.
