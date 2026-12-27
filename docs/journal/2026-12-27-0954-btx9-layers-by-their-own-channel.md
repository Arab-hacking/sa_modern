# 2026-12-27: each layer is weighed by the mask's channel of its own letter

Reported: the ground's layers come out in the wrong places - "on the field there should be green grass, but it looks like
plain sand, and on the ocean floor there's grass, as if the layers were swapped".

**What the packs' own names say.** ТЕКСТУРЫ_РАЗБОР.md's dump of `lnd_uznii_1165` names the five slots' files:

```
layer A = T_lnd_SandRocky_A_M     (512x512)
layer B = T_lnd_RockSandy_A_L
layer G = T_lnd_Sand_A_S
layer R = T_lnd_GrassGreen_A_S     <- the grass is R
mask    = T_uznii_1165
```

So `landscapeMapA` is the sand and rock, `landscapeMapG` sand, `landscapeMapR` the grass. The letters aren't an order
(A, B, then skipping C for G, R) - they are the mask's channels, and the split between the entry before this one
(`2026-12-27-0924-btx8-…`) and this one is which way round the four channels weigh the four.

**What was wrong.** `BtxBlend` weighed layer A by the mask's red, B by green, G by blue and R by alpha - the order the
doc's shader lists its samplers in, read as the order the layers are named in. With the real names that draws the field,
whose mask is the grass layer's, with the sand and rock layer, and the ocean floor, whose mask is the sand and rock
layer's, with the grass: exactly the swap reported. A mask's red texel weighing the layer named R is what the names say
(`landscapeMapR` is the layer red weighs), and it makes the field green and the floor sandy.

**Done**

- `TxdLoad.cpp`'s `BtxBlend`: the mask's texel is read once and its channels are handed to the layers by letter -
  alpha to A, blue to B, green to G, red to R. The threshold, the sum, the fallback to the first layer and the chunk it
  writes are untouched.
- `TxdLoad.h`, `TxdStore.h`: the comments say which channel weighs which layer now.
- `TxdStore.cpp`: the blend's cache name carries all five names (`lndblend:<A>|<B>|<G>|<R>|<mask>`), not the mask and
  the first layer alone - a mask and a first layer can come with other layers under them, and those are other pictures.
  Nothing else about it changes: still made by the picture threads, still counted in the budget, still let go with the
  rest.

**Tested** (BEFORE / AFTER, the BTX harness in `/tmp/btx`, the section extracted verbatim from the file)

- The harness's blend checks are written for the letters now (red weighs R, green G, blue B, alpha A), and two are
  added with the packs' own colours: A = the sand and rock (190,170,130), B = rock (120,120,120), G = sand (205,190,140),
  R = grass (60,140,60), and a mask whose left half is red (the field) and right half alpha (the ocean floor).
- BEFORE (the section at `be32b2f`): 11 of the 26 checks fail, and the two the report is about read
  `the field's mask is grass: (190,170,130; expected 60,140,60)` and `the ocean floor's … is sand and rock
  (60,140,60; expected 190,170,130)` - the sand on the field and the grass on the floor, as reported.
- AFTER: 26 checks, 0 failed, "all checks passed" - the field's texel is the grass layer's colour and the ocean floor's
  the sand and rock layer's.
- The harness builds as `-std=gnu++98` (the port's dialect, the entry before-1's fix), and `TxdLoad.cpp`,
  `TxdStore.cpp` (gnu++98) and `rpmatfx.c` (gnu99) pass a syntax-only compile.

**Decided**

- The letters, not the doc's sampler order: the doc's shader snippet is its own program's naming of the five samplers, and
  the packs' file names - and the picture the ground makes - are the data. The two disagree, and the data wins.
- Not inverting the mask or swapping only A and R: B and G were crossed the same way (blue weighed G, green weighed B),
  and a full reversal is what the letters describe.
- The cache name now names all five: cheap, and a blend is a picture of exactly those five files.

**Next**

- The user's rebuild: the field should be grass, the shore and the seabed sand and rock. If a patch of ground still looks
  like the wrong layer, the blend is right for that mask and the question is which file the material's slot really named
  (`btx:` lines in the log name what was blended).

**Added 10:02, the push's run**

- Run `52091135743` on `ff0ce84` is green: Windows x86 and x64, `scm`, `spirv`, all six Linux builds (the four nix ones
  and both Ubuntu's packages), macOS skipped on a push, `gates` success.
