# Texture reading: a material's base texture from wherever it is declared

By the user's diagnosis (from reVC): terrain materials (`pbrTerrain`) had
their albedo deliberately skipped, so the ground rendered as the
missing-assets checker and the panel reported "no texture"; and a Generic
material's base was taken only from limited slots.

## Change (`src/RenderWare/plugin/matfx/rpmatfx.c`)

Base-texture priority when reading a material:

1. Generic `diffuseTex` / `albedoTex` (also `baseColorTex` / `colorTex`) —
   **including for `pbrTerrain`**: its diffuse is the ground's picture.
2. Base texture from the BUMP / DUAL / ENV effect blocks (in BUMP the first
   texture read is the base, the second is the normal map).
3. Layer slots (`layer0`) and the second texture list (`textures2`
   diffuse/albedo).
4. The material chunk's own `texture` field — unchanged fallback for
   normal models.

A texture that resolved to the missing-assets checker (`missing_checker`)
does not count as found and never wins over a real one; an effect's texture
is promoted to base only when the material has no real base yet. The chunk
traversal is unchanged (the chunk header still places what follows).

## Verified

- `zig cc -target x86_64-windows-gnu ... -c rpmatfx.c` → exit 0.
- Full visual check is the user's rebuild.
