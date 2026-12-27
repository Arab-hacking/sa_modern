# 2026-12-27: the ground's layers eight times a cell, and the anisotropy to go with it

Reported: the ground's texture is mush - "the layers were drawn once per cell, so a texel of a 512 texture is 10-15 cm of
ground, and the anisotropic filtering wasn't on, so the ground under an angle smeared as well". That is the reference
program's own diagnosis of the same picture (ТЕКСТУРЫ_РАЗБОР.md's other program), and both halves of its fix are here.

**Done**

- `TxdLoad.cpp`'s `BtxBlend`: a layer now covers the cell `BTX_BLEND_LAYER_REPEAT` = 8 times over, the mask once - the
  shader's `uv * 8` for the four layers and `uv` for the mask, baked into the one picture. The picture is one repeat of
  the biggest layer (its own size, halved until the picture fits `BTX_BLEND_MAX_SIZE` = 2048) times the repeat: the
  packs' 512 layer makes it 2048 x 2048, so a repeat keeps every second texel of the layer instead of the one texel to
  tens of metres there was. The mask's patches still cover the cell once: they're what the cell is, not its detail.
- The minified layer has to be filtered, not point-read: `BtxSampleSource` now takes the footprint an output texel
  covers of a source and averages the taps inside it (a bilinear read where the footprint is one texel or less), so a
  repeated layer doesn't shimmer as the camera moves. The wrap is by adding and taking away the size now, not by a
  remainder - a blend is tens of millions of these reads.
- Every repeat of a layer is the same picture, so each layer is sampled once into a tile of one repeat and read straight
  out of it: the whole blend is a filtered read of the mask and four lookups an output texel. Without it a 2048 picture
  took 1.15 s on the thread that makes it; with it, 0.31 s (measured, `-O2`, the bench below).
- Anisotropic filtering, up to 8, on every texture the port draws: `RQTexture`'s `anisoMode` starts at `AM_High`
  (`RQTexture.h`), the GL ES 2 backend sets `GL_TEXTURE_MAX_ANISOTROPY_EXT` to 8 where the extension is there (GL clamps
  what the driver hasn't; `RQES2Texture.cpp`), and `AM_Normal`/`AM_High` are 4 and 8 in the ES 2, Vulkan and Metal
  backends (Vulkan already clamped to `maxSamplerAnisotropy`). D3D9 is left as the game has it: its own code asks
  `RpAnisotGetMaxSupportedMaxAnisotropy` once the visuals' quality is high, which is 16 on most cards.
- `port/linux/tests/btx_blend.cpp`: the blend's checks are a test in the tree now, and one of `ctest`'s, on every
  platform the port builds. `port/linux/CMakeLists.txt` writes the reader's section of `TxdLoad.cpp` out as a file at
  configure time (from its first comment to the end of the source), the test includes it, and so the test drives the code
  the game runs. The harness the entries before this one used lived in `/tmp` and the sandbox's `/tmp` was cleared
  between sessions: this one can't go missing, and the CI runs it.

**Decided**

- 2048 and not 4096: the packs' 8 x 512 is 4096, which would keep every texel of the layer (1 cm of ground) - but it's
  10.7 MB of levels against 2.7, and about 1.2 s a picture against 0.31. 2048 keeps every second texel and 2 cm, which
  is the first thing in this work the eye will notice anyway.
- The mask stays once across the cell, as the shader has it and as the reference program does it.
- The repeat is 8, the reference program's own number, not a per-material setting: the packs have no field for it.
- The tile precompute is inside `BtxBlend`, not a change to what the blend is: the same texels, read instead of
  filtered four times over.

**Tested** (BEFORE / AFTER)

- `btx_blend` (16 checks, run by `ctest`; the suite also builds and runs from `port/linux`'s own CMake here):
  - the mask's channels weigh the layer of their own letter (four checks), all four a mean, an empty mask the first
    layer, a missing layer's weight going to the first, the packs' own colours - the field's mask the grass, the ocean
    floor's the sand and rock - the mask's halves holding across the picture, a layer's one marked texel drawn eight
    times across, a 512 layer making a 2048 picture, the footprint's two texels averaged to one grey, and no first layer
    meaning no blend.
  - Against the reader at `aeb9c76` (this branch before the change), the same test fails on the repeat, the size and the
    averaging: `a layer repeats eight times across the cell` (1 marked texel, not 8), `a 512 layer makes a 2048 picture`
    (512 x 512), `the two texels a footprint covers are averaged` (0 to 255, the checkerboard read point by point).
    With this change: 16 checks, 0 failed, "all checks passed".
- The blend's cost, one picture, `-O2`, the packs' sizes (a 512 layer, three 64s, a 256 mask): a 512 picture (what the
  entries before this one made) 25 ms; 1024 80 ms; 2048 310 ms. The tile precompute took the 2048 picture from 1150 ms
  to 310.
- `TxdLoad.cpp` and `TxdStore.cpp` pass a syntax-only compile as `-std=gnu++98` (the port's dialect, the sandbox's
  x86-64 `windows.h` needing the scratch copy it needed before); the renderer backends are the CI's to compile.
- The bind the eye has to judge - the ground under the camera - is the user's rebuild.

**Next**

- The user's rebuild: the ground should be sharp where the camera is close, and the stripes and smears under an angle
  should be gone. If it's still soft up close, the next lever is the 4096 picture (4x the memory and the time) - and
  after that, the shader this work deliberately doesn't touch.

**Added 10:52, the push's run**

- Run `52096693914` on `996b18f` is green: Windows x86 and x64, `scm`, `spirv`, all six Linux builds (the four nix ones
  and both Ubuntu's packages - the renderer backends' anisotropy compiles everywhere), macOS skipped on a push, `gates`
  success. The Linux jobs' `ctest` step runs `btx_blend` along with the rest: the new test passes on every one of them.
