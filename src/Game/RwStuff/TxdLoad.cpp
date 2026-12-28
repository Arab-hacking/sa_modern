#include "../Core/dma.h"
#include "../Core/Directory.h"
#include "../Core/FileMgr.h"
#include "../Core/Pad.h"
#include "../Core/Timer.h"
#include "../Effects/fx.h"
#include "../FrontEnd/loadingscreen.h"
#include "../Maths/Rect.h"
#include "../Renderer/color.h"
#include "../Renderer/font.h"
#include "../Renderer/sprite2d.h"
#include "../Text/text.h"
#include "../skeleton/skeleton.h"
#include <rwcore.h>
#include <rpanisot.h>
#include <string.h>
#include <vector>
// the original's file works out Camera.h's constants at startup (8556a0, #383)
#include "../Core/Camera.h"

// gGameState and MessageLoop
#include "../win/osw.h"
// DoRWStuffStartOfFrame, DoRWStuffEndOfFrame (PC's takes nothing, where Android's takes a bool) and LoadingScreen
#include "../Core/Main.h"
#include "TxdLoad.h"
#include "handy.h"

// The numbers left bare in this file (#4452): ConvertingTexturesScreen's layout on the 640 x 448 screen (the bar, the
// box and the text, scaled by HUD_STRETCH_X/Y), its CRGBA colours and font scale, and DoRWStuffStartOfFrame's full alpha,
// written as literals by Android's TxdLoad.cpp too; CreateTxdImageForVideoCard's sizes are explained at its FAKEMATCH

typedef struct _rwStreamTexDictionary rwStreamTexDictionary;

struct _rwStreamTexDictionary
{
    RwUInt16 numTextures;  // 0x0
    RwUInt16 deviceId;  // 0x2
};

// Android's, defined the other way round: the original's .bss (c87fe8-c88000) has them in Android's order, and the
// precompiled header lays out the last defined first
// labelled anisotropySupported: PC's counterpart of Android's CheckAniso (isAnisotropySupported, 0x746940) sets it from
// the D3D9 caps
bool AnisoAvailable;
int32 rasNumLoaded;
float rasLoadTime;
int32 texNumLoaded;
float texLoadTime;

static int32 numberTextures = -1;
static int32 streamPosition;

RwTexture *destroyTexture(RwTexture *pTexture, void *data)
{
    RwTextureDestroy(pTexture);

    return NULL;
}

RwTexture *RwTextureGtaStreamRead(RwStream *stream)
{
    RwUInt32 size, version;
    RwTexture *pTexture;

    if (!RwStreamFindChunk(stream, rwID_TEXTURENATIVE, &size, &version))
    {
        return NULL;
    }

    float t = CTimer::GetCurrentTimeInCycles() / (float)CTimer::GetCyclesPerMillisecond();

    if (!RWSRCGLOBAL(stdFunc[rwSTANDARDNATIVETEXTUREREAD])(stream, &pTexture, size))
    {
        return NULL;
    }

    if (gGameState == 8)  // GameState.h's GS_INIT_PLAYING_GAME (a header this unit doesn't include)
    {
        t = CTimer::GetCurrentTimeInCycles() / (float)CTimer::GetCyclesPerMillisecond() - t;
        texLoadTime = (texLoadTime * texNumLoaded + t) / (texNumLoaded + 1);
        texNumLoaded++;
    }

    // PC's returns early here, where Android's wraps the filter mode in if (pTexture), and sets the anisotropy too
    if (!pTexture)
    {
        return NULL;
    }

    uint32 texFilterMode = RwTextureGetFilterMode(pTexture);

    if (texFilterMode == rwFILTERNEAREST)
    {
        RwTextureSetFilterMode(pTexture, rwFILTERLINEAR);
    }
    else if (texFilterMode == rwFILTERMIPNEAREST)
    {
        RwTextureSetFilterMode(pTexture, rwFILTERMIPLINEAR);
    }

    if (AnisoAvailable)
    {
        if (RpAnisotTextureGetMaxAnisotropy(pTexture) >= 1 && g_fx.GetFxQuality() >= FX_QUALITY_HIGH)
        {
            RpAnisotTextureSetMaxAnisotropy(pTexture, RpAnisotGetMaxSupportedMaxAnisotropy());
        }
    }

    return pTexture;
}

RwTexDictionary *RwTexDictionaryGtaStreamRead(RwStream *pStream)
{
    RwUInt32 size, version;
    rwStreamTexDictionary binTexDict;
    RwTexDictionary *texDict;

    if (!RwStreamFindChunk(pStream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if (RwStreamRead(pStream, &binTexDict, size) != size)
    {
        return NULL;
    }

    texDict = RwTexDictionaryCreate();
    if (!texDict)
    {
        return NULL;
    }

    while (binTexDict.numTextures--)
    {
        RwTexture *pTexture = RwTextureGtaStreamRead(pStream);

        if (!pTexture)
        {
            RwTexDictionaryForAllTextures(texDict, destroyTexture, NULL);
            RwTexDictionaryDestroy(texDict);
            return NULL;
        }

        RwTexDictionaryAddTexture(texDict, pTexture);
    }

    return texDict;
}

RwTexDictionary *RwTexDictionaryGtaStreamRead1(RwStream *pStream)
{
    RwUInt32 size, version;
    rwStreamTexDictionary binTexDict;
    RwTexDictionary *texDict;

    numberTextures = 0;

    if (!RwStreamFindChunk(pStream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if (RwStreamRead(pStream, &binTexDict, size) != size)
    {
        return NULL;
    }

    texDict = RwTexDictionaryCreate();
    if (!texDict)
    {
        return NULL;
    }

    numberTextures = binTexDict.numTextures / 2;

    while (binTexDict.numTextures > numberTextures)
    {
        RwTexture *pTexture = RwTextureGtaStreamRead(pStream);

        if (!pTexture)
        {
            RwTexDictionaryForAllTextures(texDict, destroyTexture, NULL);
            RwTexDictionaryDestroy(texDict);
            return NULL;
        }

        RwTexDictionaryAddTexture(texDict, pTexture);
        binTexDict.numTextures--;
    }

    numberTextures = binTexDict.numTextures;
    streamPosition = pStream->Type.memory.position;

    return texDict;
}

RwTexDictionary *RwTexDictionaryGtaStreamRead2(RwStream *pStream, RwTexDictionary *texDict)
{
    RwStreamSkip(pStream, streamPosition - pStream->Type.memory.position);

    while (numberTextures--)
    {
        RwTexture *pTexture = RwTextureGtaStreamRead(pStream);

        if (!pTexture)
        {
            RwTexDictionaryForAllTextures(texDict, destroyTexture, NULL);
            RwTexDictionaryDestroy(texDict);
            return NULL;
        }

        RwTexDictionaryAddTexture(texDict, pTexture);
    }

    return texDict;
}

// PC's reads with CFileMgr::Read, where Android's uses ReadEndian
void ReadVideoCardCapsFile(uint32 &regRasterType32, uint32 &regRasterType24, uint32 &regRasterType16,
                           uint32 &regRasterType8)
{
    regRasterType32 = -1;
    regRasterType24 = -1;
    regRasterType16 = -1;
    regRasterType8 = -1;

    s_native fid = CFileMgr::OpenFile("DATA\\CAPS.DAT", "rb");
    if (fid)
    {
        CFileMgr::Read(fid, (char *)&regRasterType32, sizeof(regRasterType32));
        CFileMgr::Read(fid, (char *)&regRasterType24, sizeof(regRasterType24));
        CFileMgr::Read(fid, (char *)&regRasterType16, sizeof(regRasterType16));
        CFileMgr::Read(fid, (char *)&regRasterType8, sizeof(regRasterType8));
        CFileMgr::CloseFile(fid);
    }
}

bool CanVideoCardDoDXT()
{
    return true;
}

bool CheckVideoCardCaps()
{
    return true;
}

// PC's calls MessageLoop first, and its scales multiply by the screen size over 640 or 448 (Android's divide first and
// multiply after, which cl folds into one constant)
void ConvertingTexturesScreen(uint32 num, uint32 total, const char *pMsg)
{
    float y = 80.0f;  // unused: libGTASA's DWARF (439, its location list holds 80.0f)

    MessageLoop();

    if (DoRWStuffStartOfFrame(0, 0, 0, 0, 0, 0, 255))
    {
        CFont::InitPerFrame();
        DefinedState2d();

        CLoadingScreen::RenderSplash();

        // Widescreen (#5554): the progress box is drawn on the splash, as a 4:3 screen in the middle
        CSprite2d::BeginCentred43();
        CSprite2d::DrawRect(CRect(200.0f * HUD_STRETCH_X,
                                  240.0f * HUD_MULT_Y,
                                  440.0f * HUD_STRETCH_X,
                                  248.0f * HUD_MULT_Y),
                            CRGBA(64, 64, 64, 255));

        float barSize = (float)num / (float)total;

        CSprite2d::DrawRect(CRect(200.0f * HUD_STRETCH_X,
                                  240.0f * HUD_MULT_Y,
                                  (200.0f + barSize * 240.0f) * HUD_STRETCH_X,
                                  248.0f * HUD_MULT_Y),
                            CRGBA(255, 217, 106, 255));
        CSprite2d::DrawRect(CRect(120.0f * HUD_STRETCH_X,
                                  150.0f * HUD_MULT_Y,
                                  RsGlobal.screenWidth - 120.0f * HUD_STRETCH_X,
                                  RsGlobal.screenHeight - 220.0f * HUD_MULT_Y),
                            CRGBA(50, 50, 50, 210));

        CFont::SetBackground(false, false);
        CFont::SetProportional(true);
        CFont::SetScale(0.45 * HUD_STRETCH_X,
                        0.7 * HUD_MULT_Y);
        CFont::SetWrapx(RsGlobal.screenWidth - 170.0f * HUD_STRETCH_X);
        CFont::SetOrientation(FO_LEFT);
        CFont::SetColor(CRGBA(255, 217, 106, 255));
        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);

        CFont::PrintString(170.0f * HUD_STRETCH_X,
                           160.0f * HUD_MULT_Y, TheText.Get(pMsg));

        RenderFontBuffer();
        CSprite2d::EndCentred43();
        DoRWStuffEndOfFrame();
    }
}

void DealWithTxdWriteError(uint32 num, uint32 total, const char *pError)
{
    while (!RsGlobal.quit)
    {
        ConvertingTexturesScreen(num, total, pError);
        CPad::UpdatePads();

        if (CPad::GetPad(0)->GetEscapeJustDown())
            break;
    }

    RsGlobal.quit = FALSE;
    LoadingScreen(NULL, NULL, NULL);
    RsGlobal.quit = TRUE;
}

// libGTASA's DWARF keeps this function's five locals, in this order and at these lines: filename (char[64], 503), i
// (int32, 504), pZero (char *, 505), pDirectory (CDirectory *, 506) and dirInfo (CDirectory::DirectoryInfo, 507), all
// at function scope. Only pDirectory's allocation has rows (506); the next row is the return (612), so clang compiled
// lines 508-611 out, and PC keeps only the allocations ahead of them: 0x800 bytes, then the directory, with neither
// freed. pZero's 0x800 comes ahead of the directory on PC and its declaration is the line before pDirectory's, so it is
// pZero's initialiser (clang drops an unused new[]; cl keeps it)
bool CreateTxdImageForVideoCard()
{
    char filename[64];
    int32 i;
    char *pZero = new char[2048];
    CDirectory *pDirectory = new CDirectory(5000);
    CDirectory::DirectoryInfo dirInfo;

    // FAKEMATCH (#4216): a dead block that holds the function in cl's emission order (the bytes are the same without
    // it), whose text is partly inferred. Backed: the locals above and their types (a sector-sized buffer named for
    // zeroes, a 5000-entry directory, a DirectoryInfo and a 64-character filename, so the image of the texture
    // dictionaries and its directory were built here); the DealWithTxdWriteError call (the original's copy, 7315a0,
    // comes out after DealWithTxdWriteError, which nothing in the exe calls, and with no call it comes out first, ahead
    // of ConvertingTexturesScreen), whose (num, total) take the loop's i of the directory's 5000; and AddItem, the only
    // CDirectory member that takes a DirectoryInfo. Inferred: the `if (0)` (what compiled it out on both is unknown),
    // the name and padding statements, the error's condition and its message key (TheText's key; none is known), the
    // frees (neither binary frees either allocation, which doesn't show the original did so in the part it compiled
    // out), and the writing itself, whose locals (a stream or file id) would have been in an inner block, since the
    // function's own scope has none
    if (0)
    {
        memset(pZero, 0, 2048);
        for (i = 0; i < 5000; i++)
        {
            strcpy(dirInfo.name, filename);
            if (dirInfo.size == 0)
                DealWithTxdWriteError(i, 5000, filename);
            pDirectory->AddItem(dirInfo);
        }
        delete pDirectory;
        delete[] pZero;
    }

    return true;
}

// BTX textures (textures/*.bpc's files), not PC's from here to the file's end. A BTX file is a 32-bit flags word, then
// a KTX 1.1 file: a 64-byte header, key and value pairs, and each mip level's size and data. The levels are ASTC blocks,
// which no D3D9 card takes, or plain pixels. BtxDecode turns one into the native texture chunk a TXD would have (DXT1 or
// DXT5, or 8888 for a small or oddly sized one), so RwTextureGtaStreamRead makes the texture on every platform. It
// touches nothing but its arguments, so CTxdStore's threads run it

#define STB_DXT_STATIC
#define STB_DXT_IMPLEMENTATION
#include "../../../thirdparty/stb/stb_dxt.h"

namespace
{
// the BTX flags: 0x02 says the picture has an alpha channel, and 0x0C (either bit) picks the plain path below whatever
// glType says - the flag word's own way of saying the same thing, as MapViewerCpp's reader takes it
const uint32 BTX_HAS_ALPHA = 0x02;
const uint32 BTX_PLAIN = 0x0C;

const uint32 KTX_HEADER_SIZE = 64;
const uint32 KTX_ENDIANNESS = 0x04030201;
const uint32 KTX_MAX_TEXTURE_SIZE = 8192;  // KTX_MAX_SIZE in MapViewerCpp's reader
const uint32 KTX_MAX_LEVELS = 16;          // more than a 1 x 1-down chain of any texture the packs have

// the OpenGL enums KTX names its formats with
enum
{
    KTX_UNSIGNED_BYTE = 0x1401,
    KTX_UNSIGNED_SHORT_4_4_4_4 = 0x8033,
    KTX_UNSIGNED_SHORT_5_5_5_1 = 0x8034,
    KTX_UNSIGNED_SHORT_5_6_5 = 0x8363,
    KTX_UNSIGNED_SHORT_5_6_5_REV = 0x8364,
    KTX_RGB = 0x1907,
    KTX_RGBA = 0x1908,
    KTX_RGB8 = 0x8051,
    KTX_RGBA8 = 0x8058,
    KTX_ASTC_FIRST = 0x93B0,  // RGBA_ASTC_4x4, then the other 13 block sizes
    KTX_ASTC_SRGB_FIRST = 0x93D0
};

// the native texture chunk's fields (d3d9texdic.c's _rwD3D9NativeTexture and _rwD3D9NativeRaster)
enum
{
    NATIVE_D3DFMT_A8R8G8B8 = 21,
    NATIVE_D3DFMT_X8R8G8B8 = 22,
    NATIVE_D3DFMT_DXT1 = 0x31545844,
    NATIVE_D3DFMT_DXT5 = 0x35545844,
    NATIVE_ALPHA = 1,
    NATIVE_COMPRESSED = 8
};
const uint32 NATIVE_HEADER_SIZE = 88;  // both structures
const uint32 NATIVE_LIBRARY_ID = 0x1803FFFF;  // 3.6.0.3, as the game's TXDs have

// a texture of at most this many pixels stays uncompressed: DXT would save little
const uint32 BTX_MIN_DXT_PIXELS = 32 * 32;

const uint8 AstcBlockSizes[14][2] = {{4, 4}, {5, 4}, {5, 5}, {6, 5}, {6, 6}, {8, 5}, {8, 6},
                                     {8, 8}, {10, 5}, {10, 6}, {10, 8}, {10, 10}, {12, 10}, {12, 12}};

const int32 ASTC_MAX_WEIGHTS = 64;
const int32 ASTC_MAX_COLOUR_VALUES = 18;
const int32 ASTC_MAX_TEXELS = 12 * 12;

// How a range of numbers is stored: each has `bits` bits and maybe a trit or a quint above them
struct AstcRange
{
    uint8 trits, quints, bits;
};

// the weight ranges a block mode names: 2, 3, 4, 5, 6, 8, then with its precision bit 10, 12, 16, 20, 24, 32 levels
const AstcRange AstcWeightRanges[12] = {{0, 0, 1}, {1, 0, 0}, {0, 0, 2}, {0, 1, 0}, {1, 0, 1}, {0, 0, 3},
                                        {0, 1, 1}, {1, 0, 2}, {0, 0, 4}, {0, 1, 2}, {1, 0, 3}, {0, 0, 5}};

// the endpoint colours' ranges, the biggest first: 256 levels down to 6
const AstcRange AstcColourRanges[17] = {{0, 0, 8}, {1, 0, 6}, {0, 1, 5}, {0, 0, 7}, {1, 0, 5}, {0, 1, 4},
                                        {0, 0, 6}, {1, 0, 4}, {0, 1, 3}, {0, 0, 5}, {1, 0, 3}, {0, 1, 2},
                                        {0, 0, 4}, {1, 0, 2}, {0, 1, 1}, {0, 0, 3}, {1, 0, 1}};

// the bits a sequence of numbers in a range takes: five trits share 8 bits, three quints 7
int32 AstcSequenceBits(const AstcRange &range, int32 count)
{
    int32 bits = count * range.bits;
    if (range.trits)
        bits += (count * 8 + 4) / 5;
    if (range.quints)
        bits += (count * 7 + 2) / 3;
    return bits;
}

// `count` bits (at most 16) at a bit place of a 16-byte block; those past its end are 0
uint32 AstcBits(const uint8 *pBlock, int32 posn, int32 count)
{
    uint32 value = 0;
    for (int32 i = 0; i < 3; i++)
    {
        const int32 byte = (posn >> 3) + i;
        if (byte < 16)
            value |= (uint32)pBlock[byte] << (i * 8);
    }
    return value >> (posn & 7) & ((1u << count) - 1);
}

void AstcDecodeTrits(uint32 packed, uint8 *pTrits)
{
    uint32 c;
    if ((packed >> 2 & 7) == 7)
    {
        c = (packed >> 5 & 7) << 2 | (packed & 3);
        pTrits[4] = pTrits[3] = 2;
    }
    else
    {
        c = packed & 0x1f;
        if ((packed >> 5 & 3) == 3)
        {
            pTrits[4] = 2;
            pTrits[3] = packed >> 7 & 1;
        }
        else
        {
            pTrits[4] = packed >> 7 & 1;
            pTrits[3] = packed >> 5 & 3;
        }
    }
    if ((c & 3) == 3)
    {
        pTrits[2] = 2;
        pTrits[1] = c >> 4 & 1;
        pTrits[0] = (c >> 3 & 1) << 1 | (c >> 2 & 1 & ~(c >> 3 & 1));
    }
    else if ((c >> 2 & 3) == 3)
    {
        pTrits[2] = pTrits[1] = 2;
        pTrits[0] = c & 3;
    }
    else
    {
        pTrits[2] = c >> 4 & 1;
        pTrits[1] = c >> 2 & 3;
        pTrits[0] = (c >> 1 & 1) << 1 | (c & 1 & ~(c >> 1 & 1));
    }
}

void AstcDecodeQuints(uint32 packed, uint8 *pQuints)
{
    if ((packed >> 1 & 3) == 3 && (packed >> 5 & 3) == 0)
    {
        const uint32 q0 = packed & 1;
        pQuints[2] = q0 << 2 | (packed >> 4 & 1 & ~q0) << 1 | (packed >> 3 & 1 & ~q0);
        pQuints[1] = pQuints[0] = 4;
        return;
    }
    uint32 c;
    if ((packed >> 1 & 3) == 3)
    {
        pQuints[2] = 4;
        c = (packed >> 3 & 3) << 3 | (~(packed >> 5) & 3) << 1 | (packed & 1);
    }
    else
    {
        pQuints[2] = packed >> 5 & 3;
        c = packed & 0x1f;
    }
    if ((c & 7) == 5)
    {
        pQuints[1] = 4;
        pQuints[0] = c >> 3 & 3;
    }
    else
    {
        pQuints[1] = c >> 3 & 3;
        pQuints[0] = c & 7;
    }
}

// A sequence of numbers: each one's bits into pBits and its trit or quint into pDigits
void AstcReadSequence(const uint8 *pBlock, int32 posn, const AstcRange &range, int32 count, uint8 *pBits, uint8 *pDigits)
{
    // where a group's shared bits go: after each number's own, so many
    static const uint8 tritBits[5] = {2, 2, 1, 2, 1};
    static const uint8 quintBits[3] = {3, 2, 2};
    const int32 groupSize = range.trits ? 5 : range.quints ? 3 : 1;
    const int32 end = posn + AstcSequenceBits(range, count);

    for (int32 first = 0; first < count; first += groupSize)
    {
        uint32 packed = 0;
        int32 packedBits = 0;
        for (int32 i = 0; i < groupSize; i++)
        {
            // a last group that isn't full stops at the sequence's end: what it lacks reads as 0
            int32 bits = MIN((int32)range.bits, MAX(end - posn, 0));
            if (first + i < count)
                pBits[first + i] = (uint8)AstcBits(pBlock, posn, bits);
            else
                bits = 0;
            posn += bits;
            if (groupSize > 1)
            {
                const int32 shared = range.trits ? tritBits[i] : quintBits[i];
                const int32 have = MIN(shared, MAX(end - posn, 0));
                packed |= AstcBits(pBlock, posn, have) << packedBits;
                packedBits += shared;
                posn += have;
            }
        }
        uint8 digits[5] = {0, 0, 0, 0, 0};
        if (range.trits)
            AstcDecodeTrits(packed, digits);
        else if (range.quints)
            AstcDecodeQuints(packed, digits);
        for (int32 i = 0; i < groupSize && first + i < count; i++)
            pDigits[first + i] = digits[i];
    }
}

// `bits` bits repeated to fill `width`
uint32 AstcReplicate(uint32 value, int32 bits, int32 width)
{
    uint32 result = 0;
    for (int32 shift = width - bits; shift > -bits; shift -= bits)
        result |= shift >= 0 ? value << shift : value >> -shift;
    return result;
}

// An endpoint value to 0-255. The format's own arithmetic (its specification's tables of B and C)
uint8 AstcColourValue(uint32 value, uint32 digit, const AstcRange &range)
{
    if (!range.trits && !range.quints)
        return (uint8)AstcReplicate(value, range.bits, 8);

    static const uint8 tritC[7] = {0, 204, 93, 44, 22, 11, 5};
    static const uint8 quintC[6] = {0, 113, 54, 26, 13, 6};
    const uint32 a = value & 1 ? 0x1ff : 0;
    const uint32 x = value >> 1;  // the bits above the lowest
    uint32 b = 0;
    if (range.trits)
    {
        switch (range.bits)
        {
        case 2: b = x << 8 | x << 4 | x << 2 | x << 1; break;
        case 3: b = x << 7 | x << 2 | x; break;
        case 4: b = x << 6 | x; break;
        case 5: b = x << 5 | x >> 2; break;
        case 6: b = x << 4 | x >> 4; break;
        }
    }
    else
    {
        switch (range.bits)
        {
        case 2: b = x << 8 | x << 3 | x << 2; break;
        case 3: b = x << 7 | x << 1 | x >> 1; break;
        case 4: b = x << 6 | x >> 1; break;
        case 5: b = x << 5 | x >> 3; break;
        }
    }
    const uint32 t = (digit * (range.trits ? tritC[range.bits] : quintC[range.bits]) + b) ^ a;
    return (uint8)((a & 0x80) | t >> 2);
}

// A weight to 0-64
uint8 AstcWeightValue(uint32 value, uint32 digit, const AstcRange &range)
{
    uint32 t;
    if (!range.trits && !range.quints)
        t = AstcReplicate(value, range.bits, 6);
    else if (range.bits == 0)
    {
        static const uint8 trits[3] = {0, 32, 63};
        static const uint8 quints[5] = {0, 16, 32, 47, 63};
        t = range.trits ? trits[digit] : quints[digit];
    }
    else
    {
        static const uint8 tritC[4] = {0, 50, 23, 11};
        static const uint8 quintC[3] = {0, 28, 13};
        const uint32 a = value & 1 ? 0x7f : 0;
        const uint32 x = value >> 1;
        uint32 b = 0;
        if (range.trits && range.bits == 2)
            b = x << 6 | x << 2 | x;
        else if (range.trits && range.bits == 3)
            b = x << 5 | x;
        else if (range.quints && range.bits == 2)
            b = x << 6 | x << 1;
        t = (digit * (range.trits ? tritC[range.bits] : quintC[range.bits]) + b) ^ a;
        t = (a & 0x20) | t >> 2;
    }
    return (uint8)(t > 32 ? t + 1 : t);
}

// Which of a block's partitions a texel is in: the format's own hash of the partition index
int32 AstcPartition(int32 index, int32 x, int32 y, int32 numPartitions, bool bSmallBlock)
{
    if (bSmallBlock)
    {
        x <<= 1;
        y <<= 1;
    }
    const uint32 seed = index + (numPartitions - 1) * 1024;
    uint32 hash = seed;
    hash ^= hash >> 15;
    hash -= hash << 17;
    hash += hash << 7;
    hash += hash << 4;
    hash ^= hash >> 5;
    hash += hash << 16;
    hash ^= hash >> 7;
    hash ^= hash >> 3;
    hash ^= hash << 6;
    hash ^= hash >> 17;

    int32 shift1, shift2;
    if (seed & 1)
    {
        shift1 = seed & 2 ? 4 : 5;
        shift2 = numPartitions == 3 ? 6 : 5;
    }
    else
    {
        shift1 = numPartitions == 3 ? 6 : 5;
        shift2 = seed & 2 ? 4 : 5;
    }
    uint32 factors[8];
    for (int32 i = 0; i < 8; i++)
    {
        const uint32 nibble = hash >> (i * 4) & 0xf;
        factors[i] = nibble * nibble >> (i & 1 ? shift2 : shift1);
    }
    const int32 a = (factors[0] * x + factors[1] * y + (hash >> 14)) & 0x3f;
    const int32 b = (factors[2] * x + factors[3] * y + (hash >> 10)) & 0x3f;
    const int32 c = numPartitions > 2 ? (factors[4] * x + factors[5] * y + (hash >> 6)) & 0x3f : 0;
    const int32 d = numPartitions > 3 ? (factors[6] * x + factors[7] * y + (hash >> 2)) & 0x3f : 0;
    if (a >= b && a >= c && a >= d)
        return 0;
    if (b >= c && b >= d)
        return 1;
    return c >= d ? 2 : 3;
}

int32 AstcClamp(int32 value)
{
    return value < 0 ? 0 : value > 255 ? 255 : value;
}

void AstcSetColour(uint8 *pColour, int32 r, int32 g, int32 b, int32 a, bool bBlueContract)
{
    pColour[0] = (uint8)AstcClamp(bBlueContract ? (r + b) >> 1 : r);
    pColour[1] = (uint8)AstcClamp(bBlueContract ? (g + b) >> 1 : g);
    pColour[2] = (uint8)AstcClamp(b);
    pColour[3] = (uint8)AstcClamp(a);
}

// a base and an offset packed in a pair of values: the base takes the offset's top bit, the offset is signed
void AstcBaseAndOffset(int32 &base, int32 &offset)
{
    base = base >> 1 | (offset & 0x80);
    offset = offset >> 1 & 0x3f;
    if (offset & 0x20)
        offset -= 0x40;
}

// A partition's two endpoint colours, from its values and colour mode. False for the HDR modes
bool AstcEndpoints(int32 mode, const uint8 *pValues, uint8 *pLow, uint8 *pHigh)
{
    int32 v[8];
    for (int32 i = 0; i < 8; i++)
        v[i] = i < ((mode >> 2) + 1) * 2 ? pValues[i] : 0;

    switch (mode)
    {
    case 0:  // luminance
        AstcSetColour(pLow, v[0], v[0], v[0], 255, false);
        AstcSetColour(pHigh, v[1], v[1], v[1], 255, false);
        return true;
    case 1:  // luminance and an offset
    {
        const int32 low = v[0] >> 2 | (v[1] & 0xc0);
        const int32 high = low + (v[1] & 0x3f);
        AstcSetColour(pLow, low, low, low, 255, false);
        AstcSetColour(pHigh, high, high, high, 255, false);
        return true;
    }
    case 4:  // luminance and alpha
        AstcSetColour(pLow, v[0], v[0], v[0], v[2], false);
        AstcSetColour(pHigh, v[1], v[1], v[1], v[3], false);
        return true;
    case 5:  // the same with offsets
        AstcBaseAndOffset(v[0], v[1]);
        AstcBaseAndOffset(v[2], v[3]);
        AstcSetColour(pLow, v[0], v[0], v[0], v[2], false);
        AstcSetColour(pHigh, v[0] + v[1], v[0] + v[1], v[0] + v[1], v[2] + v[3], false);
        return true;
    case 6:  // a colour and a scale
    case 10:  // and two alphas
        AstcSetColour(pLow, v[0] * v[3] >> 8, v[1] * v[3] >> 8, v[2] * v[3] >> 8, mode == 10 ? v[4] : 255, false);
        AstcSetColour(pHigh, v[0], v[1], v[2], mode == 10 ? v[5] : 255, false);
        return true;
    case 8:  // two colours
    case 12:  // with alpha
    {
        const int32 alpha0 = mode == 12 ? v[6] : 255, alpha1 = mode == 12 ? v[7] : 255;
        if (v[1] + v[3] + v[5] >= v[0] + v[2] + v[4])
        {
            AstcSetColour(pLow, v[0], v[2], v[4], alpha0, false);
            AstcSetColour(pHigh, v[1], v[3], v[5], alpha1, false);
        }
        else
        {
            AstcSetColour(pLow, v[1], v[3], v[5], alpha1, true);
            AstcSetColour(pHigh, v[0], v[2], v[4], alpha0, true);
        }
        return true;
    }
    case 9:  // a colour and offsets
    case 13:  // with alpha
    {
        AstcBaseAndOffset(v[0], v[1]);
        AstcBaseAndOffset(v[2], v[3]);
        AstcBaseAndOffset(v[4], v[5]);
        int32 alpha0 = 255, alpha1 = 255;
        if (mode == 13)
        {
            AstcBaseAndOffset(v[6], v[7]);
            alpha0 = v[6];
            alpha1 = v[6] + v[7];
        }
        const bool bSwap = v[1] + v[3] + v[5] < 0;
        AstcSetColour(bSwap ? pHigh : pLow, v[0], v[2], v[4], alpha0, bSwap);
        AstcSetColour(bSwap ? pLow : pHigh, v[0] + v[1], v[2] + v[3], v[4] + v[5], alpha1, bSwap);
        return true;
    }
    default:
        return false;
    }
}

// A block's texels, 8-bit RGBA, row after row of blockWidth. False for a block that isn't valid (or is HDR)
bool AstcDecodeBlock(const uint8 *pBlock, int32 blockWidth, int32 blockHeight, uint8 *pTexels)
{
    const int32 numTexels = blockWidth * blockHeight;
    const uint32 mode = AstcBits(pBlock, 0, 11);

    if ((mode & 0x1ff) == 0x1fc)  // one colour, 16 bits a channel
    {
        if (mode & 0x200)
            return false;
        for (int32 i = 0; i < numTexels; i++)
            for (int32 c = 0; c < 4; c++)
                pTexels[i * 4 + c] = pBlock[9 + c * 2];
        return true;
    }

    // the weight grid's size and range
    int32 gridWidth, gridHeight, range;
    bool bDualPlane = (mode >> 10 & 1) != 0;
    bool bHighPrecision = (mode >> 9 & 1) != 0;
    const int32 a = mode >> 5 & 3, b = mode >> 7 & 3;
    if (mode & 3)
    {
        range = (mode >> 4 & 1) | (mode & 3) << 1;
        switch (mode >> 2 & 3)
        {
        case 0: gridWidth = b + 4; gridHeight = a + 2; break;
        case 1: gridWidth = b + 8; gridHeight = a + 2; break;
        case 2: gridWidth = a + 2; gridHeight = b + 8; break;
        default:
            gridWidth = b & 2 ? (b & 1) + 2 : a + 2;
            gridHeight = b & 2 ? a + 2 : (b & 1) + 6;
            break;
        }
    }
    else
    {
        if ((mode >> 2 & 3) == 0)
            return false;
        range = (mode >> 4 & 1) | (mode >> 2 & 3) << 1;
        switch (b)
        {
        case 0: gridWidth = 12; gridHeight = a + 2; break;
        case 1: gridWidth = a + 2; gridHeight = 12; break;
        case 2:
            gridWidth = a + 6;
            gridHeight = (mode >> 9 & 3) + 6;
            bDualPlane = bHighPrecision = false;
            break;
        default:
            if (a > 1)
                return false;
            gridWidth = a ? 10 : 6;
            gridHeight = a ? 6 : 10;
            break;
        }
    }
    if (range < 2 || gridWidth > blockWidth || gridHeight > blockHeight)
        return false;

    const AstcRange &weightRange = AstcWeightRanges[range - 2 + (bHighPrecision ? 6 : 0)];
    const int32 numPlanes = bDualPlane ? 2 : 1;
    const int32 numWeights = gridWidth * gridHeight * numPlanes;
    const int32 weightBits = AstcSequenceBits(weightRange, numWeights);
    const int32 numPartitions = (int32)AstcBits(pBlock, 11, 2) + 1;
    if (numWeights > ASTC_MAX_WEIGHTS || weightBits < 24 || weightBits > 96 || (bDualPlane && numPartitions == 4))
        return false;

    // each partition's colour mode, and where the colours are: from colourPosn up to the bits below the weights, which
    // are read from the block's end
    int32 modes[4];
    int32 colourPosn = 17, colourEnd = 128 - weightBits, partitionIndex = 0;
    if (numPartitions == 1)
        modes[0] = AstcBits(pBlock, 13, 4);
    else
    {
        partitionIndex = AstcBits(pBlock, 13, 10);
        colourPosn = 29;
        uint32 packed = AstcBits(pBlock, 23, 6);
        if ((packed & 3) == 0)
        {
            for (int32 i = 0; i < numPartitions; i++)
                modes[i] = packed >> 2;
        }
        else
        {
            const int32 extraBits = 3 * numPartitions - 4;
            colourEnd -= extraBits;
            packed |= AstcBits(pBlock, colourEnd, extraBits) << 6;
            const uint32 baseClass = (packed & 3) - 1;
            for (int32 i = 0; i < numPartitions; i++)
                modes[i] = (baseClass + (packed >> (2 + i) & 1)) << 2 | (packed >> (2 + numPartitions + i * 2) & 3);
        }
    }
    int32 secondPlaneChannel = -1;
    if (bDualPlane)
    {
        colourEnd -= 2;
        secondPlaneChannel = AstcBits(pBlock, colourEnd, 2);
    }

    int32 numValues = 0;
    for (int32 i = 0; i < numPartitions; i++)
        numValues += ((modes[i] >> 2) + 1) * 2;
    if (numValues > ASTC_MAX_COLOUR_VALUES)
        return false;
    int32 colourRange = 0;
    while (colourRange < 17 && AstcSequenceBits(AstcColourRanges[colourRange], numValues) > colourEnd - colourPosn)
        colourRange++;
    if (colourRange == 17)
        return false;

    uint8 bits[ASTC_MAX_WEIGHTS], digits[ASTC_MAX_WEIGHTS];
    uint8 values[ASTC_MAX_COLOUR_VALUES];
    AstcReadSequence(pBlock, colourPosn, AstcColourRanges[colourRange], numValues, bits, digits);
    for (int32 i = 0; i < numValues; i++)
        values[i] = AstcColourValue(bits[i], digits[i], AstcColourRanges[colourRange]);

    uint8 low[4][4], high[4][4];
    const uint8 *pValues = values;
    for (int32 i = 0; i < numPartitions; i++)
    {
        if (!AstcEndpoints(modes[i], pValues, low[i], high[i]))
            return false;
        pValues += ((modes[i] >> 2) + 1) * 2;
    }

    // the weights, from the block with its bits in the other order
    uint8 reversed[16];
    for (int32 i = 0; i < 16; i++)
    {
        uint32 byte = pBlock[15 - i];
        byte = (byte & 0x0f) << 4 | (byte & 0xf0) >> 4;
        byte = (byte & 0x33) << 2 | (byte & 0xcc) >> 2;
        reversed[i] = (uint8)((byte & 0x55) << 1 | (byte & 0xaa) >> 1);
    }
    AstcReadSequence(reversed, 0, weightRange, numWeights, bits, digits);
    // one more row and column of zeros: the texels at the grid's edges read them with a factor of 0
    uint8 weights[2][(12 + 1) * (12 + 1)];
    memset(weights, 0, sizeof(weights));
    for (int32 i = 0; i < numWeights; i++)
    {
        const int32 cell = i / numPlanes;
        weights[i % numPlanes][cell / gridWidth * (gridWidth + 1) + cell % gridWidth] =
            AstcWeightValue(bits[i], digits[i], weightRange);
    }

    const int32 stepX = (1024 + blockWidth / 2) / (blockWidth - 1);
    const int32 stepY = (1024 + blockHeight / 2) / (blockHeight - 1);
    for (int32 y = 0; y < blockHeight; y++)
    {
        const int32 gridY = (stepY * y * (gridHeight - 1) + 32) >> 6;
        const int32 fracY = gridY & 0xf;
        for (int32 x = 0; x < blockWidth; x++)
        {
            const int32 gridX = (stepX * x * (gridWidth - 1) + 32) >> 6;
            const int32 fracX = gridX & 0xf;
            const int32 w11 = (fracX * fracY + 8) >> 4;
            const int32 w10 = fracY - w11, w01 = fracX - w11, w00 = 16 - fracX - fracY + w11;
            const int32 cell = (gridY >> 4) * (gridWidth + 1) + (gridX >> 4);
            int32 weight[2] = {0, 0};
            for (int32 plane = 0; plane < numPlanes; plane++)
            {
                const uint8 *p = &weights[plane][cell];
                weight[plane] = (p[0] * w00 + p[1] * w01 + p[gridWidth + 1] * w10 + p[gridWidth + 2] * w11 + 8) >> 4;
            }
            const int32 partition =
                numPartitions == 1 ? 0 : AstcPartition(partitionIndex, x, y, numPartitions, numTexels < 31);
            for (int32 c = 0; c < 4; c++)
            {
                const int32 w = weight[c == secondPlaneChannel];
                *pTexels++ = (uint8)((low[partition][c] * 257 * (64 - w) + high[partition][c] * 257 * w + 32) >> 14);
            }
        }
    }
    return true;
}

uint32 BtxGet32(const uint8 *p)
{
    return p[0] | p[1] << 8 | p[2] << 16 | (uint32)p[3] << 24;
}

// The compressed schemes beside ASTC that a BTX file's glInternalFormat can name
enum KtxCompressed
{
    KTXC_NONE,
    KTXC_BC1,
    KTXC_BC2,
    KTXC_BC3,
    KTXC_ETC1,
    KTXC_ETC2,
    KTXC_ETC2A1,
    KTXC_ETC2A8,
    KTXC_ETC2A8P,  // ETC2A8 with a punchthrough colour block
    KTXC_PVRTC2,
    KTXC_PVRTC4
};

uint32 BcExpand5(uint32 v)
{
    return (v << 3) | (v >> 2);
}

void BcColour(uint32 c, uint8 *pColour)
{
    const uint32 r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
    pColour[0] = (uint8)BcExpand5(r);
    pColour[1] = (uint8)((g << 2) | (g >> 4));
    pColour[2] = (uint8)BcExpand5(b);
}

// one BC1/BC2/BC3 block to 16 RGBA texels, row by row
void BcDecodeBlock(const uint8 *pBlock, uint32 compressed, uint8 *pTexels)
{
    const uint8 *pColour = compressed == KTXC_BC1 ? pBlock : pBlock + 8;
    const uint32 c0 = pColour[0] | (uint32)pColour[1] << 8;
    const uint32 c1 = pColour[2] | (uint32)pColour[3] << 8;
    uint8 rgb[2][3], mixed[2][3];
    BcColour(c0, rgb[0]);
    BcColour(c1, rgb[1]);
    // BC3's colour half always mixes in thirds; only BC1 can leave the fourth colour transparent
    const bool bHole = compressed == KTXC_BC1 && c0 <= c1;
    for (uint32 i = 0; i < 3; i++)
    {
        if (bHole)
            mixed[0][i] = (uint8)((rgb[0][i] + rgb[1][i]) / 2);
        else
        {
            mixed[0][i] = (uint8)((2 * rgb[0][i] + rgb[1][i]) / 3);
            mixed[1][i] = (uint8)((rgb[0][i] + 2 * rgb[1][i]) / 3);
        }
    }
    uint32 alphaTable[8] = {};
    uint64 alphaBits = 0;
    if (compressed == KTXC_BC3)
    {
        const uint32 a0 = pBlock[0], a1 = pBlock[1];
        alphaTable[0] = a0;
        alphaTable[1] = a1;
        if (a0 > a1)
        {
            for (uint32 i = 1; i <= 6; i++)
                alphaTable[i + 1] = ((7 - i) * a0 + i * a1) / 7;
        }
        else
        {
            for (uint32 i = 1; i <= 4; i++)
                alphaTable[i + 1] = ((5 - i) * a0 + i * a1) / 5;
            alphaTable[6] = 0;
            alphaTable[7] = 255;
        }
        alphaBits = (uint64)BtxGet32(pBlock + 2) | (uint64)(pBlock[6] | (uint32)pBlock[7] << 8) << 32;
    }
    const uint32 bits = BtxGet32(pColour + 4);
    for (uint32 i = 0; i < 16; i++)
    {
        const uint32 index = (bits >> (2 * i)) & 3;
        uint8 *pTexel = pTexels + i * 4;
        if (index == 0)
            memcpy(pTexel, rgb[0], 3);
        else if (index == 1)
            memcpy(pTexel, rgb[1], 3);
        else if (index == 2)
            memcpy(pTexel, mixed[0], 3);
        else if (bHole)
            memset(pTexel, 0, 3);
        else
            memcpy(pTexel, mixed[1], 3);
        if (compressed == KTXC_BC1)
            pTexel[3] = bHole && index == 3 ? 0 : 255;
        else if (compressed == KTXC_BC2)
            pTexel[3] = (uint8)(((pBlock[i / 2] >> (4 * (i % 2))) & 15) * 17);
        else
            pTexel[3] = (uint8)alphaTable[(alphaBits >> (3 * i)) & 7];
    }
}

const int32 EtcModifierTable[8][2] = {{2, 8}, {5, 17}, {9, 29}, {13, 42}, {18, 60}, {24, 80}, {33, 106}, {47, 183}};
// the steps T and H modes move a paint colour by, from their distance field
const int32 EtcDistanceTable[8] = {3, 6, 11, 16, 23, 32, 41, 64};
// EAC alpha modifiers, each table's eight, by the texel's 3-bit alpha index
const int32 EtcAlphaTable[16][8] = {
    {-3, -6, -9, -15, 2, 5, 8, 14}, {-3, -7, -10, -13, 2, 6, 9, 12}, {-2, -5, -8, -13, 1, 4, 7, 12},
    {-2, -4, -6, -13, 1, 3, 5, 12}, {-3, -6, -8, -12, 2, 5, 7, 11},  {-3, -7, -9, -11, 2, 6, 8, 10},
    {-4, -7, -8, -11, 3, 6, 7, 10}, {-3, -5, -8, -11, 2, 4, 7, 10},  {-2, -6, -8, -10, 1, 5, 7, 9},
    {-2, -5, -8, -10, 1, 4, 7, 9},  {-2, -4, -8, -10, 1, 3, 7, 9},   {-2, -5, -7, -10, 1, 4, 6, 9},
    {-3, -4, -7, -10, 2, 3, 6, 9},  {-1, -2, -3, -10, 0, 1, 2, 9},   {-4, -6, -8, -9, 3, 5, 7, 8},
    {-3, -5, -7, -9, 2, 4, 6, 8}};

int32 EtcClamp(int32 v)
{
    return v < 0 ? 0 : v > 255 ? 255 : v;
}

// the texel a block's i-th index bits (from the top of each 16-bit plane) belongs to: column by column
inline uint32 EtcTexelIndex(uint32 i)
{
    return (i & 3) * 4 + (i >> 2);
}

inline uint32 EtcExpand4(uint32 v)
{
    return (v << 4) | v;
}

inline int32 EtcSigned3(uint32 v)
{
    return (int32)(v ^ 4) - 4;
}

// one ETC colour block's pieces the texel helpers below read: its two 3-bit codes, its flip bit, and the punchthrough
// flag (that form has no individual mode: its bit 33 is an opaque flag instead)
struct EtcColourBlock
{
    const uint8 *data;
    uint32 code[2];
    uint32 flip;
    bool bPunchThrough;
};

// which of the block's two subblocks a texel is in: by the flip bit, the column or the row of the texel
inline uint32 EtcSubblock(const EtcColourBlock &block, uint32 i)
{
    return block.flip ? (i >> 1) & 1 : i >> 3;
}

// the modifier a texel takes: the table's small or large step, signed by its index's top bit (punchthrough's
// transparent texels, index 2: top bit set, low clear, get no small step)
int32 EtcTexelModifier(const EtcColourBlock &block, uint32 i, uint32 msbBit, uint32 lsbBit)
{
    uint32 step = EtcModifierTable[block.code[EtcSubblock(block, i)]][lsbBit];
    if (block.bPunchThrough && !(block.data[3] >> 1 & 1) && !lsbBit)
        step = 0;
    return msbBit ? -(int32)step : (int32)step;
}

// the i-th index bits' texel from one of the colour modes: its subblock's base colour moved by the modifier, and its
// alpha (the ETC2A8 block's alpha block fills those in afterwards)
void EtcPutModified(const EtcColourBlock &block, const uint8 colour[2][3], uint32 i, uint32 msbBit, uint32 lsbBit,
                    uint8 alpha, uint8 *pTexels)
{
    uint8 *pTexel = pTexels + EtcTexelIndex(i) * 4;
    const int32 mod = EtcTexelModifier(block, i, msbBit, lsbBit);
    for (uint32 c = 0; c < 3; c++)
        pTexel[c] = (uint8)EtcClamp((int32)colour[EtcSubblock(block, i)][c] + mod);
    pTexel[3] = alpha;
}

// one ETC1/ETC2 colour block (8 bytes) to 16 RGBA texels. The punchthrough form (KTXC_ETC2A1) has no individual
// mode: its bit 33 is an opaque flag instead of the diff bit, and with it clear the texels of index 2 (before the
// modifier) are transparent and take no small modifier
void EtcDecodeBlock(const uint8 *data, uint32 compressed, uint8 *pTexels)
{
    const bool bPunchThrough = compressed == KTXC_ETC2A1;
    const bool bEtc1 = compressed == KTXC_ETC1;
    const uint32 code[2] = {(uint32)(data[3] >> 5), (uint32)(data[3] >> 2 & 7)};
    const uint32 flip = data[3] & 1;
    uint32 msbBits = data[4] << 8 | data[5];
    uint32 lsbBits = data[6] << 8 | data[7];
    uint8 colour[2][3] = {{0, 0, 0}, {0, 0, 0}};
    // this block, as the two helpers above read it
    EtcColourBlock block;
    block.data = data;
    block.code[0] = code[0];
    block.code[1] = code[1];
    block.flip = flip;
    block.bPunchThrough = bPunchThrough;
    if (!bPunchThrough && !(data[3] & 2))
    {
        // individual mode: two 4-bit colours
        for (uint32 c = 0; c < 3; c++)
        {
            colour[0][c] = (uint8)EtcExpand4(data[c] >> 4);
            colour[1][c] = (uint8)EtcExpand4(data[c] & 15);
        }
        for (uint32 i = 0; i < 16; i++, msbBits >>= 1, lsbBits >>= 1)
            EtcPutModified(block, colour, i, msbBits & 1, lsbBits & 1, 255, pTexels);
        return;
    }
    // the differential family's reading of the base colours and their 3-bit steps
    const int32 base[3] = {data[0] >> 3, data[1] >> 3, data[2] >> 3};
    const int32 step[3] = {EtcSigned3(data[0] & 7), EtcSigned3(data[1] & 7), EtcSigned3(data[2] & 7)};
    const bool overflow[3] = {base[0] + step[0] < 0 || base[0] + step[0] > 31, base[1] + step[1] < 0 ||
                                                                         base[1] + step[1] > 31,
                              base[2] + step[2] < 0 || base[2] + step[2] > 31};
    if (!bEtc1 && overflow[0])
    {
        // T mode: two colours, the second also stepped both ways by the distance
        uint8 c1[3], c2[3];
        c1[0] = (uint8)((data[0] << 3 & 0xc0) | (data[0] << 4 & 0x30) | (data[0] >> 1 & 0xc) | (data[0] & 3));
        c1[1] = (uint8)EtcExpand4(data[1] >> 4);
        c1[2] = (uint8)EtcExpand4(data[1] & 15);
        c2[0] = (uint8)EtcExpand4(data[2] >> 4);
        c2[1] = (uint8)EtcExpand4(data[2] & 15);
        c2[2] = (uint8)EtcExpand4(data[3] >> 4);
        const int32 d = EtcDistanceTable[(data[3] >> 1 & 6) | (data[3] & 1)];
        for (uint32 i = 0; i < 16; i++, msbBits >>= 1, lsbBits >>= 1)
        {
            const uint32 index = (msbBits & 1) << 1 | (lsbBits & 1);
            uint8 *pTexel = pTexels + EtcTexelIndex(i) * 4;
            const uint8 *pBase = index == 0 ? c1 : c2;
            const int32 mod = index == 1 ? d : index == 3 ? -d : 0;
            for (uint32 c = 0; c < 3; c++)
                pTexel[c] = (uint8)EtcClamp(pBase[c] + mod);
            pTexel[3] = bPunchThrough && !(data[3] >> 1 & 1) && index == 2 ? 0 : 255;
        }
        return;
    }
    if (!bEtc1 && overflow[1])
    {
        // H mode: both colours stepped both ways; the distance index rises by one when the first colour is the
        // greater of the two, compared channel by channel from red down
        uint8 c1[3], c2[3];
        c1[0] = (uint8)((data[0] << 1 & 0xf0) | (data[0] >> 3 & 0xf));
        c1[1] = (uint8)((data[0] << 5 & 0xe0) | (data[1] & 0x10));
        c1[1] |= c1[1] >> 4;
        c1[2] = (uint8)((data[1] & 8) | (data[1] << 1 & 6) | data[2] >> 7);
        c1[2] |= c1[2] << 4;
        c2[0] = (uint8)((data[2] << 1 & 0xf0) | (data[2] >> 3 & 0xf));
        c2[1] = (uint8)((data[2] << 5 & 0xe0) | (data[3] >> 3 & 0x10));
        c2[1] |= c2[1] >> 4;
        c2[2] = (uint8)((data[3] << 1 & 0xf0) | (data[3] >> 3 & 0xf));
        uint32 dIndex = (data[3] & 4) | (data[3] << 1 & 2);
        if (c1[0] > c2[0] || (c1[0] == c2[0] && (c1[1] > c2[1] || (c1[1] == c2[1] && c1[2] >= c2[2]))))
            dIndex++;
        const int32 d = EtcDistanceTable[dIndex];
        for (uint32 i = 0; i < 16; i++, msbBits >>= 1, lsbBits >>= 1)
        {
            const uint32 index = (msbBits & 1) << 1 | (lsbBits & 1);
            uint8 *pTexel = pTexels + EtcTexelIndex(i) * 4;
            const uint8 *pBase = index < 2 ? c1 : c2;
            const int32 mod = index == 0 || index == 2 ? d : -d;
            for (uint32 c = 0; c < 3; c++)
                pTexel[c] = (uint8)EtcClamp(pBase[c] + mod);
            pTexel[3] = bPunchThrough && !(data[3] >> 1 & 1) && index == 2 ? 0 : 255;
        }
        return;
    }
    if (!bEtc1 && overflow[2])
    {
        // planar mode: three corner colours the block is interpolated between, origin, right and bottom
        uint8 origin[3], right[3], bottom[3];
        origin[0] = (uint8)((data[0] << 1 & 0xfc) | (data[0] >> 5 & 3));
        origin[1] = (uint8)((data[0] << 7 & 0x80) | (data[1] & 0x7e) | (data[0] & 1));
        origin[2] = (uint8)((data[1] << 7 & 0x80) | (data[2] << 2 & 0x60) | (data[2] << 3 & 0x18) | (data[3] >> 5 & 4));
        origin[2] |= origin[2] >> 6;
        right[0] = (uint8)((data[3] << 1 & 0xf8) | (data[3] << 2 & 4) | (data[3] >> 5 & 3));
        right[1] = (uint8)((data[4] & 0xfe) | data[4] >> 7);
        right[2] = (uint8)((data[4] << 7 & 0x80) | (data[5] >> 1 & 0x7c));
        right[2] |= right[2] >> 6;
        bottom[0] = (uint8)((data[5] << 5 & 0xe0) | (data[6] >> 3 & 0x1c) | (data[5] >> 1 & 3));
        bottom[1] = (uint8)((data[6] << 3 & 0xf8) | (data[7] >> 5 & 0x6) | (data[6] >> 4 & 1));
        bottom[2] = (uint8)((data[7] << 2 & 0xfc) | (data[7] >> 4 & 3));
        for (uint32 y = 0; y < 4; y++)
            for (uint32 x = 0; x < 4; x++)
            {
                uint8 *pTexel = pTexels + (y * 4 + x) * 4;
                for (uint32 c = 0; c < 3; c++)
                    pTexel[c] = (uint8)EtcClamp(((int32)x * (right[c] - origin[c]) +
                                                 (int32)y * (bottom[c] - origin[c]) + 4 * origin[c] + 2) >>
                                                2);
                pTexel[3] = 255;
            }
        return;
    }
    // differential mode: a 5-bit base colour and the stepped one, the step wrapping round in 5 bits (ETC1's way too)
    for (uint32 c = 0; c < 3; c++)
    {
        colour[0][c] = (uint8)BcExpand5(base[c]);
        colour[1][c] = (uint8)BcExpand5((base[c] + step[c] + 32) & 31);
    }
    for (uint32 i = 0; i < 16; i++, msbBits >>= 1, lsbBits >>= 1)
    {
        const uint32 msbBit = msbBits & 1, lsbBit = lsbBits & 1;
        EtcPutModified(block, colour, i, msbBit, lsbBit,
                       bPunchThrough && !(data[3] >> 1 & 1) && msbBit && !lsbBit ? 0 : 255, pTexels);
    }
}

// the alpha block of an ETC2A8 block (its first 8 bytes), over texels whose colours are already decoded: each
// texel's 3-bit index is taken from the top of the 48-bit field at the column-by-column position from the end
void EtcDecodeAlphaBlock(const uint8 *data, uint8 *pTexels)
{
    const uint32 multiplier = data[1] >> 4;
    const int32 *table = EtcAlphaTable[data[1] & 15];
    uint64 bits = 0;
    for (uint32 i = 2; i < 8; i++)
        bits = bits << 8 | data[i];
    for (uint32 i = 0; i < 16; i++, bits >>= 3)
    {
        // the reference order runs the field from its low end: texel 15 first; texel i of the column order from the end
        uint8 *pTexel = pTexels + EtcTexelIndex(15 - i) * 4;
        pTexel[3] = (uint8)EtcClamp(data[0] + (int32)multiplier * table[bits & 7]);
    }
}

// PVRTC1, the 2 and 4 bit forms: each 8-byte block carries two endpoint colours and a modulation weight per texel;
// a texel's colour is the bilinear blend of its and its neighbours' endpoints, mixed by its weight. The block grid
// is in Morton order. This follows the algorithm of K0lb3's MIT-licensed texture2ddecoder (pvrtc.cpp).
struct PvrtcColour
{
    uint8 channel[4];
};

struct PvrtcInfo
{
    PvrtcColour colour[2];
    int8 weight[32];
    uint32 punchThrough;
};

void PvrtcTexelColours(const uint8 *data, PvrtcInfo &info)
{
    const uint32 ca = data[4] | (uint32)data[5] << 8;
    const uint32 cb = data[6] | (uint32)data[7] << 8;
    if (ca & 0x8000)
    {
        info.colour[0].channel[0] = (uint8)(ca >> 10 & 0x1f);
        info.colour[0].channel[1] = (uint8)(ca >> 5 & 0x1f);
        info.colour[0].channel[2] = (uint8)((ca & 0x1e) | (ca >> 4 & 1));
        info.colour[0].channel[3] = 0xf;
    }
    else
    {
        info.colour[0].channel[0] = (uint8)((ca >> 7 & 0x1e) | (ca >> 11 & 1));
        info.colour[0].channel[1] = (uint8)((ca >> 3 & 0x1e) | (ca >> 7 & 1));
        info.colour[0].channel[2] = (uint8)((ca << 1 & 0x1c) | (ca >> 2 & 3));
        info.colour[0].channel[3] = (uint8)(ca >> 11 & 0xe);
    }
    if (cb & 0x8000)
    {
        info.colour[1].channel[0] = (uint8)(cb >> 10 & 0x1f);
        info.colour[1].channel[1] = (uint8)(cb >> 5 & 0x1f);
        info.colour[1].channel[2] = (uint8)(cb & 0x1f);
        info.colour[1].channel[3] = 0xf;
    }
    else
    {
        info.colour[1].channel[0] = (uint8)((cb >> 7 & 0x1e) | (cb >> 11 & 1));
        info.colour[1].channel[1] = (uint8)((cb >> 3 & 0x1e) | (cb >> 7 & 1));
        info.colour[1].channel[2] = (uint8)((cb << 1 & 0x1e) | (cb >> 3 & 1));
        info.colour[1].channel[3] = (uint8)(cb >> 11 & 0xe);
    }
}

const int32 PvrtcWeightStandard[4] = {0, 3, 5, 8};
const int32 PvrtcWeightPunchThrough[4] = {0, 4, 4, 8};

void PvrtcTexelWeights4bpp(const uint8 *data, PvrtcInfo &info)
{
    info.punchThrough = 0;
    uint32 modBits = BtxGet32(data);
    if (data[4] & 1)
    {
        for (uint32 i = 0; i < 16; i++, modBits >>= 2)
        {
            info.weight[i] = (int8)PvrtcWeightPunchThrough[modBits & 3];
            if ((modBits & 3) == 2)
                info.punchThrough |= 1 << i;
        }
    }
    else
    {
        for (uint32 i = 0; i < 16; i++, modBits >>= 2)
            info.weight[i] = (int8)PvrtcWeightStandard[modBits & 3];
    }
}

void PvrtcTexelWeights2bpp(const uint8 *data, PvrtcInfo &info)
{
    info.punchThrough = 0;
    uint32 modBits = BtxGet32(data);
    if (data[4] & 1)
    {
        // the missing weights are marked to be averaged from their neighbours when the texel is drawn; the two
        // sets of texels interleave column by column, the marked ones starting each row one past the stored ones
        const int fillflag = data[0] & 1 ? (data[2] & 0x10 ? -1 : -2) : -3;
        for (int y = 0, i = 1; y < 4; ++y & 1 ? --i : ++i)
            for (int x = 0; x < 4; x++, i += 2)
                info.weight[i] = (int8)fillflag;
        for (int y = 0, i = 0; y < 4; ++y & 1 ? ++i : --i)
            for (int x = 0; x < 4; x++, i += 2, modBits >>= 2)
                info.weight[i] = (int8)PvrtcWeightStandard[modBits & 3];
        info.weight[0] = (int8)(info.weight[0] + 3) & 8;
        if (data[0] & 1)
            info.weight[20] = (int8)(info.weight[20] + 3) & 8;
    }
    else
    {
        for (uint32 i = 0; i < 32; i++, modBits >>= 1)
            info.weight[i] = (int8)(modBits & 1 ? 8 : 0);
    }
}

uint32 PvrtcMortonIndex(uint32 x, uint32 y, uint32 minDim)
{
    uint32 offset = 0, shift = 0;
    for (uint32 mask = 1; mask < minDim; mask <<= 1, shift++)
        offset |= (((y & mask) | ((x & mask) << 1))) << shift;
    offset |= ((x | y) >> shift) << (shift * 2);
    return offset;
}

void PvrtcBlend4bpp(PvrtcInfo *const info[9], uint8 *pBlock)
{
    static const int32 Interp[4][3] = {{2, 2, 0}, {1, 3, 0}, {0, 4, 0}, {0, 3, 1}};
    int32 blended[2][16][4] = {};
    for (uint32 y = 0, i = 0; y < 4; y++)
        for (uint32 x = 0; x < 4; x++, i++)
            for (uint32 end = 0; end < 2; end++)
                for (uint32 acy = 0, ac = 0; acy < 3; acy++)
                    for (uint32 acx = 0; acx < 3; acx++, ac++)
                    {
                        const int32 w = Interp[x][acx] * Interp[y][acy];
                        for (uint32 c = 0; c < 4; c++)
                            blended[end][i][c] += info[ac]->colour[end].channel[c] * w;
                    }
    for (uint32 i = 0; i < 16; i++)
        for (uint32 end = 0; end < 2; end++)
            for (uint32 c = 0; c < 3; c++)
                blended[end][i][c] = (blended[end][i][c] >> 1) + (blended[end][i][c] >> 6);
    for (uint32 i = 0; i < 16; i++)
        for (uint32 end = 0; end < 2; end++)
            blended[end][i][3] += blended[end][i][3] >> 4;
    PvrtcInfo *self = info[4];
    for (uint32 i = 0; i < 16; i++)
    {
        uint8 *pTexel = pBlock + i * 4;
        for (uint32 c = 0; c < 3; c++)
            pTexel[c] = (uint8)((blended[0][i][c] * (8 - self->weight[i]) + blended[1][i][c] * self->weight[i]) / 8);
        pTexel[3] = self->punchThrough >> i & 1
                        ? 0
                        : (uint8)((blended[0][i][3] * (8 - self->weight[i]) + blended[1][i][3] * self->weight[i]) / 8);
    }
}

void PvrtcBlend2bpp(PvrtcInfo *const info[9], uint8 *pBlock)
{
    static const int32 InterpX[8][3] = {{4, 4, 0}, {3, 5, 0}, {2, 6, 0}, {1, 7, 0},
                                       {0, 8, 0}, {0, 7, 1}, {0, 6, 2}, {0, 5, 3}};
    static const int32 InterpY[4][3] = {{2, 2, 0}, {1, 3, 0}, {0, 4, 0}, {0, 3, 1}};
    int32 blended[2][32][4] = {};
    for (uint32 y = 0, i = 0; y < 4; y++)
        for (uint32 x = 0; x < 8; x++, i++)
            for (uint32 end = 0; end < 2; end++)
                for (uint32 acy = 0, ac = 0; acy < 3; acy++)
                    for (uint32 acx = 0; acx < 3; acx++, ac++)
                    {
                        const int32 w = InterpX[x][acx] * InterpY[y][acy];
                        for (uint32 c = 0; c < 4; c++)
                            blended[end][i][c] += info[ac]->colour[end].channel[c] * w;
                    }
    for (uint32 i = 0; i < 32; i++)
        for (uint32 end = 0; end < 2; end++)
        {
            for (uint32 c = 0; c < 3; c++)
                blended[end][i][c] = (blended[end][i][c] >> 2) + (blended[end][i][c] >> 7);
            blended[end][i][3] = (blended[end][i][3] >> 1) + (blended[end][i][3] >> 5);
        }
    // where a weight is a marked one, it is the mean of the named neighbours' weights (see PvrtcTexelWeights2bpp)
    static const int32 PosYA[4][2] = {{1, 24}, {4, -8}, {4, -8}, {4, -8}};
    static const int32 PosYB[4][2] = {{4, 8}, {4, 8}, {4, 8}, {7, -24}};
    static const int32 PosXL[8][2] = {{3, 7}, {4, -1}, {4, -1}, {4, -1}, {4, -1}, {4, -1}, {4, -1}, {4, -1}};
    static const int32 PosXR[8][2] = {{4, 1}, {4, 1}, {4, 1}, {4, 1}, {4, 1}, {4, 1}, {4, 1}, {5, -7}};
    PvrtcInfo *self = info[4];
    for (uint32 y = 0, i = 0; y < 4; y++)
        for (uint32 x = 0; x < 8; x++, i++)
        {
            switch (self->weight[i])
            {
            case -1:
                self->weight[i] = (int8)((info[PosYA[y][0]]->weight[i + PosYA[y][1]] +
                                          info[PosYB[y][0]]->weight[i + PosYB[y][1]] + 1) /
                                         2);
                break;
            case -2:
                self->weight[i] = (int8)((info[PosXL[x][0]]->weight[i + PosXL[x][1]] +
                                          info[PosXR[x][0]]->weight[i + PosXR[x][1]] + 1) /
                                         2);
                break;
            case -3:
                self->weight[i] = (int8)((info[PosYA[y][0]]->weight[i + PosYA[y][1]] +
                                          info[PosYB[y][0]]->weight[i + PosYB[y][1]] +
                                          info[PosXL[x][0]]->weight[i + PosXL[x][1]] +
                                          info[PosXR[x][0]]->weight[i + PosXR[x][1]] + 2) /
                                         4);
                break;
            }
            uint8 *pTexel = pBlock + i * 4;
            const int32 weight = self->weight[i];
            for (uint32 c = 0; c < 3; c++)
                pTexel[c] = (uint8)((blended[0][i][c] * (8 - weight) + blended[1][i][c] * weight) / 8);
            pTexel[3] = self->punchThrough >> i & 1
                            ? 0
                            : (uint8)((blended[0][i][3] * (8 - weight) + blended[1][i][3] * weight) / 8);
        }
}

// a PVRTC level to 8-bit RGBA; the blocks are in Morton order, their neighbours wrapping round the edges
void PvrtcDecodeLevel(const uint8 *data, uint32 width, uint32 height, bool b2bpp, uint8 *pPixels)
{
    const uint32 blockWidth = b2bpp ? 8 : 4;
    const uint32 blocksX = MAX((width + blockWidth - 1) / blockWidth, 2u);
    const uint32 blocksY = MAX((height + 3) / 4, 2u);
    const uint32 numBlocks = blocksX * blocksY;
    const uint32 minDim = MIN(blocksX, blocksY);
    std::vector<PvrtcInfo> infos(numBlocks);
    for (uint32 i = 0; i < numBlocks; i++)
    {
        PvrtcTexelColours(data + i * 8, infos[i]);
        if (b2bpp)
            PvrtcTexelWeights2bpp(data + i * 8, infos[i]);
        else
            PvrtcTexelWeights4bpp(data + i * 8, infos[i]);
    }
    uint8 block[32 * 4];
    for (uint32 by = 0; by < blocksY; by++)
    {
        const uint32 posY[3] = {by == 0 ? blocksY - 1 : by - 1, by, by == blocksY - 1 ? 0 : by + 1};
        for (uint32 bx = 0; bx < blocksX; bx++)
        {
            const uint32 posX[3] = {bx == 0 ? blocksX - 1 : bx - 1, bx, bx == blocksX - 1 ? 0 : bx + 1};
            PvrtcInfo *localInfo[9];
            for (uint32 cy = 0, c = 0; cy < 3; cy++)
                for (uint32 cx = 0; cx < 3; cx++, c++)
                {
                    uint32 index = PvrtcMortonIndex(posX[cx], posY[cy], minDim);
                    localInfo[c] = &infos[MIN(index, numBlocks - 1)];
                }
            if (b2bpp)
                PvrtcBlend2bpp(localInfo, block);
            else
                PvrtcBlend4bpp(localInfo, block);
            for (uint32 ty = 0; ty < 4; ty++)
                for (uint32 tx = 0; tx < blockWidth; tx++)
                {
                    const uint32 px = bx * blockWidth + tx, py = by * 4 + ty;
                    if (px < width && py < height)
                        memcpy(&pPixels[(py * width + px) * 4], &block[(ty * blockWidth + tx) * 4], 4);
                }
        }
    }
}

// How a KTX file's levels are stored
struct KtxFormat
{
    int32 blockWidth, blockHeight;  // ASTC's, or 0
    uint32 compressed;              // a KTXC_* besides ASTC's, or KTXC_NONE for plain pixels
    uint32 blockBytes;              // one compressed block's bytes (PVRTC's included)
    uint32 rowPitch;                // a plain level's unpadded row stride when the file has one, else 0
    uint32 type, format;            // the plain pixels'

    uint32 LevelSize(uint32 width, uint32 height) const
    {
        if (compressed == KTXC_PVRTC2 || compressed == KTXC_PVRTC4)
        {
            const uint32 bw = compressed == KTXC_PVRTC2 ? 8 : 4;
            return MAX((width + bw - 1) / bw, 2u) * MAX((height + 3) / 4, 2u) * 8;
        }
        if (blockWidth)
            return (width + blockWidth - 1) / blockWidth * ((height + blockHeight - 1) / blockHeight) * 16;
        if (compressed)
            return (width + 3) / 4 * ((height + 3) / 4) * blockBytes;
        const uint32 pixelSize = type != KTX_UNSIGNED_BYTE ? 2 : format == KTX_RGB ? 3 : 4;
        return ((width * pixelSize + 3) & ~3u) * height;  // KTX's rows are padded to 4 bytes
    }
};

// a level to 8-bit RGBA
void KtxDecodeLevel(const KtxFormat &format, const uint8 *pData, uint32 width, uint32 height, uint8 *pPixels)
{
    if (format.compressed == KTXC_PVRTC2 || format.compressed == KTXC_PVRTC4)
    {
        PvrtcDecodeLevel(pData, width, height, format.compressed == KTXC_PVRTC2, pPixels);
        return;
    }
    if (format.compressed && !format.blockWidth)
    {
        // BC and ETC blocks are 4 x 4 texels; an ETC2A8 block is an alpha block before its colour block
        for (uint32 blockY = 0; blockY < height; blockY += 4)
            for (uint32 blockX = 0; blockX < width; blockX += 4, pData += format.blockBytes)
            {
                uint8 texels[16 * 4];
                if (format.compressed == KTXC_BC1 || format.compressed == KTXC_BC2 || format.compressed == KTXC_BC3)
                    BcDecodeBlock(pData, format.compressed, texels);
                else if (format.compressed == KTXC_ETC2A8 || format.compressed == KTXC_ETC2A8P)
                {
                    EtcDecodeBlock(pData + 8, format.compressed == KTXC_ETC2A8P ? KTXC_ETC2A1 : KTXC_ETC2, texels);
                    EtcDecodeAlphaBlock(pData, texels);
                }
                else
                    EtcDecodeBlock(pData, format.compressed, texels);
                const uint32 rows = MIN(4u, height - blockY);
                const uint32 columns = MIN(4u, width - blockX);
                for (uint32 y = 0; y < rows; y++)
                    memcpy(&pPixels[((blockY + y) * width + blockX) * 4], &texels[y * 16], columns * 4);
            }
        return;
    }
    if (format.blockWidth)
    {
        uint8 texels[ASTC_MAX_TEXELS * 4];
        for (uint32 blockY = 0; blockY < height; blockY += format.blockHeight)
            for (uint32 blockX = 0; blockX < width; blockX += format.blockWidth, pData += 16)
            {
                if (!AstcDecodeBlock(pData, format.blockWidth, format.blockHeight, texels))
                {
                    // the format's error colour, magenta
                    for (int32 i = 0; i < format.blockWidth * format.blockHeight; i++)
                    {
                        texels[i * 4 + 0] = texels[i * 4 + 2] = texels[i * 4 + 3] = 255;
                        texels[i * 4 + 1] = 0;
                    }
                }
                const uint32 rows = MIN((uint32)format.blockHeight, height - blockY);
                const uint32 columns = MIN((uint32)format.blockWidth, width - blockX);
                for (uint32 y = 0; y < rows; y++)
                    memcpy(&pPixels[((blockY + y) * width + blockX) * 4], &texels[y * format.blockWidth * 4], columns * 4);
            }
        return;
    }

    const uint32 stride = format.rowPitch ? format.rowPitch : format.LevelSize(width, height) / height;
    for (uint32 y = 0; y < height; y++, pData += stride)
    {
        for (uint32 x = 0; x < width; x++, pPixels += 4)
        {
            if (format.type == KTX_UNSIGNED_BYTE)
            {
                const uint8 *p = pData + x * (format.format == KTX_RGB ? 3 : 4);
                pPixels[0] = p[0];
                pPixels[1] = p[1];
                pPixels[2] = p[2];
                pPixels[3] = format.format == KTX_RGB ? 255 : p[3];
                continue;
            }
            const uint32 p = pData[x * 2] | pData[x * 2 + 1] << 8;
            if (format.type == KTX_UNSIGNED_SHORT_5_6_5 || format.type == KTX_UNSIGNED_SHORT_5_6_5_REV)
            {
                const bool bRev = format.type == KTX_UNSIGNED_SHORT_5_6_5_REV;
                pPixels[bRev ? 2 : 0] = (uint8)((p >> 11) * 255 / 31);
                pPixels[1] = (uint8)((p >> 5 & 0x3f) * 255 / 63);
                pPixels[bRev ? 0 : 2] = (uint8)((p & 0x1f) * 255 / 31);
                pPixels[3] = 255;
            }
            else if (format.type == KTX_UNSIGNED_SHORT_5_5_5_1)
            {
                pPixels[0] = (uint8)((p >> 11 & 0x1f) * 255 / 31);
                pPixels[1] = (uint8)((p >> 6 & 0x1f) * 255 / 31);
                pPixels[2] = (uint8)((p >> 1 & 0x1f) * 255 / 31);
                pPixels[3] = p & 1 ? 255 : 0;
            }
            else
            {
                pPixels[0] = (uint8)((p >> 12) * 17);
                pPixels[1] = (uint8)((p >> 8 & 0xf) * 17);
                pPixels[2] = (uint8)((p >> 4 & 0xf) * 17);
                pPixels[3] = (uint8)((p & 0xf) * 17);
            }
        }
    }
}

// the next mip level where the file has none: each pixel is the mean of the four it covers
void HalveLevel(const uint8 *pFrom, uint32 width, uint32 height, uint8 *pTo)
{
    const uint32 toWidth = MAX(width >> 1, 1u), toHeight = MAX(height >> 1, 1u);
    for (uint32 y = 0; y < toHeight; y++)
    {
        const uint8 *pRow0 = pFrom + MIN(y * 2, height - 1) * width * 4;
        const uint8 *pRow1 = pFrom + MIN(y * 2 + 1, height - 1) * width * 4;
        for (uint32 x = 0; x < toWidth; x++)
        {
            const uint32 x0 = MIN(x * 2, width - 1) * 4, x1 = MIN(x * 2 + 1, width - 1) * 4;
            for (uint32 c = 0; c < 4; c++)
                *pTo++ = (uint8)((pRow0[x0 + c] + pRow0[x1 + c] + pRow1[x0 + c] + pRow1[x1 + c] + 2) >> 2);
        }
    }
}

// a level's DXT blocks. One that isn't a whole number of blocks has its last pixels repeated
void CompressLevel(const uint8 *pPixels, uint32 width, uint32 height, bool bAlpha, uint8 *pOut)
{
    for (uint32 blockY = 0; blockY < height; blockY += 4)
        for (uint32 blockX = 0; blockX < width; blockX += 4)
        {
            uint8 block[16 * 4];
            for (uint32 y = 0; y < 4; y++)
                for (uint32 x = 0; x < 4; x++)
                {
                    uint8 *pTo = &block[(y * 4 + x) * 4];
                    memcpy(pTo, &pPixels[(MIN(blockY + y, height - 1) * width + MIN(blockX + x, width - 1)) * 4], 4);
                    if (!bAlpha)
                        pTo[3] = 255;
                }
            stb_compress_dxt_block(pOut, block, bAlpha, STB_DXT_NORMAL);
            pOut += bAlpha ? 16 : 8;
        }
}

void AddBytes(std::vector<uint8> &to, uint32 value, uint32 numBytes)
{
    for (uint32 i = 0; i < numBytes; i++)
        to.push_back((uint8)(value >> (i * 8)));
}

// The native texture chunk up to its levels, for RwTextureGtaStreamRead. levelsSize is theirs, each with its size word
void AddNativeHeader(std::vector<uint8> &chunk, uint32 width, uint32 height, uint32 numLevels, bool bAlpha, bool bDxt,
                     uint32 levelsSize)
{
    AddBytes(chunk, rwID_TEXTURENATIVE, 4);
    AddBytes(chunk, NATIVE_HEADER_SIZE + levelsSize + 12, 4);
    AddBytes(chunk, NATIVE_LIBRARY_ID, 4);
    AddBytes(chunk, rwID_STRUCT, 4);
    AddBytes(chunk, NATIVE_HEADER_SIZE + levelsSize, 4);
    AddBytes(chunk, NATIVE_LIBRARY_ID, 4);

    AddBytes(chunk, rwID_PCD3D9, 4);
    AddBytes(chunk, (numLevels > 1 ? rwFILTERLINEARMIPLINEAR : rwFILTERLINEAR) | rwTEXTUREADDRESSWRAP << 8 |
                        rwTEXTUREADDRESSWRAP << 12,
             4);
    chunk.resize(chunk.size() + 2 * rwTEXTUREBASENAMELENGTH);  // the name and the mask, set by CTxdStore

    // the raster formats PC's own TXDs have: 565 and 4444 for DXT1 and DXT5
    AddBytes(chunk, (bDxt ? (bAlpha ? rwRASTERFORMAT4444 : rwRASTERFORMAT565)
                          : (bAlpha ? rwRASTERFORMAT8888 : rwRASTERFORMAT888)) |
                        (numLevels > 1 ? rwRASTERFORMATMIPMAP : 0),
             4);
    AddBytes(chunk, bDxt ? (bAlpha ? NATIVE_D3DFMT_DXT5 : NATIVE_D3DFMT_DXT1)
                         : (bAlpha ? NATIVE_D3DFMT_A8R8G8B8 : NATIVE_D3DFMT_X8R8G8B8),
             4);
    AddBytes(chunk, width, 2);
    AddBytes(chunk, height, 2);
    chunk.push_back(bDxt ? 16 : 32);
    chunk.push_back((uint8)numLevels);
    chunk.push_back(rwRASTERTYPETEXTURE);
    chunk.push_back((bAlpha ? NATIVE_ALPHA : 0) | (bDxt ? NATIVE_COMPRESSED : 0));
}

// what a BTX file's header says
struct BtxHeader
{
    KtxFormat format;
    bool bAlpha;
    uint32 width, height, numLevels;
    const uint8 *pLevels;
};

bool ReadBtxHeader(const uint8 *pFile, uint32 size, BtxHeader &header, std::string &pWhy)
{
    static const uint8 ktxIdentifier[12] = {0xAB, 'K', 'T', 'X', ' ', '1', '1', 0xBB, '\r', '\n', 0x1A, '\n'};

    pWhy = "it isn't a BTX texture";
    if (size < 4 + KTX_HEADER_SIZE || memcmp(pFile + 4, ktxIdentifier, sizeof(ktxIdentifier)) ||
        BtxGet32(pFile + 4 + 12) != KTX_ENDIANNESS)
        return false;
    const uint8 *pHeader = pFile + 4;
    KtxFormat &format = header.format;
    header.bAlpha = (BtxGet32(pFile) & BTX_HAS_ALPHA) != 0;
    format.blockWidth = format.blockHeight = 0;
    format.compressed = KTXC_NONE;
    format.blockBytes = 0;
    format.rowPitch = 0;
    format.type = BtxGet32(pHeader + 16);
    format.format = BtxGet32(pHeader + 24);
    const uint32 internalFormat = BtxGet32(pHeader + 28);
    header.width = BtxGet32(pHeader + 36);
    header.height = BtxGet32(pHeader + 40);
    const uint32 numFaces = BtxGet32(pHeader + 52);
    header.numLevels = MAX(BtxGet32(pHeader + 56), 1u);
    const uint32 keysSize = BtxGet32(pHeader + 60);

    pWhy = "its size isn't one the game can use";
    if (header.width == 0 || header.height == 0 || header.width > KTX_MAX_TEXTURE_SIZE ||
        header.height > KTX_MAX_TEXTURE_SIZE || numFaces > 1 || header.numLevels > KTX_MAX_LEVELS)
        return false;
    pWhy = "its pixel format isn't one the game reads";
    // The flags word's 0x0C bits and a non-zero glType both say the picture is plain pixels; a glType of 0 with those
    // bits clear is a compressed one (MapViewerCpp's reader takes it the same way)
    const bool bPlain = (BtxGet32(pFile) & BTX_PLAIN) != 0 || format.type != 0;
    if (!bPlain)
    {
        uint32 blockSize = internalFormat - KTX_ASTC_FIRST;
        if (blockSize >= 14)
            blockSize = internalFormat - KTX_ASTC_SRGB_FIRST;
        if (blockSize < 14)
        {
            format.blockWidth = AstcBlockSizes[blockSize][0];
            format.blockHeight = AstcBlockSizes[blockSize][1];
            // BR labels its ASTC 0x93B4 (6x6) whatever the blocks are: the first level's stored size names the
            // real block size, so take the size that matches it when the label's own does not
            if (keysSize <= size - 4 - KTX_HEADER_SIZE)
            {
                const uint8 *pFirst = pHeader + KTX_HEADER_SIZE + keysSize;
                if (pFile + size - pFirst >= 4)
                {
                    const uint32 stored0 = BtxGet32(pFirst);
                    const uint32 bw = (uint32)format.blockWidth, bh = (uint32)format.blockHeight;
                    const uint32 declared = (header.width + bw - 1) / bw * ((header.height + bh - 1) / bh) * 16;
                    if (stored0 != declared)
                        for (uint32 i = 0; i < 14; i++)
                        {
                            const uint32 cbw = AstcBlockSizes[i][0], cbh = AstcBlockSizes[i][1];
                            if ((header.width + cbw - 1) / cbw * ((header.height + cbh - 1) / cbh) * 16 == stored0)
                            {
                                format.blockWidth = (int32)cbw;
                                format.blockHeight = (int32)cbh;
                                break;
                            }
                        }
                }
            }
        }
        else
        {
            // the other schemes BR packs come in, by their glInternalFormat (sRGB spellings beside the plain ones)
            switch (internalFormat)
            {
            case 0x83F0:
            case 0x83F1:
            case 0x8C4C:
                format.compressed = KTXC_BC1;
                format.blockBytes = 8;
                break;
            case 0x83F2:
            case 0x8C4D:
                format.compressed = KTXC_BC2;
                format.blockBytes = 16;
                break;
            case 0x83F3:
            case 0x8C4E:
                format.compressed = KTXC_BC3;
                format.blockBytes = 16;
                break;
            case 0x8D64:
                format.compressed = KTXC_ETC1;
                format.blockBytes = 8;
                break;
            case 0x9274:
            case 0x9275:
                format.compressed = KTXC_ETC2;
                format.blockBytes = 8;
                break;
            case 0x9276:
            case 0x9277:
                format.compressed = KTXC_ETC2A1;
                format.blockBytes = 8;
                break;
            case 0x9278:
            case 0x9279:
                format.compressed = KTXC_ETC2A8;
                format.blockBytes = 16;
                break;
            case 0x927A:
            case 0x927B:
                format.compressed = KTXC_ETC2A8P;
                format.blockBytes = 16;
                break;
            case 0x8C00:
            case 0x8C02:
            case 0x8C51:
            case 0x8C52:
                format.compressed = KTXC_PVRTC4;
                format.blockBytes = 8;
                break;
            case 0x8C01:
            case 0x8C03:
            case 0x8C4F:
            case 0x8C50:
                format.compressed = KTXC_PVRTC2;
                format.blockBytes = 8;
                break;
            default:
            {
                char buffer[128];
                snprintf(buffer, sizeof(buffer),
                         "its pixel format isn't one the game reads (glType %u, glFormat %u, glInternalFormat 0x%X)",
                         format.type, format.format, internalFormat);
                pWhy = buffer;
                return false;
            }
            }
        }
    }
    else
    {
        // a plain picture named by its internal format instead of glFormat (BR does this): RGB8 and RGBA8
        if (format.type == KTX_UNSIGNED_BYTE && format.format != KTX_RGBA && internalFormat == KTX_RGBA8)
            format.format = KTX_RGBA;
        else if (format.type == KTX_UNSIGNED_BYTE && format.format == 0 &&
                 (internalFormat == KTX_RGB8 || internalFormat == KTX_RGB))
            format.format = KTX_RGB;
        if (!(format.type == KTX_UNSIGNED_BYTE && (format.format == KTX_RGB || format.format == KTX_RGBA)) &&
            format.type != KTX_UNSIGNED_SHORT_4_4_4_4 && format.type != KTX_UNSIGNED_SHORT_5_5_5_1 &&
            format.type != KTX_UNSIGNED_SHORT_5_6_5 && format.type != KTX_UNSIGNED_SHORT_5_6_5_REV)
        {
            char buffer[128];
            snprintf(buffer, sizeof(buffer),
                     "its pixel format isn't one the game reads (glType %u, glFormat %u, glInternalFormat 0x%X)",
                     format.type, format.format, internalFormat);
            pWhy = buffer;
            return false;
        }
    }

    pWhy = "it's cut short";
    if (keysSize > size - 4 - KTX_HEADER_SIZE)
        return false;
    header.pLevels = pHeader + KTX_HEADER_SIZE + keysSize;
    return true;
}

// one edge's samples: the means of its pixels, pitch apart from *pFirst on
void SampleEdge(const uint8 *pFirst, uint32 numPixels, uint32 pitch, uint8 (*pSamples)[3])
{
    for (uint32 i = 0; i < BTX_EDGE_SAMPLES; i++)
    {
        const uint32 from = i * numPixels / BTX_EDGE_SAMPLES;
        const uint32 to = MAX((i + 1) * numPixels / BTX_EDGE_SAMPLES, from + 1);
        for (uint32 c = 0; c < 3; c++)
        {
            uint32 sum = 0;
            for (uint32 j = from; j < to; j++)
                sum += pFirst[j * pitch + c];
            pSamples[i][c] = (uint8)(sum / (to - from));
        }
    }
}

// the nearest power of two to v, at least 4 (in the log sense, as reVC's reader of the same chunks takes them)
uint32 BtxPotDim(uint32 v)
{
    if (v < 4)
        return 4;
    uint32 lo = 1;
    while (lo * 2 <= v)
        lo *= 2;
    if (lo == v)
        return v;
    const uint32 hi = lo * 2;
    return (double)v / lo < (double)hi / v ? lo : hi;
}

bool BtxIsPot(uint32 v)
{
    return v && (v & (v - 1)) == 0;
}

// one RGBA level resampled to another size, bilinear
void BtxResampleLevel(const uint8 *pPixels, uint32 width, uint32 height, uint8 *pOut, uint32 outWidth,
                      uint32 outHeight)
{
    for (uint32 y = 0; y < outHeight; y++)
    {
        float fy = (y + 0.5f) * height / outHeight - 0.5f;
        if (fy < 0)
            fy = 0;
        const uint32 y0 = (uint32)fy;
        const uint32 y1 = MIN(y0 + 1, height - 1);
        const float wy = fy - y0;
        for (uint32 x = 0; x < outWidth; x++)
        {
            float fx = (x + 0.5f) * width / outWidth - 0.5f;
            if (fx < 0)
                fx = 0;
            const uint32 x0 = (uint32)fx;
            const uint32 x1 = MIN(x0 + 1, width - 1);
            const float wx = fx - x0;
            const uint8 *p00 = pPixels + (y0 * width + x0) * 4;
            const uint8 *p01 = pPixels + (y0 * width + x1) * 4;
            const uint8 *p10 = pPixels + (y1 * width + x0) * 4;
            const uint8 *p11 = pPixels + (y1 * width + x1) * 4;
            uint8 *pTo = pOut + (y * outWidth + x) * 4;
            for (uint32 c = 0; c < 4; c++)
            {
                const float v =
                    (p00[c] * (1 - wx) + p01[c] * wx) * (1 - wy) + (p10[c] * (1 - wx) + p11[c] * wx) * wy;
                pTo[c] = (uint8)(v + 0.5f);
            }
        }
    }
}
}

bool BtxDecode(const uint8 *pFile, uint32 size, std::vector<uint8> &chunk, std::string &pWhy)
{
    chunk.clear();
    BtxHeader header;
    if (!ReadBtxHeader(pFile, size, header, pWhy))
        return false;
    const KtxFormat &format = header.format;
    const uint32 width = header.width, height = header.height, numFileLevels = header.numLevels;
    const uint8 *pLevel = header.pLevels;
    const uint8 *pFileEnd = pFile + size;
    pWhy = "it's cut short";

    // every texture gets all its levels, down to 1 x 1 (the port's reader of these chunks counts on it)
    uint32 numLevels = 1;
    while (MAX(width, height) >> numLevels)
        numLevels++;

    std::vector<uint8> pixels(width * height * 4), next;
    bool bAlpha = header.bAlpha, bDxt = false;
    uint32 levelWidth = width, levelHeight = height;
    bool bFromFile = true;
    for (uint32 level = 0; level < numLevels; level++)
    {
        uint32 fileSize = format.LevelSize(levelWidth, levelHeight);
        const uint32 storedSize = pFileEnd - pLevel >= 4 ? BtxGet32(pLevel) : 0;
        const uint32 available = pFileEnd - pLevel >= 4 ? (uint32)(pFileEnd - pLevel) - 4 : 0;
        header.format.rowPitch = 0;
        bool bLevelFromFile = level < numFileLevels && pFileEnd - pLevel >= 4;
        if (bLevelFromFile && !format.blockWidth && !format.compressed && storedSize < fileSize)
        {
            // a plain level's rows may be unpadded where KTX's alignment would pad them (BR does this too): the level
            // is then its pixels' own size, and its rows are read that close together
            const uint32 pixelSize = format.type != KTX_UNSIGNED_BYTE ? 2 : format.format == KTX_RGB ? 3 : 4;
            const uint32 unpadded = levelWidth * pixelSize * levelHeight;
            if (storedSize >= unpadded && available >= unpadded)
            {
                header.format.rowPitch = levelWidth * pixelSize;
                fileSize = unpadded;
            }
            else
                bLevelFromFile = false;
        }
        else if (bLevelFromFile && (storedSize < fileSize || available < fileSize))
            bLevelFromFile = false;
        bFromFile = bFromFile && bLevelFromFile;
        if (level == 0 && !bFromFile)
            return false;
        if (bFromFile)
        {
            pixels.resize(levelWidth * levelHeight * 4);
            KtxDecodeLevel(format, pLevel + 4, levelWidth, levelHeight, &pixels[0]);
            const uint32 step = MIN(4 + ((storedSize + 3) & ~3u), (uint32)(pFileEnd - pLevel));
            pLevel += step;
        }

        if (level == 0)
        {
            // NPOT sizes are refused by the native texture reader under the POW2 device caps in use (the reVC
            // branch hit the same wall on the same reader and resamples): bring the texture to the nearest POT
            // size and build its chain by halving from there instead of taking the file's own levels
            if (!BtxIsPot(width) || !BtxIsPot(height))
            {
                const uint32 potWidth = BtxPotDim(width), potHeight = BtxPotDim(height);
                std::vector<uint8> resampled(potWidth * potHeight * 4);
                BtxResampleLevel(&pixels[0], width, height, &resampled[0], potWidth, potHeight);
                pixels.swap(resampled);
                levelWidth = potWidth;
                levelHeight = potHeight;
                bFromFile = false;
                numLevels = 1;
                while (MAX(levelWidth, levelHeight) >> numLevels)
                    numLevels++;
            }
            // The pixels say whether there is alpha, and the BTX flag 0x02 (BTX_HAS_ALPHA) settles the one case they
            // can't: a channel that is zero all over. ASTC and DXT5 writers leave one on pictures that have no alpha
            // at all (Android's packs do it), and an alpha channel there is worse than useless - DXT5 or 8888 makes
            // the raster one the game blends, so the model is drawn away and looks missing while it loads fine. The
            // flag claims an alpha channel, so a zero one is real then (an overlay) and kept. Alpha the flag denies
            // still draws when the pixels have it: a leaf or a fence with transparent texels must stay transparent.
            // All opaque needs neither blending nor DXT5's double size, as before
            bool bOpaque = true, bZeroAlpha = true;
            for (uint32 i = 0; i < pixels.size() && (bOpaque || bZeroAlpha); i += 4)
            {
                const uint8 alpha = pixels[i + 3];
                bOpaque = bOpaque && alpha == 255;
                bZeroAlpha = bZeroAlpha && alpha == 0;
            }
            bAlpha = !bOpaque && !(bZeroAlpha && !header.bAlpha);
            bDxt = levelWidth % 4 == 0 && levelHeight % 4 == 0 && levelWidth * levelHeight > BTX_MIN_DXT_PIXELS;

            uint32 levelsSize = 0;
            for (uint32 i = 0; i < numLevels; i++)
            {
                const uint32 w = MAX(levelWidth >> i, 1u), h = MAX(levelHeight >> i, 1u);
                levelsSize += 4 + (bDxt ? (w + 3) / 4 * ((h + 3) / 4) * (bAlpha ? 16 : 8) : w * h * 4);
            }
            chunk.reserve(24 + NATIVE_HEADER_SIZE + levelsSize);
            AddNativeHeader(chunk, levelWidth, levelHeight, numLevels, bAlpha, bDxt, levelsSize);
        }

        const uint32 outSize = bDxt ? (levelWidth + 3) / 4 * ((levelHeight + 3) / 4) * (bAlpha ? 16 : 8)
                                    : levelWidth * levelHeight * 4;
        AddBytes(chunk, outSize, 4);
        const size_t outPosn = chunk.size();
        chunk.resize(outPosn + outSize);
        if (bDxt)
            CompressLevel(&pixels[0], levelWidth, levelHeight, bAlpha, &chunk[outPosn]);
        else
        {
            for (uint32 i = 0; i < outSize; i += 4)  // B, G, R, A
            {
                chunk[outPosn + i + 0] = pixels[i + 2];
                chunk[outPosn + i + 1] = pixels[i + 1];
                chunk[outPosn + i + 2] = pixels[i + 0];
                chunk[outPosn + i + 3] = bAlpha ? pixels[i + 3] : 255;
            }
        }

        if (level + 1 < numLevels)
        {
            next.resize(MAX(levelWidth >> 1, 1u) * MAX(levelHeight >> 1, 1u) * 4);
            HalveLevel(&pixels[0], levelWidth, levelHeight, &next[0]);
            pixels.swap(next);
            levelWidth = MAX(levelWidth >> 1, 1u);
            levelHeight = MAX(levelHeight >> 1, 1u);
        }
    }
    pWhy.clear();
    return true;
}

namespace
{
// How many times a layer covers the cell its material is drawn on: the mask once, its blotches being per cell, but a
// layer once too is one texel of the layer to 10-15 cm of ground (a 512 layer on a cell of tens of metres), which is the
// mush the ground was drawn with. Eight times puts a texel of the layer to a metre or two. The mask stays once: its
// patches are what the cell is, not the detail
const uint32 BTX_BLEND_LAYER_REPEAT = 8;

// The blend is made at the biggest of its layers times the repeat, at most this: the packs' ground is 512 x 512 a layer
// and 256 x 256 a mask, so 8 x 512 = 4096, capped here at half of it - each repeat of a layer keeps 2 of its texels in 4,
// and the 16 MB of levels (and the 16 MB of the picture being made) that 4096 would take are not worth the second step:
// the ground's texels come out 2 cm instead of 1. What it costs is the picture: 2048 x 2048 is 2.7 MB of DXT1 levels,
// 300 ms to make on the thread that makes them (1024 would be 80 ms, and half the detail)
const uint32 BTX_BLEND_MAX_SIZE = 2048;

// one source picture of the blend: its first level as 8-bit RGBA
struct BtxBlendSource
{
    std::vector<uint8> pixels;
    uint32 width, height;
};

// a BTX file's first level as 8-bit RGBA, the way BtxDecode takes it (an unpadded plain level accepted, a stored size
// at least the computed one)
bool BtxDecodeLevel0(const uint8 *pFile, uint32 size, BtxBlendSource &source, std::string &pWhy)
{
    BtxHeader header;
    if (!ReadBtxHeader(pFile, size, header, pWhy))
        return false;

    pWhy = "it's cut short";
    const KtxFormat &format = header.format;
    const uint32 levelSize = format.LevelSize(header.width, header.height);
    if (size - (uint32)(header.pLevels - pFile) < 4)
        return false;

    const bool bPlain = !format.blockWidth && !format.compressed;
    const uint32 pixelSize = bPlain ? (format.type != KTX_UNSIGNED_BYTE ? 2 : format.format == KTX_RGB ? 3 : 4) : 0;
    // a plain level's rows may be unpadded where KTX's alignment would pad them (BR does this too)
    const uint32 unpadded = header.width * pixelSize * header.height;

    uint32 storedSize = BtxGet32(header.pLevels);
    KtxFormat levelFormat = format;
    levelFormat.rowPitch = 0;
    if (storedSize < levelSize)
    {
        if (!bPlain || storedSize < unpadded)
            return false;
        levelFormat.rowPitch = header.width * pixelSize;
    }

    // the level's own size word isn't the picture's when the rows are unpadded
    const uint32 needed = levelFormat.rowPitch ? unpadded : levelSize;
    if (size - (uint32)(header.pLevels - pFile) - 4 < needed)
        return false;

    source.width = header.width;
    source.height = header.height;
    source.pixels.resize(source.width * source.height * 4);
    KtxDecodeLevel(levelFormat, header.pLevels + 4, source.width, source.height, &source.pixels[0]);
    pWhy.clear();
    return true;
}

// one texel of a source, bilinear and wrapped round as the shader's sampler reads it. The wrap is done by adding or
// taking away the size, not by a remainder: a blend is millions of these reads and the divisions showed
void BtxBilinear(const BtxBlendSource &source, float u, float v, uint8 *pOut)
{
    const float px = u * source.width - 0.5f, py = v * source.height - 0.5f;
    int32 x = (int32)px, y = (int32)py;
    if (px < 0)
        x--;
    if (py < 0)
        y--;
    const float wx = px - (float)x, wy = py - (float)y;
    const int32 w = (int32)source.width, h = (int32)source.height;
    x %= w;
    if (x < 0)
        x += w;
    y %= h;
    if (y < 0)
        y += h;
    const uint32 x0 = (uint32)x, y0 = (uint32)y;
    const uint32 x1 = x0 + 1 < (uint32)w ? x0 + 1 : 0, y1 = y0 + 1 < (uint32)h ? y0 + 1 : 0;
    const uint8 *p00 = &source.pixels[(y0 * source.width + x0) * 4];
    const uint8 *p01 = &source.pixels[(y0 * source.width + x1) * 4];
    const uint8 *p10 = &source.pixels[(y1 * source.width + x0) * 4];
    const uint8 *p11 = &source.pixels[(y1 * source.width + x1) * 4];
    for (uint32 c = 0; c < 4; c++)
    {
        const float top = p00[c] * (1.0f - wx) + p01[c] * wx;
        const float bottom = p10[c] * (1.0f - wx) + p11[c] * wx;
        pOut[c] = (uint8)(top * (1.0f - wy) + bottom * wy + 0.5f);
    }
}

// one texel of a source with the footprint an output texel covers of it (in its own texels, both axes): one texel or less
// is the bilinear read above, more is the mean of what the footprint covers - a layer repeats across the picture, so the
// 512 layer's texels are 2 of a 2048 picture's, and reading the one under the centre would make the ground shimmer as it
// moved. The taps are laid out evenly in the footprint, a bilinear read each
void BtxSampleSource(const BtxBlendSource &source, float u, float v, float footU, float footV, uint8 *pOut)
{
    const float foot = MAX(footU, footV);
    if (foot <= 1.0f)
    {
        BtxBilinear(source, u, v, pOut);
        return;
    }

    const uint32 taps = (uint32)(foot + 0.999f);
    const uint32 numTaps = taps * taps;
    const float stepU = footU / (float)source.width / (float)taps;  // a tap's own step, in u and v
    const float stepV = footV / (float)source.height / (float)taps;
    uint32 sum[4] = {0, 0, 0, 0};
    for (uint32 j = 0; j < taps; j++)
    {
        const float dv = ((float)j - ((float)taps - 1.0f) * 0.5f) * stepV;
        for (uint32 i = 0; i < taps; i++)
        {
            const float du = ((float)i - ((float)taps - 1.0f) * 0.5f) * stepU;
            uint8 texel[4];
            BtxBilinear(source, u + du, v + dv, texel);
            for (uint32 c = 0; c < 4; c++)
                sum[c] += texel[c];
        }
    }
    for (uint32 c = 0; c < 4; c++)
        pOut[c] = (uint8)((sum[c] + numTaps / 2) / numTaps);
}

// one RGBA level into the chunk in the reader's order: B, G, R, A (opaque here), or DXT1's blocks
void BtxAddLevel(std::vector<uint8> &chunk, const std::vector<uint8> &pixels, uint32 width, uint32 height, bool bDxt)
{
    const uint32 outSize = bDxt ? (width + 3) / 4 * ((height + 3) / 4) * 8 : width * height * 4;
    AddBytes(chunk, outSize, 4);
    const size_t outPosn = chunk.size();
    chunk.resize(outPosn + outSize);
    if (bDxt)
        CompressLevel(&pixels[0], width, height, false, &chunk[outPosn]);
    else
        for (uint32 i = 0; i < outSize; i += 4)  // B, G, R, A
        {
            chunk[outPosn + i + 0] = pixels[i + 2];
            chunk[outPosn + i + 1] = pixels[i + 1];
            chunk[outPosn + i + 2] = pixels[i + 0];
            chunk[outPosn + i + 3] = 255;
        }
}
}

bool BtxBlend(const BtxLayer layers[4], const BtxLayer &mask, std::vector<uint8> &chunk, std::string &pWhy)
{
    chunk.clear();
    pWhy = "the terrain's layers can't be read";

    BtxBlendSource sources[4];
    bool bPresent[4];
    for (uint32 i = 0; i < 4; i++)
    {
        bPresent[i] = layers[i].pFile != NULL && layers[i].size != 0;
        if (bPresent[i] && !BtxDecodeLevel0(layers[i].pFile, layers[i].size, sources[i], pWhy))
        {
            if (i == 0)
                return false;  // no picture at all: the material keeps the first layer it found, as before
            bPresent[i] = false;  // its weight goes to the first layer below
        }
    }
    if (!bPresent[0])
        return false;

    BtxBlendSource maskSource;
    if (!BtxDecodeLevel0(mask.pFile, mask.size, maskSource, pWhy))
        return false;

    // A layer covers the cell BTX_BLEND_LAYER_REPEAT times and the mask once, so the picture is a repeat of the biggest
    // layer (the layer's own size, halved until the picture fits the cap) times the repeat: the halving only scales the
    // sampling below, and the repeats are what keeps the layer's texels apart on the ground
    uint32 repeatWidth = 0, repeatHeight = 0;
    for (uint32 i = 0; i < 4; i++)
        if (bPresent[i])
        {
            repeatWidth = MAX(repeatWidth, sources[i].width);
            repeatHeight = MAX(repeatHeight, sources[i].height);
        }
    while (MAX(repeatWidth, repeatHeight) * BTX_BLEND_LAYER_REPEAT > BTX_BLEND_MAX_SIZE)
    {
        repeatWidth = MAX(repeatWidth / 2, 1u);
        repeatHeight = MAX(repeatHeight / 2, 1u);
    }
    const uint32 width = repeatWidth * BTX_BLEND_LAYER_REPEAT;
    const uint32 height = repeatHeight * BTX_BLEND_LAYER_REPEAT;

    // how much of a source an output texel covers: the mask's once, a layer's with its repeats (a layer the material
    // doesn't have is drawn as the first, so it's the first one's footprints it's read with)
    const float maskFootU = (float)maskSource.width / (float)width;
    const float maskFootV = (float)maskSource.height / (float)height;

    // Every repeat of a layer is the same picture, so a layer is sampled once into one repeat's tile and read straight
    // out of it below: the blend costs a texel of the mask and four lookups an output texel, not a filtered read of four
    // layers (which at 2048 x 2048 was a second a picture, on the thread that makes them)
    std::vector<uint8> tiles[4];
    for (uint32 i = 0; i < 4; i++)
    {
        const BtxBlendSource &source = bPresent[i] ? sources[i] : sources[0];
        const float footU = (float)source.width / (float)repeatWidth;
        const float footV = (float)source.height / (float)repeatHeight;
        tiles[i].resize(repeatWidth * repeatHeight * 4);
        for (uint32 y = 0; y < repeatHeight; y++)
            for (uint32 x = 0; x < repeatWidth; x++)
                BtxSampleSource(source, ((float)x + 0.5f) / (float)repeatWidth, ((float)y + 0.5f) / (float)repeatHeight,
                                footU, footV, &tiles[i][(y * repeatWidth + x) * 4]);
    }

    std::vector<uint8> pixels(width * height * 4), next;
    for (uint32 y = 0; y < height; y++)
    {
        const float v = ((float)y + 0.5f) / (float)height;
        const size_t tileRow = (size_t)(y % repeatHeight) * repeatWidth * 4;
        size_t tileColumn = 0;
        for (uint32 x = 0; x < width; x++)
        {
            const float u = ((float)x + 0.5f) / (float)width;
            uint8 maskTexel[4];

            // A layer is weighed by the mask's channel of its own letter: landscapeMapR by red, G by green, B by blue.
            // The packs' ground is grass in R and the sand and rock the seabed and the shore show in A, so the letters
            // are the channels and not the order the layers are listed in.
            //
            // The picture is what MapViewerCpp's MODEL_FS draws in the mode it says the game uses ("база A, поверх B->G->R",
            // its mode 2): layer A is the ground itself, and B, G and R are laid over it in that order, each by its own
            // channel's weight. Nothing is divided by the weights' sum: the mask's dark side is what lets the base
            // through, and a mask that is 5 of 255 red (the packs' ground is mostly that dark) leaves it showing, where
            // the sum-normalised average (the shader's mode 0, what this blend did before) blew such a mask's noise up
            // to a whole layer and drew the ground with ragged spots. The alpha channel weighs nothing in this mode -
            // A is the base the other three go over - so a mask without one needs no special case either
            BtxSampleSource(maskSource, u, v, maskFootU, maskFootV, maskTexel);

            uint8 *pTo = &pixels[(y * width + x) * 4];
            const size_t tileAt = tileRow + tileColumn;
            const uint8 *pBase = &tiles[0][tileAt];
            for (uint32 c = 0; c < 3; c++)
                pTo[c] = pBase[c];
            // B, G, then R: a layer the material doesn't have is in its tile as the first one, so its weight changes
            // nothing, and a weight of 0 is left out rather than mixed
            for (uint32 i = 1; i < 4; i++)
            {
                const uint32 weight = maskTexel[3 - i];  // layer B's is blue, G's green, R's red
                if (weight == 0)
                    continue;
                const uint8 *texel = &tiles[i][tileAt];
                for (uint32 c = 0; c < 3; c++)
                    pTo[c] = (uint8)((pTo[c] * (255 - weight) + texel[c] * weight + 127) / 255);
            }
            pTo[3] = 255;  // the ground is opaque

            tileColumn += 4;
            if (tileColumn == (size_t)repeatWidth * 4)
                tileColumn = 0;
        }
    }

    // the chunk the reader takes, as BtxDecode makes one: DXT1 for a big picture, 888 for a small or odd one, and every
    // level down to 1 x 1 made by halving
    uint32 numLevels = 1;
    while (MAX(width, height) >> numLevels)
        numLevels++;
    const bool bDxt = width % 4 == 0 && height % 4 == 0 && width * height > BTX_MIN_DXT_PIXELS;

    uint32 levelsSize = 0;
    for (uint32 i = 0; i < numLevels; i++)
    {
        const uint32 w = MAX(width >> i, 1u), h = MAX(height >> i, 1u);
        levelsSize += 4 + (bDxt ? (w + 3) / 4 * ((h + 3) / 4) * 8 : w * h * 4);
    }
    chunk.reserve(24 + NATIVE_HEADER_SIZE + levelsSize);
    AddNativeHeader(chunk, width, height, numLevels, false, bDxt, levelsSize);

    uint32 levelWidth = width, levelHeight = height;
    for (uint32 level = 0; level < numLevels; level++)
    {
        BtxAddLevel(chunk, pixels, levelWidth, levelHeight, bDxt);
        if (level + 1 < numLevels)
        {
            next.resize(MAX(levelWidth >> 1, 1u) * MAX(levelHeight >> 1, 1u) * 4);
            HalveLevel(&pixels[0], levelWidth, levelHeight, &next[0]);
            pixels.swap(next);
            levelWidth = MAX(levelWidth >> 1, 1u);
            levelHeight = MAX(levelHeight >> 1, 1u);
        }
    }

    pWhy.clear();
    return true;
}

bool BtxReadEdges(const uint8 *pFile, uint32 size, BtxEdges &edges)
{
    std::string pWhy;
    BtxHeader header;
    if (!ReadBtxHeader(pFile, size, header, pWhy))
        return false;
    const KtxFormat &format = header.format;
    const uint32 width = header.width, height = header.height, levelSize = format.LevelSize(width, height);
    const uint32 left = size - (uint32)(header.pLevels - pFile);
    if (left < 4 || BtxGet32(header.pLevels) < levelSize || left - 4 < levelSize)
        return false;
    const uint8 *pData = header.pLevels + 4;

    std::vector<uint8> pixels(width * height * 4);
    if (format.blockWidth)
    {
        // only the blocks along the edges are unpacked
        const uint32 columns = (width + format.blockWidth - 1) / format.blockWidth;
        const uint32 rows = (height + format.blockHeight - 1) / format.blockHeight;
        uint8 texels[ASTC_MAX_TEXELS * 4];
        for (uint32 row = 0; row < rows; row++)
            for (uint32 column = 0; column < columns; column++)
            {
                if (row != 0 && row != rows - 1 && column != 0 && column != columns - 1)
                    continue;
                if (!AstcDecodeBlock(pData + (row * columns + column) * 16, format.blockWidth, format.blockHeight,
                                     texels))
                    continue;
                const uint32 x = column * format.blockWidth, y = row * format.blockHeight;
                for (uint32 i = 0; i < (uint32)format.blockHeight && y + i < height; i++)
                    memcpy(&pixels[((y + i) * width + x) * 4], &texels[i * format.blockWidth * 4],
                           MIN((uint32)format.blockWidth, width - x) * 4);
            }
    }
    else
        KtxDecodeLevel(format, pData, width, height, &pixels[0]);

    SampleEdge(&pixels[0], width, 4, edges.top);
    SampleEdge(&pixels[(height - 1) * width * 4], width, 4, edges.bottom);
    SampleEdge(&pixels[0], height, width * 4, edges.left);
    SampleEdge(&pixels[(width - 1) * 4], height, width * 4, edges.right);
    return true;
}

void BtxPlainColour(uint8 grey, std::vector<uint8> &chunk)
{
    chunk.clear();
    AddNativeHeader(chunk, 1, 1, 1, false, false, 4 + 4);
    AddBytes(chunk, 4, 4);
    AddBytes(chunk, 0xff000000 | grey << 16 | grey << 8 | grey, 4);
}
