# 2026-12-27: terrain and generic materials take a base texture (were checker or white)

## Done
- `ReadGenericMaterial` (`src/RenderWare/plugin/matfx/rpmatfx.c`): the material's base texture is diffuse, else
  albedo, else the first texture of the second list (bump, dual, env ...). Before, the second list's textures were
  skipped and the material had none.
- A `pbrTerrain` material takes its base texture too. The old code left terrain untextured on purpose, since its layers
  are not one texture for the whole. Without a texture the ground showed the missing-asset checker (the "grid"), and in
  a case where the texture was not found, white.

## Learned
- The same reading was in another program that inspects these maps. That program's fix (texture name from any place in
  the material) is the one applied here, within what this reader sees.
- Generic materials here are read from the binary generic plugin (9 lists: 2 texture lists, then 7 value lists). The
  names of the second list's textures are not matched, so the second list's first texture is the fallback.

## Not verified
- Which list a `pbrTerrain` base texture sits in on the user's maps. The fallback covers it only if it is in list 0
  (diffuseTex/albedoTex) or list 1; a name in some other list is still missed.
- The terrain layers (splat) have no renderer here, so the ground is one tiled base texture, not a blend.

## Next
- Read a terrain material from a real map and confirm the texture names and lists.
