# 2026-12-23: a crash while walking about: a UV animation on a material without the UV transform effect

Reported: x64 Windows, OpenGL, frame 4808, near 2296 -1282: a write to 0 in `RpMatFXMaterialSetUVTransformMatrices`
from `RpMaterialUVAnimApplyUpdate`, `MaterialUpdateUVAnimCB`, `CEntity::PreRender`.

**Cause**
The function takes the material's UV transform data from `MatFXGetData`, which gives NULL for a material without that
effect, and writes through it. The SDK's code takes the effect for granted. A mod's model (`mesh/`) can have a UV
animation with another effect, with one of 7 to 10 (which `MatFXMaterialStreamRead` skips, leaving none), or with no
MatFX data at all. The dump doesn't name the model,
so that it was a mod's is a guess; that neither pass had the effect is in the registers.

**Done**
- `RpMatFXMaterialSetUVTransformMatrices` (`rpmatfx.c`) does nothing for such a material. It's drawn as without the
  animation: only the UV transform effect's render reads the matrices.

**Tested**
- A harness with the game's own code on Linux: a material with a UV animation written to a stream, read back and updated
  200 times. Effects none and 7 and no MatFX data crash the code before (none and 7 at the report's line), and now they
  and an env map don't. With the UV transform effects the matrix still moves.
- Not run: the game itself, a Windows build, a mod's own model.

**Next**
- `RtAnimInterpolatorAddAnimTime` never ends for an animation whose length is 0 (seen in the harness, not in a report):
  a model with one would freeze the game.
