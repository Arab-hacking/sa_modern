# The terrain's five pictures kept, and anisotropy that reaches a sampler

ОТЧЁТ-2's first two points. What the reader that already parsed a BR terrain's effect 9 threw away, and the one place in
the port where the game's anisotropy setting stopped dead.

## Ours: the five layers stayed local to the read

`rpmatfx.c`'s `ReadExtraLayers` read effect 9's five textures (red, green, blue, alpha, mask) into a local array, used the
fourth — the ground's own — as the material's base when the material had no picture of its own, and released every one of
them with the parse. Nothing kept the other four or the mask, so a renderer that wanted to blend them by the mask had
nothing to ask: the material had one picture, the base, and drew it everywhere.

`rpMATFXMaterialData` (`effectPipes.h`) has the five now, in the file's order, as `RwTexture *layer[rpMATFXLAYERCOUNT]`:

- `ReadExtraLayers` takes its own reference on each one it found (a slot whose texture wasn't found is the
  missing-assets checker — no layer, so the slot stays empty), and the parse's references are released as before.
- `MatFXMaterialDataClean` releases them **before** its `memset`, which is where they would otherwise leak; the checker
  never reaches a slot, so a plain `RwTextureDestroy` is right there (unlike the places that need `MatFXReleaseTexture`).
- `MatFXMaterialCopy` carries them to a clone with `RwTextureAddRef`, as the effects' own textures already were.

`rpmatfx.h` has the slot enum (`RpMatFXLayerSlot`: `rpMATFXLAYERRED` … `rpMATFXLAYERMASK`) and the getter
`RpMatFXMaterialGetLayerTexture`, marked as not the SDK's, which is where the renderer's blend will read them from.

The blend itself is **not** wired yet, and the reason is a hard one: an ES2 draw in the port's backend has **three** texture
units (`RQES2Texture.cpp`, "away from the 3 units draws use"), and a landscape material needs five (four layers and the
mask). The fragment shader is written and pinned by `src/Game/Pipes/TerrainLayers.cpp`'s tests (`terrain layers: 6181
checks`), and effect 9's materials still draw as they did — the base layer everywhere — until the renderer's units, the
builder's samplers and the MatFX MBR pipeline's dispatch (`effectPipesMBR.cpp`, which switches on the material's effect
flag and has no case for effect 9) can carry them.

## Ours: anisotropy never left the plugin

PC's chain is: `isAnisotropySupported` (`osw.cpp:2653`, bit 17 of `RwD3D9GetCaps()->RasterCaps`) →
`RpAnisotGetMaxSupportedMaxAnisotropy` (`plugin/anisot/rpanisot.c:31`) → `RpAnisotTextureSetMaxAnisotropy` per texture
(`TxdLoad.cpp:101`) → the D3D9 driver's `SetSamplerState(D3DSAMP_MAXANISOTROPY)` when it builds the texture.

Two links of that are D3D9's, and this port has no D3D9 device while RWMBR renders: `RwD3D9GetCaps` is
`&_RwD3D9DeviceCaps` (`driver/d3d9/d3d9device.c:3647`), which only `RwD3D9DeviceOpen`'s
`IDirect3D9_GetDeviceCaps` fills (`:324`) — zeros, so `AnisoAvailable` is false and every texture stayed at 1×. (Patching
the stub device's `GetDeviceCaps` in `port/windows/renderer/d3d9device_win32.cpp`, as ОТЧЁТ-2's 2.1 proposes, can't reach
this: those caps go to the stub `IDirect3DDevice9`, never to `_RwD3D9DeviceCaps`.)

So the port takes the anisotropy where a sampler actually is:

- `RQ_Command_rqTextureAniso` (ES2) sets `GL_TEXTURE_MAX_ANISOTROPY_EXT` to **8.0** for `AM_High` (was 4.0): PC's maximum
  on the game's cards. GL clamps a value above the device's own, as the spec says, and Vulkan's sampler already clamps to
  `maxSamplerAnisotropy` — it and Metal take 8 too (was 4).
- `driver/mbr/texcreate.cpp` asks for `AM_High` for every texture it builds **with mips**, both where the native chunk's
  levels are uploaded and in the DXT path. Those are the surfaces PC filtered anisotropically at its High setting; without
  the call nothing ever reached `RQTexture::SetAniso`, so the same pixels that are sharp at grazing angles in the original
  were mush here.

The game's plugin value is still stored (`TxdLoad.cpp`) and still readable, but it is not what the sampler follows: with the
dispatch broken above it is always 0 or 1 here. Reading it back into the sampler needs the caps chain replaced by the
backend's own answer (`RQHasCap(RQC_Aniso)`), which is the follow-up if a settings-driven anisotropy is wanted again.

## Verified

- `gcc -fsyntax-only -I src/RenderWare/include -I src/RenderWare src/RenderWare/plugin/matfx/rpmatfx.c`: clean.
- `terrain layers: 6181 checks` (the module's own test, unchanged by this round).
- Not built here: the renderer's units (`texcreate.cpp`, `RQES2Texture.cpp`, `RQVKTexture.cpp`, `RQMTLTexture.mm`) don't
  compile in this sandbox. Reviewed by reading; the first real check is the user's build.
- Nothing run in the game: no landscape data in this checkout, so the five slots are unproven at runtime — a material with
  effect 9 should now answer `RpMatFXMaterialGetLayerTexture` for all five, and the anisotropy change is visible as sharper
  ground at grazing angles.

## Next

1. The blend: RWMBR's draw units and shader builder to five samplers, `TerrainLayerFragmentSource` appended for effect-9
   materials, mask sampled 1:1 over the terrain and the layers tiled by `TerrainTile` (8) — the arithmetic is already
   pinned by the module's test, and the slot order is `rpmatfx.h`'s enum.
2. Anisotropy from the game's setting: `RQHasCap(RQC_Aniso)` → `osw.cpp`'s `isAnisotropySupported` and
   `rpanisot.c`'s maximum, instead of the D3D9 caps that have no device behind them.
