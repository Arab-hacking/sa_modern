# 2026-12-27: the BTX alpha flag, and a terrain's layer slots — the texture reading of ТЕКСТУРЫ_РАЗБОР.md

Asked for: fix the BTX reading as the user's own summary of a sibling program says (`ТЕКСТУРЫ_РАЗБОР.md`, an
external viewer's history of the same asset packs), textures only — not the models' side of it.

What that summary says about reading these files, against what this port already did:

| The summary | Here, before this entry |
|---|---|
| file = `u32 btxFlags` + KTX 1.1 header + levels | the same (`ReadBtxHeader`) |
| ASTC 6x6 `0x93B4`, DXT1/3/5, ETC1/ETC2, PVRTC; plain RGBA8/RGB8/4444/565/5551 | all decoded in software (btx2, btx3) |
| a name can be in three archives (`.bpc`, `.dxt.bpc`, `.astc.bpc`); archive names are lower case | `CBpcFolder` lower-cases on insert, the first archive of the rank wins (btx1) |
| an alpha channel is flagged by bit `0x02` of `btxFlags` | read into the header and then thrown away: the pixels alone decided (btx3) |
| a zero alpha channel is what ASTC/DXT5 writers leave on opaque pictures; it made the model vanish | the same hole was open here: an all-zero channel made the chunk DXT5/8888, which the game blends, so the picture drew away |
| one bad file must not spoil a whole format | nothing is rejected by format here (everything is decoded in software), so nothing to split |
| texture cache: no double queueing, eviction resets the tries, near-first order | `CTxdStore`'s archive textures already do this in its own way (btx5) |
| a hover panel with each slot's state, `F8`/`F9` dumps | this is the viewer's UI; the game's is its log |

**Done**

- `TxdLoad.cpp`, `BtxDecode`: the BTX alpha flag now settles the one case the pixels can't. A channel that is zero all
  over is a writer's "no alpha" and the chunk is made without alpha (DXT1, 888), **unless** bit `0x02` claims one, in
  which case it is kept (an overlay). An all-255 channel and any channel with real transparency are as before: all
  opaque needs no blending, and alpha the flag denies still draws, because a fence or a leaf with holes must keep them.
  The scan stops as soon as neither channel is uniform.
- `rpmatfx.c`, `ReadGenericMaterial`: the terrain material's slots are read: `landscapeMapA` becomes a base-texture
  candidate (after the diffuse/albedo ones, before the second texture list and `layer0`), and `landscapeMapB/G/R` and
  `landscapeMask` are recognised and skipped — the game draws one picture a material, so the first of the four ground
  layers is the one it can use, and the weights (`landscapeMask`) must not be mistaken for a base.
- `rpmatfx.c`, diagnostics: a texture-slot name no reader here takes is printed once (`matfx: a material's texture
  slot "…" isn't one this reader takes`, the first eight distinct names), and an exporter effect with no reader (7 to 9)
  is printed once by number. That names what the packs actually hold — the next log says where a material's picture
  lives if it still draws untextured.

**Learned**

- The summary's own order of causes matches this port's: the white ground stopped being a BTX reading problem after
  btx4 (the files are all accepted). What is left of it is which of a material's slots a picture comes from, which is
  `rpmatfx.c`'s business, and the ground's four layers drawn as one picture, which is the renderers' business.
- The summary's alpha flag is not a substitute for looking at the pixels: its program used the flag only to enable an
  alpha test, and btx3's data showed textures whose flag denies alpha while the pixels have holes. So the flag is used
  where the pixels are silent (a zero channel), and the pixels elsewhere.

**Decided**

- Not ported from the summary, with the reasons: the four-layer blend of the terrain (a shader change in D3D9, OpenGL
  and Vulkan, and the mask the ground's shader samples — this port has no terrain shader of its own); the per-file
  format blacklist (nothing is refused by format here); the viewer's cache and hover panel (`CTxdStore` has its own
  cache, the log is this port's panel).
- Picking another archive's copy of a name when the first doesn't decode (the summary's variant fallback) was left out:
  `CBpcFolder` keeps one file a name, and storing the other copies would put a name in the streaming image more than
  once. A damaged first copy is named in the log by `bpc:`/`btx:` lines instead.

**Tested**

- The BTX section of `TxdLoad.cpp` taken verbatim into a host harness (the way btx2 to btx4 were), against synthetic
  plain RGBA8 files: 11 checks, 0 failed — all-zero alpha without the flag is opaque, with the flag it is alpha;
  all-255 with the flag is opaque; a varying channel is alpha either way; small textures stay plain 888/8888; a
  one-level file still gets its chain down to 1 x 1 and the chunk's size is its header plus those levels' blocks.
- `rpmatfx.c` passes `gcc -fsyntax-only` with the RenderWare headers. Not built: this sandbox has no CMake and none of
  the port's libraries, so neither the full `gates` build nor a run of the game was possible. Not tested on the user's
  Windows/BR data either.

*(Added 09:24: the four-layer blend left out in **Decided** above is done, as one blended texture rather than a
shader, in [btx8](2026-12-27-0924-btx8-terrain-four-layers-as-one-texture.md).)*

**Next**

- The user's rebuild, and their log: the new `matfx:` lines name the texture slots and the effect numbers their packs
  use. If a terrain's slots arrive under an effect 7 to 9 (whose layout isn't read here), the log says which number and
  reading it is the next piece of work. If they want the ground's four layers blended rather than its first one drawn,
  that is a renderer change of its own.
