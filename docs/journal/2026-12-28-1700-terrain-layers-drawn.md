# A landscape material's five pictures, drawn

ОТЧЁТ-2's third point: the layers `rpmatfx.c` began keeping in `ac9a14d` reach a draw. Five texture units in the GL ES 2
backend, a program that samples them, and the MatFX pipeline's case for effect 9 — plus anisotropy (the previous entry's
second point) applied where the driver builds a texture.

## The units

Android's backend had **three** texture units for draws (`RQES2Texture.cpp`'s `activeTextures[3]`, "away from the 3 units
draws use", unit 5 being the scratch one); the shader builder used two of them, `Diffuse` at 0 and `EnvMap` at 1. A
landscape material needs five: its base (effect 9's alpha layer, which the reader made the material's texture), the red,
green and blue layers, and the mask.

`activeTextures` and `RQTexture::selected` are five now, and every cleanup loop with them (`RQES2Texture.cpp`,
`RQVKTexture.cpp`, `RQMTLTexture.mm`, `RQTexture.cpp`); the Vulkan and Metal sets have the two extra units their APIs
already had. The shader's names are `RQES2Shader.cpp`'s: `TerrainLayerB`, `G`, `R` and `TerrainMask` at 1 to 4, bound
with `glUniform1i` beside `Diffuse` and `EnvMap` (a program of the builder's own has no such uniform, and
`glGetUniformLocation` answers -1).

## The program

A landscape material's fragment stage is not the builder's: it samples four pictures at a tiling of the mesh's own
coordinates and weighs them by a mask. That arithmetic is the game's own module, `src/Game/Pipes/TerrainLayers.cpp`
(`TerrainLayerFragmentSource`, pinned by `port/linux/tests/terrain_layers.cpp`), so the renderer's program is the
builder's prologue with that module's text after it:

- `RQShader::BuildTerrainSource(flags, &pixel, &vertex)` (`rq/RQShader.h`, `RQES2ShaderBuilder.cpp`) builds the vertex
  stage as `BuildSource` always does, and the pixel stage with `BuildPixelSource` switched to the module's body
  (`pixelTerrainLayers`). `SHADERFLAG_TEXTURE | SHADERFLAG_VERTEXCOLOR` are added to the flags: the body reads `Diffuse`
  and `Out_Tex0`, and `Out_Color` for the baked light.
- The module's own declarations are the uniforms it samples: `TerrainTile` (how many times a layer repeats over a cell),
  `TerrainMaskAlpha` (a `.btx` mask with no alpha channel weighs with none of it) and `TerrainBlendMode`
  (`TERRAIN_LAYER_BLEND_BASE`, the blending the reference program does). All three are floats — `SCV_TerrainTile`,
  `SCV_TerrainMaskAlpha` and `SCV_TerrainBlendMode` in `RQShader.h` — because the render queue's constants are floats;
  the module's comparisons are `== 1.0` and its mode is a `lowp float` now, not an `int`.
- Fog: the module's colour replaces the builder's `fcolor`, and the builder mixes fog into it *after* the texture
  (`RQES2ShaderBuilder.cpp:164`). `BuildTerrainSource` defines `TERRAIN_LAYERS_FOG` when the draw has fog, and the module
  mixes `FogColor` in by `Out_FogAmt` — the port's one line in the game's own text.

The flags the program is built for are the draw's: `EmuShader::EvaluateFlags(bool hasNormals)` (ImplShader.cpp) is
`AssignShader`'s own evaluation without selecting anything, since a custom shader makes `AssignShader` return before it
would evaluate the lights.

`emu_SetTerrainLayers` / `emu_ResetTerrainLayers` (`gl2toes2/EmuCustomShader.cpp`, declared in `emuinternal.h`) select
the four pictures into their units, keep one program per set of flags, select it (`EmuShader::Select`, so the matrices go
with it) and set the three constants; the reset puts the builder's program back for the next draw. Only the GL ES 2
backend is bound: `rq/vulkan` and `rq/metal` have `EnvMap`'s unit alone, and on them a landscape material is drawn as any
other — the default render, its base everywhere. `RQSelectedBackend()` is the check, documented at the call.

## The pipeline

`plugin/matfx/mbr/effectPipesMBR.cpp`'s effect switch has a case for `rpMATFXEFFECTEXTRALAYERS` at last:
`openglMatFXLayersRenderMP` reads the four layers with `RpMatFXMaterialGetLayerTexture`, hands them and the mask to the
emulator with the base's own tiling (8, the viewer's `TerrainTile`) and `TerrainMaskAlpha` from the mask's alpha
(`openglMatFXTextureHasAlpha`, D3D9's `_rwD3D9TextureHasAlpha`), draws through `_rpMatFXOpenGLDefaultRender` — which
selects the base into unit 0 as it does for every effect — and resets. A material with a hole in it (a layer that didn't
load) is drawn as any other: the blend has no term for a missing picture.

## Anisotropy: one deviation

`texcreate.cpp` sets `RQAnisoModeFromMax(8)` — `AM_High` — on every mip-mapped texture it builds, native and DXT alike.
What it cannot do is read the game's own value: `RpAnisotTextureGetMaxAnisotropy` answers **0** there, because
`TxdLoad.cpp` applies the plugin to the `RwTexture` the game builds *around* the raster afterwards, and the DXT path has
no `RwTexture` at all. So "the game's own value wins when it requests one" is not satisfied by reading the plugin in the
driver; it can only be honoured later, on a texture's first bind, or by re-setting the texture's anisotropy when the
plugin changes. Recorded here rather than papered over.

## What the build said

The branch's Ubuntu-packages builds (clang 18) had been failing since the work began, and the run's annotations said
only "exit code 2": the Build step's log went into a file and no `error:` line was ever emitted as an annotation (the
API's log endpoint only redirects to a blob store). Both are fixed here — the step emits the errors again and uploads
the log as an artifact — and they named two things:

- `src/Game/RwStuff/TxdLoad.cpp`'s ETC2 block decode took two **lambdas**, and the port's game units are `-std=gnu++98`:
  clang 18 makes the C++11 extension an error where nix's clang warns. They're file-scope functions now (`EtcModifier`,
  `EtcPutModified`).
- `tools/vkspirv.py` builds `port/windows/tools/spirv-sources.cpp` with the shader builder, which now names
  `TerrainLayerFragmentSource`: nothing linked it there, so the generator didn't link. It answers an empty source now —
  no flag set it writes makes a landscape program.

The landscape variant's `#define TERRAIN_LAYERS_FOG` also needs a trailing newline: the builder's lines carry none and a
preprocessor line ends at it, so the samples after it were inside the define.

`gates` is green on all of it: `windows (x86, x64)`, `spirv`, `scm`, `linux / build` (i386, x86-64, aarch64, i386
headless, and both Ubuntu-packages sets), `macos` skipped as it is for pushes.

## Not done

- The D3D9 counterpart the assignment asks for (`src/RenderWare/plugin/matfx/d3d9/effectPipesD3D9.c`, PS 2.0, sixteen
  samplers) is not written: that unit is a platform unit (`port/linux/platform-units.cmake`) — no port build compiles
  it, and the Windows project that does has no way to run it here. Written blind, it would be a shader nobody has seen
  compile.
- Frames: the checks that need the game — `mod_read`'s five names, the terrain material's `flags == 9`, grass where the
  mask is red, the hills' frame against the viewer's — need the game's files and a renderer, neither of which this
  sandbox has. The PR's description says what to look for and where.
