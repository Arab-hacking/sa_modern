# 2026-12-27: the ground's four layers, blended by their mask — as one texture, not a shader

Asked for: the terrain's four landscape layers blended by its mask (ТЕКСТУРЫ_РАЗБОР.md's §1, "the main mistake"), in the
renderers. The entry before this one had left it out as a shader change; this is that change made the other way.

**The observation that makes it a texture.** The Android build's terrain shader samples all five textures with the same
`vUV` and weights them by the mask's own channels:

```glsl
vec4 w = texture(uTexMask, vUV);  base = cA * w.r + cB * w.g + cG * w.b + cR * w.a;  base /= sum;
```

Every one of the four layers and the mask is a texture that wraps, so all five are period 1 in u and v: the blend is a
plain function of the texture coordinate, and a blend made once on the CPU - a picture whose texel at u is
`(Σ w_i(u) c_i(u)) / Σ w_i(u)` - gives the same pixels as the shader for every u. It's then an ordinary texture: mips,
filtering, DXT, the vertex colour the material multiplies by, all untouched, and **one** path that D3D9, OpenGL and
Vulkan already draw. No shader variant, no per-material uniforms, no pipeline state, nothing for the Vulkan SPIR-V table
to be made again for.

**Done**

- `TxdLoad.cpp`/`.h`: `BtxDecodeLevel0` (a BTX file's first level as 8-bit RGBA, taking the same level sizes `BtxDecode`
  accepts) and `BtxBlend`, which decodes up to four layer files and the mask, samples all of them bilinearly with wrap at
  the biggest of their sizes (capped at 1024), weights layer A/B/G/R by the mask's r/g/b/a, divides by the sum of the
  weights (with the shader's 0.02 threshold: below it the mask has no weight and layer A alone stands), and writes the
  same native texture chunk `BtxDecode` writes - DXT1 with mips for a big picture, 888 for a small or odd one. A layer
  the material doesn't have (or whose file can't be read) draws as layer A, so its weight changes nothing.
- `rpmatfx.c`/`rpmatfx.h`: the generic material's `landscapeMapA/B/G/R` and `landscapeMask` are kept instead of skipped,
  and `RpMatFXSetTerrainBlendCallBack` (new, the SDK has nothing like it) lets the game answer a terrain material with
  the blended texture, which then takes priority over every other slot. No callback (a game with no texture archives),
  no mask, or a NULL answer: the material keeps its first layer and everything else is as before.
- `TxdStore.cpp`/`.h`: `CTxdStore::FindTerrainBlendTexture` makes that picture the same way the archives' textures are
  made: a stand-in at once (the first layer's **preview**, so the ground is its own colour immediately rather than grey)
  and the real chunk from the existing `ARCHIVE_TEXTURE_THREADS` threads, swapped in by `UpdateArchiveTextures` as any
  other texture's picture is. A blend is cached under a name of its own (`lndblend:<mask>|<layer A>`, a colon no archive
  file has), so every material with those five shares one, and it counts in the memory budget and is let go by
  `RemoveUnusedArchiveTextures` like the rest. `ReadBtxBlend` is the threads' job; the callback is set in
  `CTxdStore::Initialise`, and the archives must hold the mask and the first layer or the answer is NULL (a material
  then keeps a whole texture rather than a stand-in that would stay one).

**Decided**

- Not a shader: a terrain shader per renderer would need the five samplers, a pipeline of its own and, on Vulkan, the
  SPIR-V table made again (`tools/vkspirv.py`); the texture path needs none of it and cannot make two renderers differ.
  What it costs is memory (a DXT1 512 x 512 with its mips, ~175 KB, once per mask) and a worker-thread blend of 20-30 ms
  a terrain picture, off the frame.
- The blend is at the biggest source, so layer A's 512 is kept while the mask's 256 and B/G/R's 64 are upsampled - the
  same detail the shader would sample. Capped at 1024.
- Only a material of the exporter's generic kind (effect 10) is read this way: effects 7 to 9 still have no reader (the
  entry before this one's `matfx:` lines name any that appear).

**Tested**

- The BTX section of `TxdLoad.cpp` taken verbatim into a host harness: 22 checks, 0 failed. The 11 from the entry before
  this one, then the blend's: a mask weighting one channel picks that layer exactly; two or four weight a mean; an empty
  mask is layer A; a missing layer B gives its weight to A; the mask's two halves pick different layers across the
  picture; 64 x 64 comes out DXT1, opaque, seven levels, and the chunk's size is its header plus those levels; no first
  layer means no blend and a reason.
- `TxdLoad.cpp`, `TxdStore.cpp` and `rpmatfx.c` pass a syntax-only compile with their own headers (`gcc`/`g++`, the
  Linux port's compatibility header; the port's `windows.h` needed a scratch patch for the x86-64 `LONG` overloads,
  which is this sandbox's, not the repo's).

**Next**

- The user's rebuild: a terrain material's ground should now be its four layers blended. The log says which textures
  were blended (`btx: the texture lndblend:… unpacked first`) and, if the packs' slots arrive under an effect 7 to 9,
  that effect's number.
- Not seen on real data: whether the packs' ground materials use these slot names at all, and whether their tiles' UVs
  tile the layers the way the shader's one `vUV` implies. Both are answered by the first log, and by a dump of one
  `lnd_*.mod` if the ground still looks wrong.
