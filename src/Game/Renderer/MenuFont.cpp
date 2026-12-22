// The menus' vector font: MenuFont.h says what and why. Not PC's code.
#include <windows.h>  // FindFirstFileA
#include "MenuFont.h"

#include <math.h>
#include <rwcore.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <map>
#include <string>
#include <vector>

#include "sprite2d.h"
#include "../Core/FileMgr.h"
#include "../Maths/Rect.h"
#include "../skeleton/skeleton.h"

#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "../../../thirdparty/stb/stb_truetype.h"

// CFont's (font.cpp): the Latin-1 letters 0x80 to 0xff to the game's codes
extern "C" UInt16 foreign_table[128];

bool CMenuFont::ms_bLoaded;
int32 CMenuFont::ms_nScopes;

namespace
{
const char *const FONT_FOLDER = "FONTS";
const char *const FONT_PREFERRED_NAME = "menu";  // menu.ttf or menu.otf is taken ahead of any other font
const char *const CODE_PAGE_FILE = "codepage.txt";

// Where CFont's own letters are in a line, at a ScaleY of 1, measured on screenshots of the menus (1024 x 768): the
// baseline below the text's y, and the capitals' height above it. The space-age style's letters (the menus' rows) are
// lower than the others'. The vector font's capitals are made as high, on the same baseline, so its text sits where
// PC's did in the rows, boxes and tabs whatever the font's own metrics are
const float BASELINE = 15.5f;
const float CAP_HEIGHT = 12.0f;
const float CAP_HEIGHT_SPACEAGE = 10.0f;
// The ScaleX over ScaleY, in the screen's pixels, under which the letters are narrowed as PC's were, to fit where PC did
// that (the statistics' 0.3 / 0.75, the save slots' 0.42 / 0.95). At more (the rows' 0.7 / 1.0, the titles' 1.3 / 2.1)
// the font keeps its own proportions, where PC's letters went on widening
const float NATURAL_SCALE_RATIO = 0.51f;

const int MAX_GLYPH_EM = 200;        // pixels: larger text is this, magnified
const int OVERSAMPLE_BELOW_EM = 64;  // pixels: smaller text has twice the columns, for its places between pixels
const float SIZE_STEPS = 8.0f;       // a glyph is rasterised at a size in steps of 1 / this pixels
const int GLYPH_BORDER = 1;          // empty texels round a glyph, for the bilinear filter

std::vector<unsigned char> fontFile;
stbtt_fontinfo font;
float unitsPerEm;
float capHeight;  // in the font's units
int codePage[256];  // the text's codes to Unicode

struct tGlyphKey
{
    int glyph;
    int sizeX, sizeY;  // the em's width and height in SIZE_STEPS
    bool operator<(const tGlyphKey &other) const
    {
        if (glyph != other.glyph)
            return glyph < other.glyph;
        if (sizeX != other.sizeX)
            return sizeX < other.sizeX;
        return sizeY < other.sizeY;
    }
};

struct tGlyph
{
    int u, v, width, height;  // its cell in the texture, with its border; no width for an empty one (a space)
    int left, top;  // the cell's corner from the pen, in texels
};

typedef std::map<tGlyphKey, tGlyph> tGlyphMap;
tGlyphMap glyphs;

// the glyphs' texture: its alpha is kept here, and uploaded (UploadAtlas) before anything is drawn with a new glyph
std::vector<unsigned char> atlas;
int atlasSize;
int shelfX, shelfY, shelfHeight;  // the glyphs are put in rows
bool atlasDirty;
RwRaster *atlasRaster;

// the font's units to CFont's, at a scale of 1, for each of CFont's styles (Style, ExtraFont). WidthOf and SizeOf hold
// the width to the font's proportions
struct tStyleScale
{
    bool worked;
    float x, y;
};
tStyleScale styleScales[NUM_FONT_TEXTURES][SUBFONT_LETTERS_ONLY + 1];

// CFont's sub-fonts have the capitals' glyphs for the small letters too (FindSubFontCharacter)
int ToCapital(int unicode)
{
    if ((unicode >= 'a' && unicode <= 'z') || (unicode >= 0xe0 && unicode <= 0xfe && unicode != 0xf7) ||
        (unicode >= 0x430 && unicode <= 0x44f))
        return unicode - 0x20;
    if (unicode >= 0x450 && unicode <= 0x45f)
        return unicode - 0x50;
    if (unicode == 0x491)
        return 0x490;
    return unicode;
}

int GlyphOf(uint8 Character, uint8 ExtraFont)
{
    // '?' here is code 0x5f, which CFont draws and measures as a space (PrintChar, GetCharacterSize)
    int unicode = Character == '?' ? ' ' : codePage[(uint8)(Character + ' ')];
    if (ExtraFont != SUBFONT_NOT_USED)
        unicode = ToCapital(unicode);
    return stbtt_FindGlyphIndex(&font, unicode);
}

float AdvanceOf(int glyph)
{
    int advance, bearing;
    stbtt_GetGlyphHMetrics(&font, glyph, &advance, &bearing);
    return (float)advance;
}

const tStyleScale &ScaleOf(uint8 Style, uint8 ExtraFont)
{
    tStyleScale &scale = styleScales[Style < NUM_FONT_TEXTURES ? Style : 0][ExtraFont];
    if (!scale.worked)
    {
        const bool spaceAge = Style == FO_FONT_STYLE_BANK && ExtraFont == SUBFONT_LETTERS_ONLY;
        scale.y = (spaceAge ? CAP_HEIGHT_SPACEAGE : CAP_HEIGHT) / capHeight;
        scale.x = scale.y / NATURAL_SCALE_RATIO;

        // no wider than PC's letters on average, so that a wide font's rows still fit where PC's did
        float advances = 0.0f;
        for (int letter = 0; letter < 26; letter++)
            advances += AdvanceOf(GlyphOf('A' - ' ' + letter, ExtraFont)) +
                        AdvanceOf(GlyphOf('a' - ' ' + letter, ExtraFont));
        const float widths = CFont::GetLettersWidth(Style, ExtraFont);
        if (advances > 0.0f && widths > 0.0f && scale.x > widths / advances)
            scale.x = widths / advances;
        scale.worked = true;
    }
    return scale;
}

// A font unit's width in a text of these scales. The screen's own stretch (StretchX and StretchY's, which Widescreen's
// centred 2D undoes when it's drawn) isn't the font's, so it isn't held back
float WidthOf(const tStyleScale &style, float ScaleX, float ScaleY)
{
    const float stretch = (RsGlobal.screenWidth / 4.0f) / (RsGlobal.screenHeight / 3.0f);
    const float natural = style.y * ScaleY * stretch;
    const float width = style.x * ScaleX;
    return width < natural ? width : natural;
}

void DestroyRaster()
{
    if (atlasRaster)
    {
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);
        RwRasterDestroy(atlasRaster);
        atlasRaster = NULL;
    }
}

// the texture emptied, at the size for this screen
void ResetAtlas()
{
    const int size = RsGlobal.screenHeight > 1200 ? 2048 : 1024;
    if (size != atlasSize)
        DestroyRaster();
    atlasSize = size;
    atlas.assign(size * size, 0);
    glyphs.clear();
    shelfX = shelfY = shelfHeight = 0;
    atlasDirty = true;
}

// The size a glyph is rasterised at for a text of these scales, and what it's drawn at: DrawX and DrawY are the
// screen's pixels per font unit, and RasterX and RasterY the texture's texels
struct tGlyphSize
{
    tGlyphKey key;
    float drawX, drawY;
    float rasterX, rasterY;
};

int SizeSteps(float em)
{
    const int steps = (int)(em * SIZE_STEPS + 0.5f);
    return steps < 1 ? 1 : steps;
}

tGlyphSize SizeOf(uint8 Style, uint8 ExtraFont, float ScaleX, float ScaleY)
{
    const tStyleScale &style = ScaleOf(Style, ExtraFont);
    tGlyphSize size;
    // on the screen: Widescreen's centred 2D narrows the menus (CSprite2d::ScreenX)
    size.drawX = WidthOf(style, ScaleX, ScaleY) * CSprite2d::ms_fScreenXScale;
    size.drawY = style.y * ScaleY * CSprite2d::ms_fScreenYScale;
    float emX = size.drawX * unitsPerEm, emY = size.drawY * unitsPerEm;
    const float largest = emX > emY ? emX : emY;
    if (largest > MAX_GLYPH_EM)
    {
        emX *= MAX_GLYPH_EM / largest;
        emY *= MAX_GLYPH_EM / largest;
    }
    else if (largest < OVERSAMPLE_BELOW_EM)
        emX *= 2.0f;
    size.key.glyph = 0;
    size.key.sizeX = SizeSteps(emX);
    size.key.sizeY = SizeSteps(emY);
    size.rasterX = size.key.sizeX / SIZE_STEPS / unitsPerEm;
    size.rasterY = size.key.sizeY / SIZE_STEPS / unitsPerEm;
    return size;
}

// the glyph, rasterised now if it wasn't: NULL when the texture has no room for it
const tGlyph *FindGlyph(const tGlyphSize &size)
{
    tGlyphMap::const_iterator found = glyphs.find(size.key);
    if (found != glyphs.end())
        return &found->second;

    tGlyph glyph = {0, 0, 0, 0, 0, 0};
    int left, top, right, bottom;
    stbtt_GetGlyphBitmapBox(&font, size.key.glyph, size.rasterX, size.rasterY, &left, &top, &right, &bottom);
    if (right > left && bottom > top)
    {
        glyph.width = right - left + 2 * GLYPH_BORDER;
        glyph.height = bottom - top + 2 * GLYPH_BORDER;
        glyph.left = left - GLYPH_BORDER;
        glyph.top = top - GLYPH_BORDER;
        if (glyph.width > atlasSize || glyph.height > atlasSize)
            glyph.width = 0;  // a glyph many ems across: nothing's drawn
    }
    if (glyph.width > 0)
    {
        if (shelfX + glyph.width > atlasSize)
        {
            shelfY += shelfHeight;
            shelfX = shelfHeight = 0;
        }
        if (shelfY + glyph.height > atlasSize)
            return NULL;
        glyph.u = shelfX;
        glyph.v = shelfY;
        shelfX += glyph.width;
        if (glyph.height > shelfHeight)
            shelfHeight = glyph.height;
        stbtt_MakeGlyphBitmap(&font, &atlas[(glyph.v + GLYPH_BORDER) * atlasSize + glyph.u + GLYPH_BORDER],
                              right - left, bottom - top, atlasSize, size.rasterX, size.rasterY, size.key.glyph);
        atlasDirty = true;
    }
    return &(glyphs[size.key] = glyph);
}

void UploadAtlas()
{
    if (!atlasDirty)
        return;
    if (!atlasRaster)
        atlasRaster = RwRasterCreate(atlasSize, atlasSize, 32, rwRASTERTYPETEXTURE | rwRASTERFORMAT8888);
    if (!atlasRaster)
        return;
    RwUInt8 *pPixels = RwRasterLock(atlasRaster, 0, rwRASTERLOCKWRITE | rwRASTERLOCKNOFETCH);
    if (!pPixels)
        return;
    const int stride = RwRasterGetStride(atlasRaster);
    for (int y = 0; y < atlasSize; y++)
    {
        // white, and the alpha in the fourth byte (a locked 8888 raster is B, G, R, A on every renderer)
        RwUInt8 *pRow = pPixels + y * stride;
        const unsigned char *pAlpha = &atlas[y * atlasSize];
        for (int x = 0; x < atlasSize; x++)
        {
            pRow[x * 4] = pRow[x * 4 + 1] = pRow[x * 4 + 2] = 255;
            pRow[x * 4 + 3] = pAlpha[x];
        }
    }
    RwRasterUnlock(atlasRaster);
    atlasDirty = false;
}

unsigned ReadBig(const unsigned char *p, int bytes)
{
    unsigned value = 0;
    while (bytes--)
        value = value << 8 | *p++;
    return value;
}

// the font's tables are in the file: stb_truetype takes their offsets as they are
bool TablesInFile(const std::vector<unsigned char> &file, unsigned offset)
{
    const unsigned size = (unsigned)file.size();
    if (size < 12 || offset > size - 12)
        return false;
    const unsigned tables = ReadBig(&file[offset + 4], 2);
    if (tables * 16 > size - offset - 12)
        return false;
    for (unsigned i = 0; i < tables; i++)
    {
        const unsigned char *pTable = &file[offset + 12 + i * 16];
        const unsigned start = ReadBig(pTable + 8, 4), length = ReadBig(pTable + 12, 4);
        if (start > size || length > size - start)
            return false;
    }
    return true;
}

bool ReadWholeFile(const std::string &path, std::vector<unsigned char> &file)
{
    s_native id = CFileMgr::OpenFile(path.c_str(), "rb");
    if (!id)
        return false;
    const int32 size = CFileMgr::GetTotalSize(id);
    file.resize(size > 0 ? size : 0);
    const bool read = size > 0 && CFileMgr::Read(id, (char *)&file[0], size) == size;
    CFileMgr::CloseFile(id);
    return read;
}

std::string Lower(std::string text)
{
    for (size_t i = 0; i < text.size(); i++)
        if (text[i] >= 'A' && text[i] <= 'Z')
            text[i] += 'a' - 'A';
    return text;
}

// fonts/'s font: menu.ttf or menu.otf, else the first by name. Empty when there's none
std::string FindFontFile()
{
    std::string best, bestKey;
    WIN32_FIND_DATAA found;
    HANDLE hFind = FindFirstFileA((std::string(FONT_FOLDER) + "\\*.*").c_str(), &found);
    if (hFind == INVALID_HANDLE_VALUE)
        return best;
    do
    {
        const std::string name = Lower(found.cFileName);
        if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || name.size() < 5 || name[0] == '.')
            continue;
        const std::string extension = name.substr(name.size() - 4);
        if (extension != ".ttf" && extension != ".otf")
            continue;
        const std::string key = (name.substr(0, name.size() - 4) == FONT_PREFERRED_NAME ? "0" : "1") + name;
        if (best.empty() || key < bestKey)
        {
            best = found.cFileName;
            bestKey = key;
        }
    } while (FindNextFileA(hFind, &found));
    FindClose(hFind);
    return best;
}

// Windows-1251's 0x80 to 0xbf; 0xc0 to 0xff are U+0410 to U+044F
const UInt16 windows1251[64] = {
    0x0402, 0x0403, 0x201a, 0x0453, 0x201e, 0x2026, 0x2020, 0x2021, 0x20ac, 0x2030, 0x0409, 0x2039, 0x040a,
    0x040c, 0x040b, 0x040f, 0x0452, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0x0020, 0x2122,
    0x0459, 0x203a, 0x045a, 0x045c, 0x045b, 0x045f, 0x00a0, 0x040e, 0x045e, 0x0408, 0x00a4, 0x0490, 0x00a6,
    0x00a7, 0x0401, 0x00a9, 0x0404, 0x00ab, 0x00ac, 0x00ad, 0x00ae, 0x0407, 0x00b0, 0x00b1, 0x0406, 0x0456,
    0x0491, 0x00b5, 0x00b6, 0x00b7, 0x0451, 0x2116, 0x0454, 0x00bb, 0x0458, 0x0405, 0x0455, 0x0457,
};

// The text's codes to Unicode. The game's GXT files have ASCII, and the European letters at codes of their own
// (foreign_table). A translation that replaced fonts.txd's glyphs put its letters at codes of its choice, which only
// its fonts.txd shows: fonts/codepage.txt says what they are, a "<code> <Unicode>" a line, both in hexadecimal ("80
// 0411"), or "cp1251" for a text in Windows-1251. '#' starts a comment
void LoadCodePage()
{
    int code;
    for (code = 0; code < 256; code++)
        codePage[code] = code < 0x80 ? code : ' ';
    for (code = 0; code < 128; code++)
        if (foreign_table[code] >= 0x80)
            codePage[foreign_table[code]] = 0x80 + code;

    std::vector<unsigned char> file;
    if (!ReadWholeFile(std::string(FONT_FOLDER) + "\\" + CODE_PAGE_FILE, file))
        return;
    const std::string text(file.begin(), file.end());
    size_t start = 0;
    while (start < text.size())
    {
        size_t end = text.find('\n', start);
        if (end == std::string::npos)
            end = text.size();
        std::string line = text.substr(start, end - start);
        start = end + 1;
        if (line.compare(0, 3, "\xef\xbb\xbf") == 0)  // Notepad's byte order mark
            line.erase(0, 3);
        line = line.substr(0, line.find('#'));
        unsigned from, to;
        char word[16];
        if (sscanf(line.c_str(), "%15s", word) != 1)
            continue;
        if (Lower(word) == "cp1251")
        {
            for (code = 0x80; code < 0x100; code++)
                codePage[code] = code < 0xc0 ? windows1251[code - 0x80] : 0x0410 + code - 0xc0;
        }
        else if (sscanf(line.c_str(), "%x %x", &from, &to) == 2 && from > ' ' && from < 256 && to <= 0x10ffff)
            codePage[from] = to;
        else
            fprintf(stderr, "menu font: fonts/%s: unread line: %s\n", CODE_PAGE_FILE, line.c_str());
    }
}
}  // namespace

void CMenuFont::Initialise()
{
    Shutdown();
    CFileMgr::SetDir("");
    const std::string name = FindFontFile();
    if (name.empty())
        return;  // PC's fonts

    int offset = -1;
    if (ReadWholeFile(std::string(FONT_FOLDER) + "\\" + name, fontFile) && fontFile.size() >= 12)
        offset = stbtt_GetFontOffsetForIndex(&fontFile[0], 0);
    if (offset < 0 || !TablesInFile(fontFile, offset) || !stbtt_InitFont(&font, &fontFile[0], offset))
    {
        fprintf(stderr, "menu font: fonts/%s isn't a TrueType or OpenType font this can read: the menus have PC's\n",
                name.c_str());
        Shutdown();
        return;
    }

    unitsPerEm = 1.0f / stbtt_ScaleForMappingEmToPixels(&font, 1.0f);
    int left, bottom, right, top;
    const int capital = stbtt_FindGlyphIndex(&font, 'H');
    if (capital && stbtt_GetGlyphBox(&font, capital, &left, &bottom, &right, &top) && top > 0)
        capHeight = (float)top;
    else
        capHeight = unitsPerEm * 0.7f;  // a font with no Latin capitals: about what most have

    LoadCodePage();
    memset(styleScales, 0, sizeof(styleScales));
    ResetAtlas();
    ms_bLoaded = true;
    fprintf(stderr, "menu font: fonts/%s\n", name.c_str());
}

void CMenuFont::Shutdown()
{
    ms_bLoaded = false;
    DestroyRaster();
    glyphs.clear();
    std::vector<unsigned char>().swap(atlas);
    std::vector<unsigned char>().swap(fontFile);
}

float CMenuFont::GetCharacterWidth(uint8 Character, uint8 Style, uint8 ExtraFont, float ScaleX, float ScaleY)
{
    if (ScaleX <= 0.0f)
        return 0.0f;
    return AdvanceOf(GlyphOf(Character, ExtraFont)) * WidthOf(ScaleOf(Style, ExtraFont), ScaleX, ScaleY) / ScaleX;
}

void CMenuFont::PrepareString(const CFontDetails &Details, const char *pStart, const char *pEnd)
{
    tGlyphSize size = SizeOf(Details.Style, Details.ExtraFont, Details.ScaleX, Details.ScaleY);
    bool emptied = false;
    for (const char *p = pStart; p < pEnd; p++)
    {
        if (*p == '~')
        {
            // a token: past its other '~'
            do
                p++;
            while (p < pEnd && *p != '~');
            continue;
        }
        size.key.glyph = GlyphOf((uint8)*p - ' ', Details.ExtraFont);
        if (FindGlyph(size))
            continue;
        // no room left: what's queued is drawn with the texture as it is, and the glyphs start again in an empty one.
        // PrintChar does for a string that doesn't fit in one on its own
        if (emptied)
            return;
        emptied = true;
        CFont::RenderFontBuffer();
        ResetAtlas();
        p = pStart - 1;
    }
}

void CMenuFont::SetRenderState()
{
    UploadAtlas();
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, atlasRaster);
}

void CMenuFont::PrintChar(const CFontRenderState &State, float X, float Y, uint8 Character)
{
    tGlyphSize size = SizeOf((uint8)State.Style, State.ExtraFont, State.ScaleX, State.ScaleY);
    size.key.glyph = GlyphOf(Character, State.ExtraFont);
    const tGlyph *pGlyph = FindGlyph(size);
    if (!pGlyph || atlasDirty)
    {
        // not PrepareString's (the text was longer than a texture holds): what's added so far first
        CSprite2d::RenderVertexBuffer();
        if (!pGlyph)
        {
            ResetAtlas();
            pGlyph = FindGlyph(size);
        }
        SetRenderState();
    }
    if (!pGlyph || pGlyph->width == 0 || !atlasRaster)
        return;

    // The quad in the screen's pixels: a texel of the glyph's height a pixel, the baseline on a whole one, so that the
    // letters' feet are sharp. D3D9's pixel centres are at whole coordinates, and the other renderers draw as it does
    const float texelX = size.drawX / size.rasterX, texelY = size.drawY / size.rasterY;
    const float penX = CSprite2d::ScreenX(X);
    const float penY = (float)floor(CSprite2d::ScreenY(Y + BASELINE * State.ScaleY) + 0.5f);
    const float left = penX + pGlyph->left * texelX - 0.5f;
    const float top = penY + pGlyph->top * texelY - 0.5f;
    const float right = left + pGlyph->width * texelX;
    const float bottom = top + pGlyph->height * texelY;

    // AddToBuffer puts it through the 2D transform, so back through it first
    const CRect rect((left - CSprite2d::ms_fScreenXOffset) / CSprite2d::ms_fScreenXScale,
                     (top - CSprite2d::ms_fScreenYOffset) / CSprite2d::ms_fScreenYScale,
                     (right - CSprite2d::ms_fScreenXOffset) / CSprite2d::ms_fScreenXScale,
                     (bottom - CSprite2d::ms_fScreenYOffset) / CSprite2d::ms_fScreenYScale);
    const float u0 = (float)pGlyph->u / atlasSize, v0 = (float)pGlyph->v / atlasSize;
    const float u1 = (float)(pGlyph->u + pGlyph->width) / atlasSize;
    const float v1 = (float)(pGlyph->v + pGlyph->height) / atlasSize;
    CSprite2d::AddToBuffer(rect, State.Colour, u0, v0, u1, v0, u0, v1, u1, v1);
}
