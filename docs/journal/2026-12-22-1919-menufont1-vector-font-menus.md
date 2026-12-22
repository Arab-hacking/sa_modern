# 2026-12-22: the menus' vector font (fonts/*.ttf, *.otf)

**Done**
- `CMenuFont` (`src/Game/Renderer/MenuFont.cpp`): a font in the game folder's `fonts/` draws the front end's text.
  Players' notes: docs/quickstart.md, "Your own font in the menus".
- CFont still does the layout (wrap, alignment, tokens, shadow, edge, button sprites). It asks `CMenuFont` for a
  character's width and to draw it, so no menu's CFont call changed. `CFontRenderState::MenuFont`, in what was the
  struct's padding, keeps each buffered string's font; `RenderString` draws the buffer when the font changes, as it
  does for a style.
- What's the front end's is a `CMenuFontScope`: in `DrawFrontEnd`, `UserInput` (the mouse's text widths),
  `MessageScreen` and `SmallMessageScreen`. Everything else is outside one and stays on fonts.txd.
- stb_truetype 1.28 vendored in `thirdparty/stb`.

**Learned**
- The text's codes have no Cyrillic: a Russian translation's codes are its own fonts.txd's, so `fonts/codepage.txt`
  gives them. The 1C release's table wasn't found.
- A tab of the PlayStation 2 menu style with a space in its text overlaps the next one: `RenderHeadingOptionsMenu`'s `GetStringWidth`
  leaves out what's after the space. That's CFont's fonts' too, and wasn't changed.

**Decided**
- The capitals have PC's height and baseline, whatever the font's own metrics. The letters are narrowed where PC's
  scale is narrow (the statistics), never widened past the font's proportions, and no wider than PC's on average.
- Glyphs are rasterised at the size they have on the screen, into one texture (1024, or 2048 above 1200 lines).

**Tested** without the game's files: the x86-64 port's units linked to a scratch harness (a software rasteriser for
RenderWare's 2D, texts from a list), which drew ten screens in both menu styles at sizes from 640 x 480 to 5120 x 1440
with a TrueType and a CFF OpenType font, English and Windows-1251 Russian. Also a 160 texel texture (the same picture
to 1 in 255), truncated, random and empty font files, and no font.

**Next**
- See it in the game: the map screen and its legend, the pads' glyphs beside the text, D3D9, OpenGL and Vulkan, and a
  Windows build. BEFORE and AFTER captures.
