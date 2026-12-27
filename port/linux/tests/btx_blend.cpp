// The terrain blend: a material's four landscape layers and their mask, as the one picture the game draws (TxdLoad.cpp's
// BtxBlend). The reader's own section of that file is included here as it is - port/linux/CMakeLists.txt writes it out at
// configure time, from its first comment to the end of the source - and driven by BTX files this test makes, so what it
// checks is the code the game runs, not a copy of it.
//
// What it locks: which of the mask's channels weighs which layer (the packs name the layers by the channel that weighs
// them: landscapeMapR is the grass, landscapeMapA the sand and rock), the mask being read once across the cell while a
// layer repeats, the footprint averaging that keeps a repeated layer from shimmering, and the chunk the picture comes out
// as (DXT1 with its mip chain).
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

typedef uint8_t uint8;
typedef uint16_t uint16;
typedef uint32_t uint32;
typedef int32_t int32;
typedef int8_t int8;
typedef int16_t int16;
typedef uint64_t uint64;
typedef int64_t int64;
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

#include <rwcore.h>
#include <rwplcore.h>

// TxdLoad.h's, which the section's edge sampler uses (the header itself needs the game's Windows headers)
#define BTX_EDGE_SAMPLES 32
struct BtxEdges
{
    uint8 top[BTX_EDGE_SAMPLES][3], bottom[BTX_EDGE_SAMPLES][3], left[BTX_EDGE_SAMPLES][3], right[BTX_EDGE_SAMPLES][3];
};
struct BtxLayer
{
    const uint8 *pFile;
    uint32 size;
};

// the BTX section of TxdLoad.cpp, as the build wrote it out
#include "btx_section.cpp"

static int failures;

// ---- BTX files to blend: KTX 1.1, one plain RGBA8 level, behind the flags word a BTX file starts with ----

static void Put32(std::vector<uint8> &to, uint32 v)
{
    to.push_back((uint8)v);
    to.push_back((uint8)(v >> 8));
    to.push_back((uint8)(v >> 16));
    to.push_back((uint8)(v >> 24));
}

// a BTX file of one plain RGBA8 level. The flags word is the reader's own: BTX_HAS_ALPHA (0x02) where the alpha channel
// is a value of the picture's, as a terrain's mask is (a layer's is opaque)
static std::vector<uint8> BtxFile(uint32 width, uint32 height, uint32 flags, void (*pixel)(uint32, uint32, uint8 *))
{
    std::vector<uint8> file;
    Put32(file, flags);
    static const uint8 ktxIdentifier[12] = {0xAB, 'K', 'T', 'X', ' ', '1', '1', 0xBB, '\r', '\n', 0x1A, '\n'};
    file.insert(file.end(), ktxIdentifier, ktxIdentifier + 12);
    Put32(file, 0x04030201);  // endianness
    Put32(file, 0x1401);      // glType: unsigned byte
    Put32(file, 1);           // glTypeSize
    Put32(file, 0x1908);      // glFormat: RGBA
    Put32(file, 0x8058);      // glInternalFormat: RGBA8
    Put32(file, 0x1908);      // glBaseInternalFormat
    Put32(file, width);
    Put32(file, height);
    Put32(file, 0);  // pixelDepth
    Put32(file, 0);  // numberOfArrayElements
    Put32(file, 1);  // numberOfFaces
    Put32(file, 1);  // numberOfMipmapLevels: one level, the reader halves the rest
    Put32(file, 0);  // bytesOfKeyValueData
    Put32(file, width * height * 4);
    for (uint32 y = 0; y < height; y++)
        for (uint32 x = 0; x < width; x++)
        {
            uint8 texel[4];
            pixel(x, y, texel);
            file.insert(file.end(), texel, texel + 4);
        }
    return file;
}

static uint8 gSolid[4];
static void SolidPixel(uint32, uint32, uint8 *texel)
{
    texel[0] = gSolid[0];
    texel[1] = gSolid[1];
    texel[2] = gSolid[2];
    texel[3] = 255;
}
static std::vector<uint8> Solid(uint32 size, uint8 r, uint8 g, uint8 b)
{
    gSolid[0] = r;
    gSolid[1] = g;
    gSolid[2] = b;
    return BtxFile(size, size, 0, SolidPixel);
}

// a mask whose left half is one weight and right half another (r, g, b, a)
static uint8 gMaskLeft[4], gMaskRight[4];
static uint32 gMaskWidth;
static void MaskPixel(uint32 x, uint32, uint8 *texel)
{
    const uint8 *from = x * 2 < gMaskWidth ? gMaskLeft : gMaskRight;
    for (uint32 c = 0; c < 4; c++)
        texel[c] = from[c];
}
static std::vector<uint8> Mask(uint32 size, uint8 lr, uint8 lg, uint8 lb, uint8 la, uint8 rr, uint8 rg, uint8 rb,
                               uint8 ra)
{
    gMaskLeft[0] = lr;
    gMaskLeft[1] = lg;
    gMaskLeft[2] = lb;
    gMaskLeft[3] = la;
    gMaskRight[0] = rr;
    gMaskRight[1] = rg;
    gMaskRight[2] = rb;
    gMaskRight[3] = ra;
    gMaskWidth = size;
    return BtxFile(size, size, 0x02, MaskPixel);  // BTX_HAS_ALPHA: the weight in the alpha channel is a value
}

// a layer with one marked texel in each of its own copies: a 1 x 1 white texel at its corner, black everywhere else
static void MarkPixel(uint32 x, uint32 y, uint8 *texel)
{
    const bool bMark = x == 0 && y == 0;
    texel[0] = texel[1] = texel[2] = (uint8)(bMark ? 255 : 0);
    texel[3] = 255;
}

// a layer of alternating light and dark texels: every footprint of two texels of it averages to the same grey
static void CheckerPixel(uint32 x, uint32 y, uint8 *texel)
{
    const uint8 value = (uint8)(((x ^ y) & 1) ? 255 : 0);
    texel[0] = texel[1] = texel[2] = value;
    texel[3] = 255;
}

// ---- the chunk's levels, either way it comes: a small picture is plain 888, a big one DXT1 ----

struct Chunk
{
    std::vector<uint8> data;
    uint32 width, height;
};

// the chunk's level 0's texel: 888's B, G, R, A, or DXT1's block. A native texture's header is 88 bytes behind the
// chunk's own 24, then every level's size word (TxdLoad's AddNativeHeader, AddBytes and BtxAddLevel)
static void Level0Texel(const Chunk &chunk, uint32 x, uint32 y, uint8 *rgba)
{
    const uint8 *bytes = &chunk.data[24 + 88 + 4];
    if (chunk.width * chunk.height <= 32 * 32)
    {
        const uint8 *texel = bytes + (y * chunk.width + x) * 4;
        rgba[0] = texel[2];
        rgba[1] = texel[1];
        rgba[2] = texel[0];
        rgba[3] = texel[3];
        return;
    }

    const uint8 *block = bytes + (y / 4 * (chunk.width / 4) + x / 4) * 8;
    const uint32 c0 = block[0] | block[1] << 8, c1 = block[2] | block[3] << 8;
    uint8 palette[4][3];
    const uint32 colours[2] = {c0, c1};
    for (uint32 i = 0; i < 2; i++)
    {
        palette[i][0] = (uint8)((colours[i] >> 11 & 31) * 255 / 31);
        palette[i][1] = (uint8)((colours[i] >> 5 & 63) * 255 / 63);
        palette[i][2] = (uint8)((colours[i] & 31) * 255 / 31);
    }
    for (uint32 c = 0; c < 3; c++)
    {
        if (c0 > c1)
        {
            palette[2][c] = (uint8)((2 * palette[0][c] + palette[1][c]) / 3);
            palette[3][c] = (uint8)((palette[0][c] + 2 * palette[1][c]) / 3);
        }
        else
        {
            palette[2][c] = (uint8)((palette[0][c] + palette[1][c]) / 2);
            palette[3][c] = 0;
        }
    }
    const uint32 bits = block[4] | block[5] << 8 | block[6] << 16 | (uint32)block[7] << 24;
    const uint32 index = bits >> (2 * ((y % 4) * 4 + x % 4)) & 3;
    for (uint32 c = 0; c < 3; c++)
        rgba[c] = palette[index][c];
    rgba[3] = 255;
}

static bool Near(const uint8 *texel, uint8 r, uint8 g, uint8 b)
{
    // DXT1's colours are 565's, so a block's aren't quite the source's
    const int tolerance = 10;
    return texel[0] >= r - tolerance && texel[0] <= r + tolerance && texel[1] >= g - tolerance &&
           texel[1] <= g + tolerance && texel[2] >= b - tolerance && texel[2] <= b + tolerance;
}

// ---- the blend itself ----

static bool Blend(const std::vector<uint8> &a, const std::vector<uint8> &b, const std::vector<uint8> &g,
                  const std::vector<uint8> &r, const std::vector<uint8> &mask, Chunk &chunk, std::string &why)
{
    const std::vector<uint8> *sources[4] = {&a, &b, &g, &r};
    BtxLayer layers[4];
    for (int i = 0; i < 4; i++)
    {
        layers[i].pFile = sources[i]->empty() ? NULL : &(*sources[i])[0];
        layers[i].size = (uint32)sources[i]->size();
    }
    BtxLayer maskLayer;
    maskLayer.pFile = mask.empty() ? NULL : (const uint8 *)&mask[0];
    maskLayer.size = (uint32)mask.size();

    why.clear();
    if (!BtxBlend(layers, maskLayer, chunk.data, why))
        return false;

    // the picture's size, 2 bytes each in the native header (AddNativeHeader's AddBytes of width and height, after the
    // chunk's 24 bytes, the filter word and the name and mask)
    // the chunk's 24 bytes, rwID_PCD3D9, the filter word, the name and mask, the raster's format and D3D's
    const size_t size = 24 + 4 + 4 + 2 * rwTEXTUREBASENAMELENGTH + 4 + 4;
    chunk.width = chunk.data[size] | chunk.data[size + 1] << 8;
    chunk.height = chunk.data[size + 2] | chunk.data[size + 3] << 8;
    return true;
}

// one texel of the blend against what it should be
static void Check(const char *what, const Chunk &chunk, uint32 x, uint32 y, uint8 r, uint8 g, uint8 b)
{
    uint8 texel[4] = {0, 0, 0, 0};
    Level0Texel(chunk, x, y, texel);
    const bool ok = Near(texel, r, g, b);
    printf("%s %s (texel %u,%u = %u,%u,%u; expected %u,%u,%u)\n", ok ? "ok  " : "FAIL", what, x, y, texel[0],
           texel[1], texel[2], r, g, b);
    if (!ok)
        failures++;
}

static void CheckBool(const char *what, bool ok, const char *detail)
{
    printf("%s %s%s%s\n", ok ? "ok  " : "FAIL", what, detail[0] ? ": " : "", detail);
    if (!ok)
        failures++;
}

// the mask weighs a layer by the channel of the layer's own letter: landscapeMapR by red, G by green, B by blue, A by
// alpha - the packs' ground is grass in R and the sand and rock the shore and the seabed show in A
static void WeightChecks()
{
    const std::vector<uint8> a = Solid(4, 200, 0, 0), b = Solid(4, 0, 200, 0), g = Solid(4, 0, 0, 200),
                             r = Solid(4, 200, 200, 0), none;

    Chunk chunk;
    std::string why;

    struct
    {
        const char *what;
        std::vector<uint8> mask;
        uint8 red, green, blue;
    } cases[] = {
        {"mask red only: layer R", Mask(4, 255, 0, 0, 0, 255, 0, 0, 0), 200, 200, 0},
        {"mask green only: layer G", Mask(4, 0, 255, 0, 0, 0, 255, 0, 0), 0, 0, 200},
        {"mask blue only: layer B", Mask(4, 0, 0, 255, 0, 0, 0, 255, 0), 0, 200, 0},
        {"mask alpha only: layer A", Mask(4, 0, 0, 0, 255, 0, 0, 0, 255), 200, 0, 0},
        {"mask all four: all four averaged", Mask(4, 255, 255, 255, 255, 255, 255, 255, 255), 100, 100, 50},
        {"empty mask: layer A alone", Mask(4, 0, 0, 0, 0, 0, 0, 0, 0), 200, 0, 0},
    };

    for (uint32 i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
    {
        if (!Blend(a, b, g, r, cases[i].mask, chunk, why))
        {
            printf("FAIL %s (why: %s)\n", cases[i].what, why.c_str());
            failures++;
            continue;
        }
        Check(cases[i].what, chunk, chunk.width / 2, chunk.height / 2, cases[i].red, cases[i].green, cases[i].blue);
    }

    // a layer the material doesn't have draws as the first, so its weight changes nothing
    if (Blend(a, b, g, none, Mask(4, 255, 0, 0, 0, 255, 0, 0, 0), chunk, why))
        Check("no layer R: its weight goes to the first", chunk, chunk.width / 2, chunk.height / 2, 200, 0, 0);
    else
    {
        printf("FAIL no layer R (why: %s)\n", why.c_str());
        failures++;
    }

    // the packs' own ground: A is the sand and rock (T_lnd_SandRocky_A_M), R the grass (T_lnd_GrassGreen_A_S), so the
    // field the mask calls grass comes out green and the ocean floor it calls sand and rock comes out sandy
    const std::vector<uint8> sandRock = Solid(4, 190, 170, 130), rock = Solid(4, 120, 120, 120),
                             sand = Solid(4, 205, 190, 140), grass = Solid(4, 60, 140, 60);
    // the left half the field: red (the grass), the right half the ocean floor: alpha (the sand and rock)
    if (Blend(sandRock, rock, sand, grass, Mask(4, 255, 0, 0, 0, 0, 0, 0, 255), chunk, why))
    {
        Check("the field's mask is grass: layer R", chunk, chunk.width / 4, chunk.height / 2, 60, 140, 60);
        Check("the ocean floor's mask is sand and rock: layer A", chunk, chunk.width * 3 / 4, chunk.height / 2, 190,
              170, 130);
    }
    else
    {
        printf("FAIL the packs' own ground (why: %s)\n", why.c_str());
        failures++;
    }
}

// the mask covers the cell once, a layer eight times: the mask's halves don't repeat across the picture, and a layer's
// own texels do
static void RepeatChecks()
{
    Chunk chunk;
    std::string why;
    const std::vector<uint8> black = Solid(4, 0, 0, 0), none;

    // the mask's left half is the grass layer's, its right half the sand and rock one: exactly one boundary, at the
    // middle, however many times the layers repeat
    const std::vector<uint8> sandRock = Solid(4, 190, 170, 130), grass = Solid(4, 60, 140, 60);
    if (!Blend(sandRock, none, none, grass, Mask(16, 255, 0, 0, 0, 0, 0, 0, 255), chunk, why))
    {
        printf("FAIL the mask's halves (why: %s)\n", why.c_str());
        failures++;
        return;
    }
    // a quarter in and three quarters in: the mask's own texels, not its wrap at the picture's edge
    Check("the mask's left half holds across the picture", chunk, chunk.width / 8, chunk.height / 2, 60, 140, 60);
    Check("the mask's left half holds to the middle", chunk, chunk.width * 2 / 5, chunk.height / 2, 60, 140, 60);
    Check("the mask's right half holds across the picture", chunk, chunk.width * 7 / 8, chunk.height / 2, 190, 170,
          130);

    // the first layer's one marked texel, in a mask that only weighs the first layer: it's drawn once per repeat of the
    // layer, so the picture has eight of them across, not one
    const std::vector<uint8> marked = BtxFile(4, 4, 0, MarkPixel);
    if (!Blend(marked, none, none, none, Mask(4, 0, 0, 0, 255, 0, 0, 0, 255), chunk, why))
    {
        printf("FAIL a layer's repeats (why: %s)\n", why.c_str());
        failures++;
        return;
    }
    uint32 marks = 0;
    for (uint32 x = 0; x < chunk.width; x++)
    {
        uint8 texel[4];
        Level0Texel(chunk, x, 0, texel);
        if (texel[0] > 128)
            marks++;
    }
    const uint32 repeat = chunk.width / 4;  // the layer is 4 texels wide, so one repeat is that many of the picture's
    char detail[128];
    snprintf(detail, sizeof(detail), "%u marked texels across, one per repeat of %u", marks, repeat);
    CheckBool("a layer repeats eight times across the cell", marks == 8, detail);

    // the cell's picture is the biggest layer's size eight times over, down to the cap of 2048
    const std::vector<uint8> checker = BtxFile(512, 512, 0, CheckerPixel);
    if (Blend(checker, none, none, none, Mask(4, 0, 0, 0, 255, 0, 0, 0, 255), chunk, why))
    {
        snprintf(detail, sizeof(detail), "%u x %u", chunk.width, chunk.height);
        CheckBool("a 512 layer makes a 2048 picture", chunk.width == 2048 && chunk.height == 2048, detail);

        // and its texels average what they cover: a 512 layer in a 2048 picture is two texels a texel, and the
        // checkerboard's light and dark pair gives one grey everywhere rather than the checker's own shimmer
        uint8 low[4] = {255, 255, 255, 0}, high[4] = {0, 0, 0, 0};
        for (uint32 x = 0; x < chunk.width; x += 61)
        {
            uint8 texel[4];
            Level0Texel(chunk, x, chunk.height / 3, texel);
            for (uint32 c = 0; c < 3; c++)
            {
                low[c] = MIN(low[c], texel[c]);
                high[c] = MAX(high[c], texel[c]);
            }
        }
        snprintf(detail, sizeof(detail), "%u to %u", low[0], high[0]);
        CheckBool("the two texels a footprint covers are averaged", low[0] >= 120 && high[0] <= 136, detail);
    }
    else
    {
        printf("FAIL a 512 layer (why: %s)\n", why.c_str());
        failures++;
    }
}

// a material without its first layer gets no picture: it keeps what it had
static void NoFirstLayerCheck()
{
    BtxLayer layers[4] = {{NULL, 0}, {NULL, 0}, {NULL, 0}, {NULL, 0}};
    const std::vector<uint8> mask = Mask(4, 255, 0, 0, 0, 255, 0, 0, 0);
    BtxLayer maskLayer;
    maskLayer.pFile = &mask[0];
    maskLayer.size = (uint32)mask.size();
    std::vector<uint8> chunk;
    std::string why;
    const bool ok = !BtxBlend(layers, maskLayer, chunk, why);
    char detail[256];
    snprintf(detail, sizeof(detail), "%s", why.c_str());
    CheckBool("no first layer: no blend", ok, detail);
}

int main()
{
    WeightChecks();
    RepeatChecks();
    NoFirstLayerCheck();

    printf("%s (%d failed)\n", failures == 0 ? "all checks passed" : "CHECKS FAILED", failures);
    return failures == 0 ? 0 : 1;
}
