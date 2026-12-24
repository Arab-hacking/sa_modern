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
// the BTX flags
const uint32 BTX_HAS_ALPHA = 0x02;

const uint32 KTX_HEADER_SIZE = 64;
const uint32 KTX_ENDIANNESS = 0x04030201;
const uint32 KTX_MAX_TEXTURE_SIZE = 4096;

// the OpenGL enums KTX names its formats with
enum
{
    KTX_UNSIGNED_BYTE = 0x1401,
    KTX_UNSIGNED_SHORT_4_4_4_4 = 0x8033,
    KTX_UNSIGNED_SHORT_5_6_5 = 0x8363,
    KTX_RGB = 0x1907,
    KTX_RGBA = 0x1908,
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

// How a KTX file's levels are stored
struct KtxFormat
{
    int32 blockWidth, blockHeight;  // ASTC's, or 0
    uint32 type, format;  // the plain pixels'

    uint32 LevelSize(uint32 width, uint32 height) const
    {
        if (blockWidth)
            return (width + blockWidth - 1) / blockWidth * ((height + blockHeight - 1) / blockHeight) * 16;
        const uint32 pixelSize = type != KTX_UNSIGNED_BYTE ? 2 : format == KTX_RGB ? 3 : 4;
        return ((width * pixelSize + 3) & ~3u) * height;  // KTX's rows are padded to 4 bytes
    }
};

// a level to 8-bit RGBA
void KtxDecodeLevel(const KtxFormat &format, const uint8 *pData, uint32 width, uint32 height, uint8 *pPixels)
{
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

    const uint32 stride = format.LevelSize(width, height) / height;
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
            if (format.type == KTX_UNSIGNED_SHORT_5_6_5)
            {
                pPixels[0] = (uint8)((p >> 11) * 255 / 31);
                pPixels[1] = (uint8)((p >> 5 & 0x3f) * 255 / 63);
                pPixels[2] = (uint8)((p & 0x1f) * 255 / 31);
                pPixels[3] = 255;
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

bool ReadBtxHeader(const uint8 *pFile, uint32 size, BtxHeader &header, const char *&pWhy)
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
        header.height > KTX_MAX_TEXTURE_SIZE || numFaces > 1)
        return false;
    pWhy = "its pixel format isn't one the game reads";
    if (format.type == 0)
    {
        uint32 blockSize = internalFormat - KTX_ASTC_FIRST;
        if (blockSize >= 14)
            blockSize = internalFormat - KTX_ASTC_SRGB_FIRST;
        if (blockSize >= 14)
            return false;
        format.blockWidth = AstcBlockSizes[blockSize][0];
        format.blockHeight = AstcBlockSizes[blockSize][1];
    }
    else if (!(format.type == KTX_UNSIGNED_BYTE && (format.format == KTX_RGB || format.format == KTX_RGBA)) &&
             format.type != KTX_UNSIGNED_SHORT_4_4_4_4 && format.type != KTX_UNSIGNED_SHORT_5_6_5)
        return false;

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
}

bool BtxDecode(const uint8 *pFile, uint32 size, std::vector<uint8> &chunk, const char *&pWhy)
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
        const uint32 fileSize = format.LevelSize(levelWidth, levelHeight);
        bFromFile = bFromFile && level < numFileLevels && pFileEnd - pLevel >= 4 && BtxGet32(pLevel) == fileSize &&
                    (uint32)(pFileEnd - pLevel) - 4 >= fileSize;
        if (level == 0 && !bFromFile)
            return false;
        if (bFromFile)
        {
            pixels.resize(levelWidth * levelHeight * 4);
            KtxDecodeLevel(format, pLevel + 4, levelWidth, levelHeight, &pixels[0]);
            const uint32 step = MIN(4 + ((fileSize + 3) & ~3u), (uint32)(pFileEnd - pLevel));
            pLevel += step;
        }

        if (level == 0)
        {
            // a texture marked as having alpha that is all opaque needn't be blended, or take DXT5's double size
            bool bOpaque = true;
            for (uint32 i = 3; bAlpha && bOpaque && i < pixels.size(); i += 4)
                bOpaque = pixels[i] == 255;
            if (bOpaque)
                bAlpha = false;
            bDxt = width % 4 == 0 && height % 4 == 0 && width * height > BTX_MIN_DXT_PIXELS;

            uint32 levelsSize = 0;
            for (uint32 i = 0; i < numLevels; i++)
            {
                const uint32 w = MAX(width >> i, 1u), h = MAX(height >> i, 1u);
                levelsSize += 4 + (bDxt ? (w + 3) / 4 * ((h + 3) / 4) * (bAlpha ? 16 : 8) : w * h * 4);
            }
            chunk.reserve(24 + NATIVE_HEADER_SIZE + levelsSize);
            AddNativeHeader(chunk, width, height, numLevels, bAlpha, bDxt, levelsSize);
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
    pWhy = NULL;
    return true;
}

bool BtxReadEdges(const uint8 *pFile, uint32 size, BtxEdges &edges)
{
    const char *pWhy;
    BtxHeader header;
    if (!ReadBtxHeader(pFile, size, header, pWhy))
        return false;
    const KtxFormat &format = header.format;
    const uint32 width = header.width, height = header.height, levelSize = format.LevelSize(width, height);
    const uint32 left = size - (uint32)(header.pLevels - pFile);
    if (left < 4 || BtxGet32(header.pLevels) != levelSize || left - 4 < levelSize)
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
