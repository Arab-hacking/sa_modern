# stb_truetype and stb_dxt (vendored)

The menus' vector font (`src/Game/Renderer/MenuFont.cpp`) reads the player's `.ttf` or `.otf` file and rasterises its
glyphs with this one header, compiled into that unit alone (`STB_TRUETYPE_IMPLEMENTATION`, `STBTT_STATIC`). Every
platform's build uses it, so no FreeType is needed. See `docs/third-party.md`.

The BTX textures (`src/Game/RwStuff/TxdLoad.cpp`) are compressed to DXT1 and DXT5 with `stb_dxt.h`, compiled into that
unit alone (`STB_DXT_IMPLEMENTATION`, `STB_DXT_STATIC`): their ASTC is a format no D3D9 card reads.

- **Upstream:** <https://github.com/nothings/stb>, commit `21866938dc8288aec83f31bb02e655a0d3847cd7`:
  `stb_truetype.h` (v1.28), `stb_dxt.h` (v1.13) and `LICENSE`, each at
  `https://raw.githubusercontent.com/nothings/stb/<commit>/<file>`.
- **Our changes:** none; the files are byte for byte upstream's.
- **Licence:** public domain (Unlicense) or MIT, at the user's choice (`LICENSE`, and each header's end).
- **Security:** upstream does no range checks on the font's offsets. `MenuFont.cpp` checks the font's table directory
  against the file's size first, which catches truncated and wrong files, not hostile ones: the font is a file the
  player puts in their own game folder.

sha256:

```
eb36e45c704dd0b59730115523e089b051852625b4db0a6fe76c991900af20e7  LICENSE
8f1a6cc3af7057679a36d32915aff15894521170bcdf95f47c101fdbb1f90500  stb_dxt.h
428cfe93520f2aed5e413a220b0db5bba5b17e2ebe5a64e4a8efa9eeeb67ec5f  stb_truetype.h
```
