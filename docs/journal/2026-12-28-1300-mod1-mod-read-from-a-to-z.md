# 2026-12-28: a .mod read from A to Z - the whole MatFX menu, and the container checked against the reference

Asked for: "полностью повтори чтение .mod файлов и btx, от а до я, полностью", with the reference attached again - the
1.8.8 sources plus a new `ЧТЕНИЕ_MOD/` (README, example output, and a `mod_read` utility over `formats.cpp`/`rwformat.cpp`).

**Learned** (the reference's own reading of a `.mod`, `ЧТЕНИЕ_MOD/README.md` + `formats.cpp`/`rwformat.cpp`)

- The container is a DFF behind TEA: 28-byte header (`0xAB921033`, the DFF's length, the number of `0x800`-byte blocks
  at the front that are encrypted), 8 rounds of delta `0x9E3779B9` with four keys, little-endian v0/v1. The tail past a
  declared length isn't data; a block count past the data's is clamped to the whole blocks there are.
- Inside is the ordinary DFF: Clump, FrameList, GeometryList, Atomic. Geometry counts and `numTexCoordSets` are in the
  struct's flags (bits 16-23, `TEXTURED2`/`TEXTURED` when zero), bit 24 is native geometry, whose triangles live in the
  BinMesh plugin (0x50E) instead of the stream - the exporter writes some of both.
- A material says `textured = 0` and keeps its texture in the plugin list: MatFX `0x120`, which is `[u32 effectsType]`
  then two slots of `[u32 type][data]`. The exporter's types: 0 none, 1 bump (`f32`, `present+texture`, `present+texture`),
  2 env (`f32`, `int32`, `present+texture`), 4 dual (`int32`, `int32`, `present+texture`), 7 emissive
  (`present+texture`), 8 thirteen bytes of shader settings, 9 the five landscape layers (`f32` + `present+texture`, five
  times), 10 the generic dictionary of nine lists.
- The five layers are positional: slot 0 weighs red, 1 green, 2 blue, 3 is the base the rest go over, 4 the mask. An empty
  slot keeps its place, and the `param` before each texture is written by the exporter but used by nobody. The reference
  says the same five sit in the dictionary of other models as `landscapeMapR/G/B/A` + `landscapeMask`, which is the order
  the port had already taken from the names.
- Where the base picture comes from, in the reference's order: the material chunk, then the dictionary's
  `diffuseTex`/`albedoTex`/`baseColorTex`/`colorTex`/first slot/`textures2`, then `landscapeMapA`, then the five layers,
  then the best effect texture (bump 30, dual 40, layers 50+, env 70, emissive 80, normal map 90).
- The reference also reads `opacityMode`, `isTwoSided`, `billboardMode`, `pbrEmissive` with `emissionColor`/`strength`
  and `materialName`/`pbrTerrain` out of the dictionary, and it skips nine named slots outright (`normalsTex`,
  `roughnessTex`, `metalnessTex`, `aoTex`, `reflectanceTex`, `heightsTex`, `translucencyTex`, `interiorsTex`,
  `landMaskTex`).

**Done**

- `rpmatfx.c`: the exporter's plugin is now read whole - both slots, types 0/1/2/4/7/8/9/10 - instead of only the generic
  dictionary, and the material's picture comes from the best-ranked texture the effects name when neither the dictionary
  nor the layers gave one (`TakeMatFXEffectTexture`, `ReadMatFXExtraEffects`). Type 9 is `ReadMatFXLayerMaterial`: five
  positional slots into `MatFXTerrainTexture(slot3, slot2, slot1, slot0, slot4)`, so a model whose layers are only there
  now gets the same blended ground as one that keeps them in the dictionary, and its base layer when there's no mask.
  Type 8 is skipped by its thirteen bytes, and a type with no known layout stops the slot walk and says its number once.
- `port/linux/tests/mod_decrypt.cpp`: the container against the reference's own `decryptMod` (ported verbatim into the
  test), on ten files - the packs' 10-block shape, no blocks, a block count past the data's, a declared length past the
  file's and short of it, a length that isn't a block's multiple, a five-byte DFF, a DFF with no magic, a file shorter
  than the header, and a header alone.
- `port/linux/CMakeLists.txt`: `mod_decrypt_test`, with `streaming.cpp`'s decryption written out as a source of its own
  (from `#define MOD_MAGIC` to the comment after it), as the BTX section already is.
- `docs/mod-files.md`: the A-to-Z write-up - container and TEA with the code side by side, the DFF's chunks, geometry
  flags and BinMesh, the material's struct and `textured = 0`, the MatFX menu table, the dictionary's nine lists and the
  names the port uses, the five layers and their order, the base-picture priority chain, where names come from, what to
  log when something isn't found, and a checklist.
- `docs/btx-textures.md`: its material section now says both readings of the five layers are read (the dictionary's names
  and effect 9's positions), instead of saying effect 9 is skipped.

**Tested**

- `mod_decrypt_test`: 10 checks, 0 failed - the port's `DecryptModel` and the reference's `decryptMod` agree byte for
  byte on every file, including the clamps and the files that aren't encrypted at all.
- `btx_blend` still 34 checks, 0 failed; `ctest -R "mod_decrypt|btx_blend"` 2 of 2 passed.
- `gcc -std=gnu99 -fsyntax-only` on `rpmatfx.c` clean (the new readers are C89-shaped: declarations at block starts).

**Decided**

- Effect 9's reading is the reference's, positions and all; the `param` stays unused, as in both readers, and a slot the
  material doesn't have keeps its place rather than shifting the rest.
- The effect textures are candidates with the reference's ranking, not immediate replacements: the dictionary's base and
  the layers' picture still win where they exist (`MatFXPromoteTexture` only fills a material that has no picture).
- `opacityMode`, `isTwoSided`, `billboardMode` and `pbrEmissive` are read by the reference and not applied here: the
  port's blending comes from the texture's alpha (entry `btx7`) and its culling from the material's render states, which
  is a piece of the renderer rather than of the reading. Said in `docs/mod-files.md` where the keys are listed.
- The container's reader is left as the port has it (decrypt in place, zero the tail): its output is the same DFF the
  reference returns, and the test now says so instead of a comment.

**Next**

- The user's rebuild: a model whose ground was one flat texture because its layers sat in MatFX 9 should now blend like
  the dictionary ones; if a material still comes out untextured, the log's `matfx:` lines name the effect number or the
  slot.
- Not done, and the reference has it: the dictionary's `opacityMode`/`isTwoSided`/`billboardMode` as render states, and
  `pbrEmissive`'s colour and strength. Both are renderer work, not reader work.

**Added 13:17** — "текстурка не загрузилась": the reader had no way to say what it saw, so a material's whole shape is
now one line in the log, once per distinct one, and the three places a picture can go missing say why.

- `matfx: a .mod material: effects N, slots A/B, picture "name"` (or `(none)`) — `MatFXReportMaterial`, at the end of
  `ReadMatFXExtraEffects`. A model whose `effects` word isn't 7 to 10 never reaches it, which is itself the answer for a
  `.mod` material that came out grey.
- `matfx: five layers, R G B A(base) mask: grass - rock sand.txt -` — `MatFXReportLayerSet`, one line per distinct set of
  the five slot names, an empty slot as `-`. No blend without a mask, and this says whether the mask is there.
- `btx: the texture archives aren't open (textures\*.bpc?), so NAME and every other name a model asks for can't be found`
  — `FindArchiveTexture` used to return NULL silently when they weren't open, which is the one failure that named nothing.
- Checked, and not the bug I first suspected: `RpMatFXMaterialFlags` is an enum 0 to 6 (`rpMATFXEFFECTDUALUVTRANSFORM` is
  6, `rpMATFXEFFECTMAX` 7), not a bitmask, so an SDK material can't carry 7 to 10 and the branch can't take one.
- Also checked: the exporter writes a Texture chunk the SDK's reader reads as it is (STRUCT with `filterAddressing`, then
  two STRING chunks), and a name that isn't found comes back as NULL from `RwTextureRead`, not as a blank texture - so
  "no texture" is a name that missed, not a picture that failed to decode.

**Added 13:52** — the user's model is there and grey, same `lnd_…` pack as before, so the parse got through and the names
are what missed: either the block never took the exporter's path or nothing answered to the five names.

- Found the one place the port could have that wrong on its own: it entered the exporter's path on the word in the
  effects' place (`7` to `10`), where the reference never looks at that word at all (`(void)effectsType`) and goes by the
  slots. The SDK's own effect values are `0` to `6` (`rpMATFXEFFECTDUALUVTRANSFORM` is `6`), the exporter's are `7` to
  `10`, so the first slot's type decides: a file that wrote something else in the word now takes the path too, and a
  `matfx: the effects word is N, which isn't the exporter's, but the first slot is M` line says so once.
- Ruled out by reading, so nobody looks there again: the material's texture is read only when `textured` is set, in the
  reference and here alike (no misalignment); the effect values are not a bitmask; the plugin list is an EXTENSION chunk
  in both; a Texture chunk is STRUCT + two STRING chunks in both, and the strings are under the 128-byte buffers; the
  archives store names without their `.btx`/`.bpc.tmb` extension, so `FindFile("t_beachsanda")` matches `t_beachsanda.btx`;
  a name that misses comes back from `RwTextureRead` as NULL, not as a blank texture.
- `matfx: the dictionary's slots: diffuseTex=t_a landscapeMapR=(missing) landscapeMask=t_m` — one line per distinct set,
  the file's own names beside what each came out as (`ReadGenericMaterial`'s trace).
- The reference's own `ЧТЕНИЕ_MOD/README.md` names the shape to expect from this pack: `MatFX type 9`, `R  t_nn_grass_a`,
  `G  t_lnd_grassgreen_a_s`, `B  t_lnd_sandrocky_a_m`, `A  t_beachsanda`, `маска t_lnd_m_grl_1091`, base `t_beachsanda`.
  So a `five layers …` line from the port should read those five names, and if it reads `- - - - -` the block never got
  there, which the shape line above it answers.

**Added 13:37** — the user sent sources again (`Game.txt` = a zip of the project's `Game/`, `MapViewerCpp-исходники-1.8.8.txt`
= the viewer one version on, `ТЕКСТУРЫ_РАЗБОР.md` = its own history of the texture fixes) and said: the code that reads
`.mod` and BTX correctly is in them, copy it into ours.

- Read all three. The viewer's `.mod` reading is the code this branch already carries: 1.8.8's `rwformat.cpp`/`formats.cpp`
  differ from the 1.8.8-predecessor by **one** thing, a removed unused `layerParams` copy. So there is nothing left of the
  `.mod` reader to port, and the shapes match what `MatFXMaterialStreamRead`/`ReadGenericMaterial` now do.
- `Game/` isn't the reader: it's the plain upstream game's source, whose BTX path is `BrCache::`/`BrMobile::` from
  `port/windows/brcache/` — and that folder is **not in the zip** (846 entries, all under `Game/`). So the piece the user
  means by "reads btx correctly" wasn't uploaded; asked for `port/windows/brcache/` (Cache.h, Cache.cpp, and what else
  `BrCache::` needs).
- What *was* copyable, and was a real hole: the reference reads the pictures from **files** — `textures/*.btx` — first
  (`ТЕКСТУРЫ_РАЗБОР.md`'s table, `Dataset::open(root + "/textures", ".btx", ...)`, and `BpcFolder::findTexture` appending
  `.btx` to a name). The port read only the `textures/*.bpc` archives, so a set that ships the loose files had no
  texture at all, and said nothing. Now (`TxdStore.cpp`): `ReadTextureFile` asks the archives, then the loose
  `textures\<name>.btx`; `ReadPictureChunk` decodes either into the chunk a TXD has, and the picture thread takes it by
  name; `ReadBtxBlend` reads each of the five the same way; `TextureFileExists` (archives or a loose file) is what the
  terrain blend tests before it makes one; `ArchiveTexture` carries its own name, so a texture that is a loose file logs
  and unloads like any other.
- Also fixed while there: `ArchiveTextureName` would have indexed the archives with -1 for a loose texture.

**Added 13:55** — the user says `textures/` holds **only `.bpc`** archives and that `port/windows/brcache` isn't needed. So
the reading of the archives themselves is what has to answer, and two things in it could pass a whole set over in silence:

- `CBpcFolder` only kept entries that **end with the kind's extension** (`.btx`). An archive whose entries are plain names
  (`t_lnd_x`) had every one of them passed over, `files` came out empty, `Contents::Open` returned false, and every lookup
  after that failed with nothing said. An entry with no extension at all is now taken as the archive's own kind, and its
  name is the name (an entry that has the extension loses it, as before).
- the folder's own failures said nothing: `Open` returns false both when the folder isn't there and when it holds no
  `*.bpc`; `AddArchive` gave up on an archive without saying which entries it had understood. All three say now, once each:
  `bpc: the folder textures isn't there, so it has no .bpc archives`, `bpc: textures has no .bpc archives`, and
  `bpc: textures\br_common.bpc gave no textures of kind .btx (its entries look like "?")`, the first name it passed over.
- Asked for `sa_modern.log`: it already holds, at start, `bpc: N .btx files in M archives of textures` (or the line above),
  and the log now also holds every name a `.mod` material asked for, so the file answers all the open questions at once.
