# 2026-12-28: the BTX file read the way the reference reads it, and the ground blended the way the game does

Asked for: the reference program's own sources (MapViewerCpp 1.8.8 - `ЧТЕНИЕ_BTX/` and `СМЕШИВАНИЕ_ТЕКСТУР/`) were
attached, with "обьясни подробно и код как надо правильно читать btx файлы, и смешивать их, повтори в точь в точь чтение
btx": explain, in detail and in code, how a `.btx` is read and how its layers are blended, and make the port's reading
match the reference exactly.

**Learned** (the reference's rules, `ЧТЕНИЕ_BTX/btx_read.cpp` + `README.md`, `ИСХОДНИКИ/src/formats.cpp`):

- The container is `u32 btxFlags` + a KTX 1.1 file, nothing else: signature `0xAB "KTX 11" 0xBB`, endianness
  `0x04030201`, then `glType`(+0x10) `glFormat`(+0x18) `glInternalFormat`(+0x1C), size (+0x24), faces (+0x34),
  levels (+0x38, 0 means 1) and key/value bytes (+0x3C); levels follow, each `u32 imageSize` + data, padded to 4.
- `btxFlags & 0x02` is alpha, `btxFlags & 0x0C` (or a non-zero `glType`) is the plain path. The reference gates on both.
- A level's size: compressed `ceil(w/bw) * ceil(h/bh) * blockBytes`; plain `align4(w * px) * h`, px 4/3/2 by
  `glType`/`glFormat`. The step through the file is by the *stored* size (`4 + align4(stored)`), the bytes taken are the
  computed ones; a short level 0 is a refusal, a short later level stops the chain. Width/height 1..8192, faces 1,
  levels <= 16.
- ASTC's 14 block sizes come in two ranges, `0x93B0..0x93BD` and `0x93D0..0x93DD`, 16 bytes a block whatever the size.
- The blend: the shader's mode 2 - `res = cA; mix(cB,wB); mix(cG,wG); mix(cR,wR)` - is "как в игре" and the default since
  1.8.7; the summed average (its mode 0) is what the author calls the ragged spots, because a mask that is 5 of 255 blows
  its noise up to a whole layer. `uLandTile` is 8 (layers) and the mask is read once (`vUV`), which is the repeat this port
  already shipped.
- The channels: the reference's renderer default is `landOrders()`'s `{3, 2, 1, 0}` for A/B/G/R - the letter of a layer is
  the channel that weighs it, which is what the port took from the pack's names in `btx9`. (`rwformat.cpp` also has a
  positional reading of MatFX effect 9 - slot 0 is red's layer - which agrees on the data it was checked on.)

**Done**

- `TxdLoad.cpp`, the reader: `KTX_MAX_TEXTURE_SIZE` 4096 -> 8192; levels over 16 refused; the plain path picked by
  `btxFlags & 0x0C` as well as by `glType`; `0x83F0` taken as BC1 (the reference has it beside `0x83F1`/`0x8C4C`); a plain
  picture named only by its internal format now takes `0x8058` as RGBA (the reference's rule) beside the `0x8051`/`0x1907`
  RGB it already took; a plain level the file ends at is accepted at its unpadded size in `BtxDecode` too, not only in
  `BtxDecodeLevel0` (they disagreed on the last level of a file).
- `TxdLoad.cpp`, the blend: the summed average and its `BTX_BLEND_EMPTY_WEIGHT` are gone; the picture is layer A with B, G
  and R mixed over it by the mask's channel of their letters, `mix` done in 8-bit with `(below*(255-w) + layer*w + 127)/255`
  and a weight of 0 skipped. The mask's alpha no longer weighs anything (A is the base), so the "no alpha in the mask" case
  needs no code either.
- `docs/btx-textures.md`: the write-up the ask wanted - the container field by field, the level-size rules with their
  formulas and code, the format table, what the port makes of a read file, the material's five slots, the channel letters,
  the four formulas with the game's one, the repeat and the cost, and a table of every place the port deviates and why.
- `port/linux/tests/btx_blend.cpp`: `ReferenceLoad()` - a port of the reference's `load()` - and 17 reader checks that run
  each synthetic file through both readers and compare the verdicts (`CompareWithReference`), including the ASTC label
  the packs lie about and the two places the port deliberately takes a file the reference refuses. The blend's all-four
  case now expects the shader's answer, layer R on top.
- `TxdLoad.h`: the blend's contract says mode 2 and the letters' channels.

**Tested** (BEFORE / AFTER; the harness builds the BTX section straight out of `TxdLoad.cpp`)

- BEFORE: the section with this entry's reader rules and the old average put back - 6 of 34 checks fail: `0x8058` named
  only by the internal format refused, `0x83F0` refused, `flags 0x0C` read as DXT1 where the reference refuses, 17 levels
  read where the reference refuses, the unpadded RGB8 level refused, and the all-four mask case gives `100,100,50` (the
  average) where the shader's mode 2 gives `200,200,0`.
- AFTER: 34 checks, 0 failed, "all checks passed" - both readers agree on every file of the corpus but the two documented
  extras, the ASTC label is read both ways, the field's grass and the ocean floor's sand come out as before (mode 2 leaves
  the letters' results alone where a channel is all one way).
- `BtxBlend` at the packs' sizes (O2, 1024 layer + three 64s + 256 mask): 346 / 334 ms, 2730 kB - the mix costs no more
  than the average did (308 / 334 ms before).
- `g++ -std=gnu++98 -fsyntax-only` on `TxdLoad.cpp` and `TxdStore.cpp`: clean. The harness builds as `gnu++11` and
  `gnu++98`. `cmake --build /tmp/portcfg --target btx_blend_test` + `ctest -R btx_blend`: 100% passed (0.59 s).

**Decided**

- The reference is the authority for the header, and this port now differs only where its own read would be wrong: the
  ASTC block size when the label disagrees with the level's stored size (the packs write 6x6 labels over 4x4 blocks - the
  reference hands those to the driver as 6x6 and gets garbage), unpadded plain rows, `0x8051`-named RGB8, and 16 bytes a
  block for ETC2 EAC where the reference's table says 8 (a slip: `COMPRESSED_RGBA8_ETC2_EAC` is 16). Each is a row of
  `docs/btx-textures.md`'s table.
- Mode 2 rather than a threshold on the average: the reference says the average is the bug its own author fixed in 1.8.7,
  and its mode 2 is what the game draws. The letters stay as `btx9` left them - the reference's renderer default agrees.
- MatFX effect 9 is not read: the port takes the five slots from the material's Generic dictionary by name, and `rpmatfx.c`
  says `effect 9 has no reader here` in the log when a model keeps them only there. Adding it means touching the effect
  reader whose text is size-matched to the original build - not something to slip into this change.

**Next**

- The user's rebuild: the ground should now show the base layer with the mask's blotches over it, not an average of all
  four - if a landscape looks flatter than before, that is mode 2 and the mask's own darkness, not a lost layer (`btx:`
  lines name what was blended).
- If a model's ground still comes out as one flat texture, its material keeps the layers in MatFX effect 9: the log line
  above says so, and that would be the next reader to write.

**Added 12:51, the push's run**

- Run `52297838923` on `f9f1d21` is green: `changes`, `spirv`, Windows x86 and x64, `scm`, all six Linux builds (i386,
  x86-64, aarch64, both Ubuntu's packages, i386 headless), `gates` success; macOS skipped on a push.
