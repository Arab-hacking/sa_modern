# A texture's other kinds: the archives' copies of one name are all read now

A model of `mesh/` still came out untextured after the MatFX effects were read (`rpmatfx.c`, the
entry of 14:16). The viewer's own loader is the reference for how a name becomes a picture, and one
of its rules was missing here: a name has **several files** — the `.astc` archive, the `.dxt` one, a
plain one — and it takes the first the graphics card can use (`Dataset::loadTexture`, `textureFiles`,
`texfmt.h`'s reject lists). `CBpcFolder` kept only the first archive's copy of a name (its model
archives' own rule), so a name whose first copy was a kind `BtxDecode` can't read had **no** chance of
a picture at all: no texture, however long the game ran.

## Done

- **`CBpcFolder`** (`src/Game/Core/Directory.h/.cpp`) keeps, beside the first file of a name (which is
  what the streaming's images and the models are made of, unchanged), every later archive's file of
  the same name: `GetNumOtherFiles`, `GetOtherFileName`, `GetOtherFileSize`, `ReadOtherFile`. The
  streaming's sector image, `GetNumFiles`, `FindFile` and the model order are untouched.
- **`CTxdStore::FindArchiveTexture`'s reader** (`src/Game/RwStuff/TxdStore.cpp`) now walks that list:
  `ReadBtx` tries the first file and then each other kind in turn, as the viewer's loader does, and
  says on stderr which file of which kind it couldn't use and why. `GetArchiveTextureEdges` (the
  tomorrow's-microtexturer path) does the same.
- **A record line per texture**, for the first 12 the archives give:
  `btx: <name> from <file> (of N kind(s))`. With the three failure lines already there
  (`btx: no texture named …`, `btx: can't use the texture … : why`, `btx: no preview for …`) a run of
  a model that shows no texture now says which of the three it is.

## Learned

- The archives' duplicates were dropped at load time (`names.insert(…).second` in `AddArchive`), so
  this wasn't a fallback that failed at run time: the other kinds were never in the folder's lists.
- A name's kinds are the viewer's *texture variants*: `textures/*.bpc` and `textures/*.astc.bpc`
  (quickstart.md) hold the same names, and a plain, a DXT and a PVRTC/ETC extension of a name are
  three files of one texture. Ours reads the first only, and a PVRTC/ETC one it can't take makes that
  texture absent rather than falling back.

## Verified

- Not built here (this sandbox has no 32-bit libstdc++ for the port's units and no CMake), so the
  change is reviewed by reading only, and the first real check is the user's build.
- Nothing is run: no `.bpc`/`.btx` data here.

## Next

- The 12 record lines and the `btx:` failures from the user's run settle it: no `btx:` line at all for
  a landscape model means its materials never name a texture (the MatFX parse or the chunk id), a
  `no texture named` line means the archive has no such name (the exporter's own `landscapeMap*` names
  are the ones to look at), and `can't use` means every kind of it fails to decode.
- Then the landscape layers: a material's five textures kept (not released) for a renderer pass with
  `Pipes/TerrainLayers.cpp`'s shader.
