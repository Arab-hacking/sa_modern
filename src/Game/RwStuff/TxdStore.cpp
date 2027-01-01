#include "TxdStore.h"

#include <windows.h>  // the archive textures' threads
#include <stdio.h>
#include <string.h>
#include <deque>
#include <map>
#include <string>
#include <vector>
#include <rpanisot.h>
#include <rpmatfx.h>  // RpMatFXMaterialGetLandscapeTexture

#include "../Core/Directory.h"  // CBpcFolder
#include "../Core/KeyGen.h"
#include "../Renderer/Streaming.h"
// the original's file works out Camera.h's constants at startup (8556c0, #383)
#include "../Core/Camera.h"

#define rwID_TXDPARENTPLUGIN 0x0253F2F5

#include "TxdLoad.h"
#include "../skeleton/platform.h"  // psFatalErrorMessage (#5711)
#include "../Renderer/MissingAssets.h"

static RwInt32 ms_txdPluginOffset;
int32 CTxdStore::ms_lastSlotFound;
RwTexDictionary *CTxdStore::ms_pStoredTxd;
CPool<TxdDef, TxdDef> *CTxdStore::ms_pTxdPool;
static int32 gSpecialSlots[NUM_TXD_SPECIAL_SLOTS];

void *TxdParentConstructor(void *pTxd, RwInt32 offset, RwInt32 size)
{
    *(RwTexDictionary **)((RwUInt8 *)pTxd + ms_txdPluginOffset) = NULL;
    return pTxd;
}

void *TxdParentDestructor(void *pTxd, RwInt32 offset, RwInt32 size)
{
    return pTxd;
}

void *TxdParentCopyConstructor(void *pDestTxd, const void *pSrcTxd, RwInt32 offset, RwInt32 size)
{
    *(RwTexDictionary **)((RwUInt8 *)pDestTxd + ms_txdPluginOffset) =
        *(RwTexDictionary *const *)((const RwUInt8 *)pSrcTxd + ms_txdPluginOffset);
    return pDestTxd;
}

RwTexture *TxdStoreLoadCB(const char *pTexname, const char *pMaskName);

void CTxdStore::Initialise()
{
    if (ms_pTxdPool == NULL)
        ms_pTxdPool = new CPool<TxdDef, TxdDef>(TXDSTORE_SIZE, "TexDictionary");

    for (int32 i = 0; i < NUM_TXD_SPECIAL_SLOTS; i++)
        gSpecialSlots[i] = AddTxdSlot("*");

    RwTextureSetFindCallBack(TxdStoreFindCB);
    RwTextureSetReadCallBack(TxdStoreLoadCB);

    // Not PC's: the BTX textures' archives, in the game's folder
    if (gTextureArchives.Open("textures", ".bpc", ".btx"))
        gTexturePreviews.Open("textures", ".bpc.tmb", ".btx");
}

bool CTxdStore::PluginAttach()
{
    int plugInSize = sizeof(RwTexDictionary *);
    ms_txdPluginOffset = RwTexDictionaryRegisterPlugin(plugInSize, rwID_TXDPARENTPLUGIN, TxdParentConstructor,
                                                       TxdParentDestructor, TxdParentCopyConstructor);

    return ms_txdPluginOffset != -1;
}

// A plain delete: its own null test keeps the pool in eax for the test and copies it for the destructor, where an if
// round it tests the copy
void CTxdStore::Shutdown()
{
    delete ms_pTxdPool;
}

void CTxdStore::GameShutdown()
{
    for (int32 i = 0; i < TXDSTORE_SIZE; i++)
    {
        if (IsValidSlot(i) && GetNumRefs(i) == 0)
            RemoveTxdSlot(i);
    }
}

int32 CTxdStore::AddTxdSlot(const char *pName)
{
    TxdDef *pTxdDef = ms_pTxdPool->New();
    if (pTxdDef == NULL)
        return -1;  // PC crashed

    pTxdDef->pTxd = NULL;
    pTxdDef->refCount = 0;
    pTxdDef->parentId = -1;

    pTxdDef->m_hashKey = CKeyGen::GetUppercaseKey(pName);

    return ms_pTxdPool->GetJustIndex(pTxdDef);
}

void CTxdStore::RemoveTxdSlot(int32 index)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    if (pTxdDef->pTxd)
        RwTexDictionaryDestroy(pTxdDef->pTxd);

    ms_pTxdPool->Delete(ms_pTxdPool->GetSlot(index));
}

int32 CTxdStore::FindTxdSlot(const char *pName)
{
    TxdDef *pTxdDef;
    uint32 key = CKeyGen::GetUppercaseKey(pName);

    for (int32 i = ms_lastSlotFound; i >= 0; i--)
    {
        pTxdDef = ms_pTxdPool->GetSlot(i);

        if (pTxdDef && pTxdDef->m_hashKey == key)
        {
            ms_lastSlotFound = i;
            return i;
        }
    }

    for (int32 i = ms_lastSlotFound + 1; i < ms_pTxdPool->GetSize(); i++)
    {
        pTxdDef = ms_pTxdPool->GetSlot(i);

        if (pTxdDef && pTxdDef->m_hashKey == key)
        {
            ms_lastSlotFound = i;
            return i;
        }
    }

    return -1;
}

int32 CTxdStore::FindTxdSlotFromHashKey(const int32 hashKey)
{
    TxdDef *pTxdDef;

    for (int32 i = 0; i < ms_pTxdPool->GetSize(); i++)
    {
        pTxdDef = ms_pTxdPool->GetSlot(i);

        if (pTxdDef && pTxdDef->m_hashKey == hashKey)
            return i;
    }

    return -1;
}

bool CTxdStore::LoadTxd(int32 index, const char *pFilename)
{
    char path[260];  // #4452: Windows' MAX_PATH as a literal (Android's LoadTxd is empty)
    RwStream *pStream;

    sprintf(path, "%s", pFilename);

    // Fix (#5711): a TXD that can't be opened is an error. PC tried to open it again for good (over a million times
    // in 40 s for a missing models\hud.txd in smeas2's run), so the game hung at start-up with no message. These are
    // the game's own loose TXDs (the HUD, fonts, menus, particles...), which it can't go on without
    pStream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, path);
    if (pStream == NULL)
    {
        char text[512];
        snprintf(text, sizeof(text),
                 "The game's texture file %s can't be opened (is it missing?).\n\nCheck the game's files (or copy "
                 "them again).",
                 pFilename);
        psFatalErrorMessage(text);
    }

    bool bResult = LoadTxd(index, pStream);

    RwStreamClose(pStream, NULL);

    return bResult;
}

void CTxdStore::SetupTxdParent(int32 index)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    if (pTxdDef->parentId != -1)
    {
        TxdDef *pParentTxdDef = ms_pTxdPool->GetSlot(pTxdDef->parentId);

        SetTxdParent(pTxdDef->pTxd, pParentTxdDef->pTxd);
        AddRef(pTxdDef->parentId);
    }
}

bool CTxdStore::LoadTxd(int32 index, RwStream *pStream)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    if (RwStreamFindChunk(pStream, rwID_TEXDICTIONARY, NULL, NULL))
    {
        pTxdDef->pTxd = RwTexDictionaryGtaStreamRead(pStream);

        if (pTxdDef->pTxd)
            SetupTxdParent(index);

        return pTxdDef->pTxd != NULL;
    }

    return false;
}

bool CTxdStore::StartLoadTxd(int32 index, RwStream *pStream)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    if (RwStreamFindChunk(pStream, rwID_TEXDICTIONARY, NULL, NULL))
    {
        pTxdDef->pTxd = RwTexDictionaryGtaStreamRead1(pStream);

        return pTxdDef->pTxd != NULL;
    }

    return false;
}

bool CTxdStore::FinishLoadTxd(int32 index, RwStream *pStream)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    pTxdDef->pTxd = RwTexDictionaryGtaStreamRead2(pStream, pTxdDef->pTxd);

    if (pTxdDef->pTxd)
        SetupTxdParent(index);

    return pTxdDef->pTxd != NULL;
}

// Ours (#5711, #5712): an empty dictionary in place of a TXD the streaming gave up on, whose parent is MissingAssets'
// (TxdStoreFindCB). Its real parent is referenced as SetupTxdParent's would be, so RemoveTxd's RemoveRef stays even
void CTxdStore::CreateStandIn(int32 index)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    pTxdDef->pTxd = RwTexDictionaryCreate();
    SetTxdParent(pTxdDef->pTxd, MissingAssetsParentTxd());
    if (pTxdDef->parentId != -1)
        AddRef(pTxdDef->parentId);
}

// Its parent can still be on its way, unlike LoadTxd's: LinkParent is for when it has come. It has its reference already
void CTxdStore::CreateEmpty(int32 index)
{
    Create(index);
    SetupTxdParent(index);
}

void CTxdStore::LinkParent(int32 index)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    if (pTxdDef->pTxd && pTxdDef->parentId != -1 && GetTxdParent(pTxdDef->pTxd) == NULL)
        SetTxdParent(pTxdDef->pTxd, ms_pTxdPool->GetSlot(pTxdDef->parentId)->pTxd);
}

void CTxdStore::Create(int32 index)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    pTxdDef->pTxd = RwTexDictionaryCreate();
}

RwTexture *RemoveIfRefCountIsGreaterThanOne(RwTexture *pTexture, void *pData)
{
    if (pTexture->refCount > 1)
    {
        RwTextureDestroy(pTexture);
        RwTexDictionaryRemoveTexture(pTexture);
    }

    return pTexture;
}

void CTxdStore::RemoveTxd(int32 index)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    if (pTxdDef->pTxd)
    {
        RwTexDictionaryForAllTextures(pTxdDef->pTxd, RemoveIfRefCountIsGreaterThanOne, NULL);
        RwTexDictionaryDestroy(pTxdDef->pTxd);
    }

    if (pTxdDef->parentId != -1)
        RemoveRef(pTxdDef->parentId);

    pTxdDef->pTxd = NULL;
}

void CTxdStore::SetCurrentTxd(int32 index)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    RwTexDictionarySetCurrent(pTxdDef->pTxd);
}

void CTxdStore::PushCurrentTxd()
{
    ms_pStoredTxd = RwTexDictionaryGetCurrent();
}

void CTxdStore::PopCurrentTxd()
{
    RwTexDictionarySetCurrent(ms_pStoredTxd);
    ms_pStoredTxd = NULL;
}

void CTxdStore::AddRef(int32 index)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    pTxdDef->refCount++;
}

void CTxdStore::RemoveRef(int32 index)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    pTxdDef->refCount--;

    if (pTxdDef->refCount <= 0)
        CStreaming::RemoveModel(index + RESOURCE_ID_TXD);
}

void CTxdStore::RemoveRefWithoutDelete(int32 index)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    pTxdDef->refCount--;
}

int32 CTxdStore::GetNumRefs(int32 index)
{
    TxdDef *pTxdDef = ms_pTxdPool->GetSlot(index);

    return pTxdDef->refCount;
}

int32 CTxdStore::GetSpecialTxdSlot(int32 index)
{
    return gSpecialSlots[index];
}

void CTxdStore::SetTxdParent(RwTexDictionary *pTxd, RwTexDictionary *pParent)
{
    *(RwTexDictionary **)((RwUInt8 *)pTxd + ms_txdPluginOffset) = pParent;
}

RwTexDictionary *CTxdStore::GetTxdParent(RwTexDictionary *pTxd)
{
    return *(RwTexDictionary **)((RwUInt8 *)pTxd + ms_txdPluginOffset);
}

RwTexture *TxdStoreLoadCB(const char *pTexname, const char *pMaskName)
{
    return NULL;
}

RwTexture *CTxdStore::TxdStoreFindCB(const char *pTexname)
{
    // Not PC's: a texture the TXDs don't have can be in textures/'s archives, which a model from mesh/ looks in first
    if (ms_bArchiveTexturesFirst)
    {
        RwTexture *pTexture = FindArchiveTexture(pTexname);
        return pTexture ? pTexture : FindTextureInTxds(pTexname);
    }
    RwTexture *pTexture = FindTextureInTxds(pTexname);
    if (pTexture == NULL || pTexture == MissingAssetsCheckerTexture())
    {
        RwTexture *pArchiveTexture = FindArchiveTexture(pTexname);
        if (pArchiveTexture)
            return pArchiveTexture;
    }
    return pTexture;
}

// PC's TxdStoreFindCB
RwTexture *CTxdStore::FindTextureInTxds(const char *pTexname)
{
    RwTexDictionary *pCurrent = RwTexDictionaryGetCurrent();

    while (pCurrent)
    {
        // Ours (#5711, #5712): a stand-in TXD's lookups end at MissingAssets' parent, which gives the checker. Only a
        // TXD the streaming gave up on has it, so a texture a model names that its own TXD doesn't have (1.0 has
        // such) is still not found, and untextured, as on PC
        if (pCurrent == MissingAssetsParentTxd())
            return MissingAssetsCheckerTexture();

        RwTexture *pTexture = RwTexDictionaryFindNamedTexture(pCurrent, pTexname);

        if (pTexture)
            return pTexture;

        pCurrent = GetTxdParent(pCurrent);
    }

    return NULL;
}

// BTX textures (textures/*.bpc), not PC's from here to the file's end.
//
// These textures are in no TXD: a model names one, and it's found by its name in all the archives. So there's one of
// each for every model that uses it, kept here with a reference of its own, and let go when only that one is left and
// the memory is needed (CStreaming::MakeSpaceFor).
//
// Unpacking one takes some tens of milliseconds (BtxDecode turns ASTC into what D3D9 has), too long for a frame. So a
// texture starts as its preview, an 8 x 8 copy from the .tmb archive that the main thread unpacks at once, or grey
// without one, and ARCHIVE_TEXTURE_THREADS threads unpack the pictures. RenderWare is only the main thread's, so the
// threads leave a chunk of memory in the form a TXD has, and UpdateArchiveTextures makes the texture from it

#define ARCHIVE_TEXTURE_THREADS 2
// the bytes of pictures UpdateArchiveTextures makes in a frame (at least one picture), and those the threads may have
// waiting for it
#define ARCHIVE_TEXTURE_FRAME_BYTES (2 * 1024 * 1024)
#define ARCHIVE_TEXTURE_WAITING_BYTES (48 * 1024 * 1024)
#define ARCHIVE_TEXTURE_PLAIN_GREY 128

bool CTxdStore::ms_bArchiveTexturesFirst;

namespace
{
struct ArchiveTexture
{
    int32 file;
    std::string name;  // the archives' name, lower case
    RwTexture *pTexture;
    uint32 bytes;  // its picture's, 0 while it has none
    uint32 lastAsked;  // gAskedCount when a model last asked for it
    bool bWaiting;  // for its picture: it stays until the threads are done with it
};

// a picture, from the queue to the main thread
struct ArchivePicture
{
    ArchiveTexture *pFor;
    std::vector<uint8> chunk;  // empty if it couldn't be read
};

// the containers are never destroyed: an exit() from anywhere (psFatalErrorMessage) would destroy them under the threads
std::map<std::string, ArchiveTexture *> &gArchiveTextures = *new std::map<std::string, ArchiveTexture *>;
std::map<RwTexture *, ArchiveTexture *> &gArchiveByTexture = *new std::map<RwTexture *, ArchiveTexture *>;
uint32 gArchiveTextureMemory;

// a BR landscape material waiting for its five layers to unpack, so they can be blended into its base texture
struct LandscapeMaterial
{
    RwTexture *pDiffuse;
    ArchiveTexture *layers[5];  // R, G, B, A, mask
};

std::vector<LandscapeMaterial *> &gLandscapeMaterials = *new std::vector<LandscapeMaterial *>;
std::map<RwTexture *, bool> &gCompositedDiffuses = *new std::map<RwTexture *, bool>;
uint32 gAskedCount;
bool gUnusedJustRemoved;  // in this frame: RemoveUnusedArchiveTextures

// the threads' side: the lists are under gPictureLock, and gPicturesToDo counts what gPictureQueue has
CRITICAL_SECTION gPictureLock;
std::deque<ArchivePicture *> &gPictureQueue = *new std::deque<ArchivePicture *>;
std::deque<ArchivePicture *> &gPicturesDone = *new std::deque<ArchivePicture *>;
uint32 gPicturesDoneBytes;
HANDLE gPicturesToDo;
HANDLE gPictureThreads[ARCHIVE_TEXTURE_THREADS];
bool gPictureThreadsStarted;
volatile bool gPictureThreadsStop;

bool ReadBtx(const CBpcFolder &archives, int32 file, std::vector<uint8> &chunk)
{
    std::string pWhy;
    std::vector<uint8> data(archives.GetFileSize(file));
    if (!archives.ReadFile(file, &data[0]))
        return false;  // it has said why
    if (BtxDecode(&data[0], (uint32)data.size(), chunk, pWhy))
        return true;
    fprintf(stderr, "btx: can't use the texture %s: %s\n", archives.GetFileName(file), pWhy.c_str());
    chunk.clear();
    return false;
}

DWORD WINAPI ArchivePictureThread(LPVOID)
{
    for (;;)
    {
        WaitForSingleObject(gPicturesToDo, INFINITE);
        // pictures nobody has fetched for a while (a long load, a pause): no more until some are
        for (;;)
        {
            if (gPictureThreadsStop)
                return 0;
            EnterCriticalSection(&gPictureLock);
            const bool bRoom = gPicturesDoneBytes < ARCHIVE_TEXTURE_WAITING_BYTES;
            LeaveCriticalSection(&gPictureLock);
            if (bRoom)
                break;
            Sleep(5);
        }

        EnterCriticalSection(&gPictureLock);
        ArchivePicture *pPicture = gPictureQueue.front();
        gPictureQueue.pop_front();
        LeaveCriticalSection(&gPictureLock);

        ReadBtx(gTextureArchives, pPicture->pFor->file, pPicture->chunk);

        EnterCriticalSection(&gPictureLock);
        gPicturesDone.push_back(pPicture);
        gPicturesDoneBytes += (uint32)pPicture->chunk.size();
        LeaveCriticalSection(&gPictureLock);
    }
}

void StartPictureThreads()
{
    gPictureThreadsStarted = true;
    gPictureThreadsStop = false;
    InitializeCriticalSection(&gPictureLock);
    gPicturesToDo = CreateSemaphoreA(NULL, 0, 0x7fffffff, NULL);
    for (int32 i = 0; i < ARCHIVE_TEXTURE_THREADS; i++)
    {
        DWORD id;
        gPictureThreads[i] = CreateThread(NULL, 256 * 1024, ArchivePictureThread, NULL, 0, &id);
        if (gPictureThreads[i])
            SetThreadPriority(gPictureThreads[i], THREAD_PRIORITY_BELOW_NORMAL);
    }
}

RwTexture *TextureFromChunk(std::vector<uint8> &chunk)
{
    RwMemory memory;
    memory.start = &chunk[0];
    memory.length = (RwUInt32)chunk.size();
    RwStream *pStream = RwStreamOpen(rwSTREAMMEMORY, rwSTREAMREAD, &memory);
    if (pStream == NULL)
        return NULL;
    RwTexture *pTexture = RwTextureGtaStreamRead(pStream);
    RwStreamClose(pStream, &memory);
    if (pTexture != NULL)
        RpAnisotTextureSetMaxAnisotropy(pTexture, 16);  // no anisotropy is what makes the ground look smeared
    return pTexture;
}

// The models hold the RwTexture, so it stays and takes the new one's raster, whose texture goes with the old raster
void GiveTexturePicture(RwTexture *pTexture, RwTexture *pNew)
{
    RwRaster *pOldRaster = RwTextureGetRaster(pTexture);
    pTexture->raster = RwTextureGetRaster(pNew);
    pNew->raster = pOldRaster;
    RwTextureSetFilterMode(pTexture, RwTextureGetFilterMode(pNew));
    RpAnisotTextureSetMaxAnisotropy(pTexture, RpAnisotTextureGetMaxAnisotropy(pNew));
    RwTextureDestroy(pNew);
}

// one texel of a layer, bilinearly; the layers tile over the terrain cell, the mask is sampled once per cell
void SampleLayer(const std::vector<uint8> &pixels, uint32 width, uint32 height, float u, float v, bool wrap,
                 float out[4])
{
    float x, y, fx, fy;
    int32 x0, y0, x1, y1, j;

    if (wrap)
    {
        while (u < 0.0f)
            u += 1.0f;
        while (u >= 1.0f)
            u -= 1.0f;
        while (v < 0.0f)
            v += 1.0f;
        while (v >= 1.0f)
            v -= 1.0f;
    }

    x = u * (float)(width - 1);
    y = v * (float)(height - 1);
    x0 = (int32)x;
    y0 = (int32)y;
    fx = x - (float)x0;
    fy = y - (float)y0;
    x1 = x0 + 1;
    y1 = y0 + 1;
    if (x1 > (int32)width - 1)
        x1 = (int32)width - 1;
    if (y1 > (int32)height - 1)
        y1 = (int32)height - 1;

    for (j = 0; j < 4; j++)
    {
        float top = pixels[(y0 * (int32)width + x0) * 4 + j] * (1.0f - fx) +
                    pixels[(y0 * (int32)width + x1) * 4 + j] * fx;
        float bottom = pixels[(y1 * (int32)width + x0) * 4 + j] * (1.0f - fx) +
                       pixels[(y1 * (int32)width + x1) * 4 + j] * fx;

        out[j] = top * (1.0f - fy) + bottom * fy;
    }
}

void ReleaseLandscapeMaterial(LandscapeMaterial *pLandscape)
{
    uint32 i;

    RwTextureDestroy(pLandscape->pDiffuse);
    for (i = 0; i < 5; i++)
        RwTextureDestroy(pLandscape->layers[i]->pTexture);
}

// the terrain blend as MapViewer's shader does it (its mode 2): the A layer as the base, the B, G and R layers
// mixed over it by the blue, green and red of the mask, the layers tiled 8 times over the mask (one terrain
// cell); without it a whole layer is stretched over the cell, which is the smeared ground
bool TryCompositeLandscape(LandscapeMaterial *pLandscape)
{
    std::vector<uint8> layerPixels[5];
    uint32 layerWidth[5], layerHeight[5], width, height, potWidth, potHeight, x, y, i;
    std::vector<uint8> composite;
    RwRaster *pRaster;
    RwTexture *pNew;
    uint8 *pPixels;
    int32 stride;

    for (i = 0; i < 5; i++)
    {
        ArchiveTexture *pLayer = pLandscape->layers[i];
        std::vector<uint8> data;

        if (pLayer->bytes == 0)  // the full picture hasn't unpacked yet (a preview would bake in blur)
            return false;

        data.resize(gTextureArchives.GetFileSize(pLayer->file));
        if (data.empty() || !gTextureArchives.ReadFile(pLayer->file, &data[0]) ||
            !BtxDecodePixels(&data[0], (uint32)data.size(), layerPixels[i], layerWidth[i], layerHeight[i]))
            return false;
    }

    /* which of the two is the mask: by the roles the mask is almost black (its weights), the base layer a
       picture; if the A slot reads as a mask and the mask slot as a picture, they are swapped in this data */
    int32 maskIndex = 4, baseIndex = 3;

    {
        uint32 avgSum[5];
        int32 layer;

        for (layer = 0; layer < 5; layer++)
        {
            const std::vector<uint8> &pixels = layerPixels[layer];
            uint64 sum = 0;
            size_t texel;

            for (texel = 0; texel + 2 < pixels.size(); texel += 4)
                sum += pixels[texel] + pixels[texel + 1] + pixels[texel + 2];
            avgSum[layer] = pixels.size() > 0 ? (uint32)(sum / (pixels.size() / 4)) : 0;
        }

        if (avgSum[3] < avgSum[4] && avgSum[3] < 60)
        {
            maskIndex = 3;
            baseIndex = 4;
        }

        static int32 numLogged;
        if (numLogged++ < 3)
        {
            fprintf(stderr, "btx: landscape of %s (mask is layer %d):", RwTextureGetName(pLandscape->pDiffuse), maskIndex);
            for (layer = 0; layer < 5; layer++)
                fprintf(stderr, " [%d %s %ux%u avg3=%u]", layer, pLandscape->layers[layer]->name.c_str(),
                        layerWidth[layer], layerHeight[layer], avgSum[layer]);
            fprintf(stderr, "\n");
        }
    }

    width = layerWidth[maskIndex];
    height = layerHeight[maskIndex];
    potWidth = 1;
    potHeight = 1;
    while (potWidth < width)
        potWidth <<= 1;
    while (potHeight < height)
        potHeight <<= 1;

    composite.resize(potWidth * potHeight * 4);
    for (y = 0; y < potHeight; y++)
        for (x = 0; x < potWidth; x++)
        {
            float u = (x + 0.5f) / (float)potWidth, v = (y + 0.5f) / (float)potHeight;
            float mask[4], layerR[4], layerG[4], layerB[4], layerA[4], out[4];
            uint8 *dst;
            int32 j;

            SampleLayer(layerPixels[maskIndex], layerWidth[maskIndex], layerHeight[maskIndex], u, v, false, mask);
            SampleLayer(layerPixels[baseIndex], layerWidth[baseIndex], layerHeight[baseIndex], u * 8.0f, v * 8.0f,
                        true, layerA);
            SampleLayer(layerPixels[2], layerWidth[2], layerHeight[2], u * 8.0f, v * 8.0f, true, layerB);
            SampleLayer(layerPixels[1], layerWidth[1], layerHeight[1], u * 8.0f, v * 8.0f, true, layerG);
            SampleLayer(layerPixels[0], layerWidth[0], layerHeight[0], u * 8.0f, v * 8.0f, true, layerR);

            for (j = 0; j < 3; j++)
            {
                float res = layerA[j];

                res += (layerB[j] - res) * mask[2];
                res += (layerG[j] - res) * mask[1];
                res += (layerR[j] - res) * mask[0];
                out[j] = res;
            }
            out[3] = layerA[3];

            dst = &composite[(y * potWidth + x) * 4];
            for (j = 0; j < 4; j++)
                dst[j] = (uint8)(out[j] <= 0.0f ? 0.0f : out[j] >= 255.0f ? 255.0f : out[j] + 0.5f);
        }

    pRaster = RwRasterCreate(potWidth, potHeight, 32,
                             rwRASTERTYPETEXTURE | rwRASTERFORMAT8888 | rwRASTERFORMATAUTOMIPMAP);
    if (pRaster == NULL)
        return false;

    pPixels = RwRasterLock(pRaster, 0, rwRASTERLOCKWRITE);
    if (pPixels == NULL)
    {
        RwRasterDestroy(pRaster);
        return false;
    }
    stride = RwRasterGetStride(pRaster);
    for (y = 0; y < potHeight; y++)
    {
        uint8 *dstRow = pPixels + y * stride;
        const uint8 *srcRow = &composite[y * potWidth * 4];

        for (x = 0; x < potWidth; x++)  // a raster's 8888 texels are B, G, R, A in memory
        {
            dstRow[x * 4 + 0] = srcRow[x * 4 + 2];
            dstRow[x * 4 + 1] = srcRow[x * 4 + 1];
            dstRow[x * 4 + 2] = srcRow[x * 4 + 0];
            dstRow[x * 4 + 3] = srcRow[x * 4 + 3];
        }
    }
    RwRasterUnlock(pRaster);

    pNew = RwTextureCreate(pRaster);
    if (pNew == NULL)
    {
        RwRasterDestroy(pRaster);
        return false;
    }
    RwTextureSetName(pNew, RwTextureGetName(pLandscape->pDiffuse));
    RwTextureSetFilterMode(pNew, RwTextureGetFilterMode(pLandscape->pDiffuse));  // GiveTexturePicture copies both
    RpAnisotTextureSetMaxAnisotropy(pNew, 16);
    GiveTexturePicture(pLandscape->pDiffuse, pNew);
    gCompositedDiffuses[pLandscape->pDiffuse] = true;
    return true;
}

std::string LowerCaseName(const char *pName)
{
    std::string name(pName);
    for (size_t i = 0; i < name.size(); i++)
        if (name[i] >= 'A' && name[i] <= 'Z')
            name[i] += 'a' - 'A';
    return name;
}
}

bool CTxdStore::HasTextureArchives()
{
    return gTextureArchives.IsOpen();
}

uint32 CTxdStore::GetArchiveTextureMemory()
{
    return gArchiveTextureMemory;
}

bool CTxdStore::IsArchiveTexture(const char *pTexname)
{
    return gTextureArchives.IsOpen() && gTextureArchives.FindFile(pTexname) != -1;
}

bool CTxdStore::GetArchiveTextureEdges(const char *pTexname, BtxEdges &edges)
{
    const int32 file = gTextureArchives.IsOpen() ? gTextureArchives.FindFile(pTexname) : -1;
    if (file == -1 || gTextureArchives.GetFileSize(file) == 0)
        return false;
    std::vector<uint8> data(gTextureArchives.GetFileSize(file));
    return gTextureArchives.ReadFile(file, &data[0]) && BtxReadEdges(&data[0], (uint32)data.size(), edges);
}

RwTexture *CTxdStore::FindArchiveTexture(const char *pTexname)
{
    if (!gTextureArchives.IsOpen() || pTexname[0] == '\0')
        return NULL;

    std::string name = LowerCaseName(pTexname);
    int32 file = gTextureArchives.FindFile(name.c_str());
    if (file == -1)
    {
        // a model may name a picture's file: "wall.tga"
        const size_t dot = name.find('.');
        if (dot == std::string::npos || dot == 0)
        {
            static int32 numMissed;
            if (numMissed++ < 25)
                fprintf(stderr, "btx: no texture named %s in the archives\n", pTexname);
            return NULL;
        }
        name.erase(dot);
        file = gTextureArchives.FindFile(name.c_str());
        if (file == -1)
        {
            static int32 numMissed;
            if (numMissed++ < 25)
                fprintf(stderr, "btx: no texture named %s in the archives\n", pTexname);
            return NULL;
        }
    }

    std::map<std::string, ArchiveTexture *>::iterator it = gArchiveTextures.find(name);
    if (it != gArchiveTextures.end())
    {
        it->second->lastAsked = ++gAskedCount;
        return it->second->pTexture;
    }

    std::vector<uint8> chunk;
    const int32 preview = gTexturePreviews.FindFile(name.c_str());
    if (preview == -1 || !ReadBtx(gTexturePreviews, preview, chunk))
    {
        static int32 numNoPreview;
        if (preview == -1 && numNoPreview++ < 10)
            fprintf(stderr, "btx: no preview for the texture %s\n", name.c_str());
        BtxPlainColour(ARCHIVE_TEXTURE_PLAIN_GREY, chunk);
    }
    RwTexture *pTexture = TextureFromChunk(chunk);
    if (pTexture == NULL)
    {
        static int32 numPreviewFailed;
        if (numPreviewFailed++ < 25)
            fprintf(stderr, "btx: the graphics card didn't take the preview of the texture %s\n", name.c_str());
        return NULL;
    }
    RwTextureSetName(pTexture, name.substr(0, rwTEXTUREBASENAMELENGTH - 1).c_str());

    ArchiveTexture *pArchiveTexture = new ArchiveTexture;
    pArchiveTexture->file = file;
    pArchiveTexture->name = name;
    pArchiveTexture->pTexture = pTexture;
    pArchiveTexture->bytes = 0;
    pArchiveTexture->lastAsked = ++gAskedCount;
    pArchiveTexture->bWaiting = true;
    gArchiveTextures[name] = pArchiveTexture;
    gArchiveByTexture[pTexture] = pArchiveTexture;

    if (!gPictureThreadsStarted)
        StartPictureThreads();
    ArchivePicture *pPicture = new ArchivePicture;
    pPicture->pFor = pArchiveTexture;
    EnterCriticalSection(&gPictureLock);
    gPictureQueue.push_back(pPicture);
    LeaveCriticalSection(&gPictureLock);
    ReleaseSemaphore(gPicturesToDo, 1, NULL);
    return pTexture;
}

// a material of a .mod model: when it is a BR landscape (all five layers read from the archives), its base
// texture is blended from the layers once every one of them has unpacked; until then it waits here, holding
// its textures so the eviction leaves them alone
void CTxdStore::RegisterLandscapeMaterial(RpMaterial *pMaterial)
{
    RwTexture *layers[5];
    RwTexture *pDiffuse;
    LandscapeMaterial *pLandscape;
    uint32 i, j;

    if (pMaterial == NULL || !gTextureArchives.IsOpen())
        return;

    pDiffuse = RpMaterialGetTexture(pMaterial);
    if (pDiffuse == NULL || gCompositedDiffuses[pDiffuse] != false)
        return;

    for (j = 0; j < gLandscapeMaterials.size(); j++)
        if (gLandscapeMaterials[j]->pDiffuse == pDiffuse)
            return;

    for (i = 0; i < 5; i++)
    {
        layers[i] = RpMatFXMaterialGetLandscapeTexture(pMaterial, i);
        if (layers[i] == NULL || gArchiveByTexture.find(layers[i]) == gArchiveByTexture.end())
            return;
    }

    pLandscape = new LandscapeMaterial;
    pLandscape->pDiffuse = pDiffuse;
    RwTextureAddRef(pDiffuse);
    for (i = 0; i < 5; i++)
    {
        pLandscape->layers[i] = gArchiveByTexture[layers[i]];
        RwTextureAddRef(layers[i]);
    }
    gLandscapeMaterials.push_back(pLandscape);

    if (TryCompositeLandscape(pLandscape))
    {
        ReleaseLandscapeMaterial(pLandscape);
        gLandscapeMaterials.pop_back();
        delete pLandscape;
    }
}

void CTxdStore::UpdateArchiveTextures()
{
    gUnusedJustRemoved = false;
    if (!gPictureThreadsStarted)
        return;

    uint32 bytes = 0;
    while (bytes < ARCHIVE_TEXTURE_FRAME_BYTES)
    {
        ArchivePicture *pPicture = NULL;
        EnterCriticalSection(&gPictureLock);
        if (!gPicturesDone.empty())
        {
            pPicture = gPicturesDone.front();
            gPicturesDone.pop_front();
            gPicturesDoneBytes -= (uint32)pPicture->chunk.size();
        }
        LeaveCriticalSection(&gPictureLock);
        if (pPicture == NULL)
            break;

        ArchiveTexture *pFor = pPicture->pFor;
        pFor->bWaiting = false;
        if (!pPicture->chunk.empty())
        {
            RwTexture *pNew = TextureFromChunk(pPicture->chunk);
            if (pNew)
            {
                static int32 numSwapped;
                if (++numSwapped == 1)
                    fprintf(stderr, "btx: the texture %s unpacked first\n", gTextureArchives.GetFileName(pFor->file));
                else if (numSwapped % 200 == 0)
                    fprintf(stderr, "btx: %d textures unpacked so far\n", numSwapped);
                GiveTexturePicture(pFor->pTexture, pNew);
                pFor->bytes = (uint32)pPicture->chunk.size();
                gArchiveTextureMemory += pFor->bytes;
                bytes += pFor->bytes;

                /* a landscape waiting on this layer may be blendable now */
                for (size_t i = 0; i < gLandscapeMaterials.size(); i++)
                {
                    LandscapeMaterial *pLandscape = gLandscapeMaterials[i];
                    bool bUses = false;
                    int32 j;

                    for (j = 0; j < 5; j++)
                        if (pLandscape->layers[j] == pFor)
                            bUses = true;

                    if (bUses && TryCompositeLandscape(pLandscape))
                    {
                        ReleaseLandscapeMaterial(pLandscape);
                        gLandscapeMaterials.erase(gLandscapeMaterials.begin() + i);
                        delete pLandscape;
                        i--;
                    }
                }
            }
            else
                fprintf(stderr, "btx: the graphics card didn't take the texture %s\n",
                        gTextureArchives.GetFileName(pFor->file));
        }
        delete pPicture;
    }
}

// It goes through all the textures, and CStreaming::MakeSpaceFor calls it for each file that comes in and each model it
// lets go. So it's done once a frame, and makes some more room than it's asked for
void CTxdStore::RemoveUnusedArchiveTextures(uint32 maxBytes)
{
    if (gArchiveTextureMemory <= maxBytes || gUnusedJustRemoved)
        return;
    gUnusedJustRemoved = true;
    maxBytes -= maxBytes / 16;

    // the oldest first
    std::map<uint32, std::map<std::string, ArchiveTexture *>::iterator> unused;
    std::map<std::string, ArchiveTexture *>::iterator it;
    for (it = gArchiveTextures.begin(); it != gArchiveTextures.end(); ++it)
        if (!it->second->bWaiting && it->second->pTexture->refCount == 1)
            unused[it->second->lastAsked] = it;
    std::map<uint32, std::map<std::string, ArchiveTexture *>::iterator>::iterator next;
    for (next = unused.begin(); next != unused.end() && gArchiveTextureMemory > maxBytes; ++next)
    {
        ArchiveTexture *pArchiveTexture = next->second->second;
        gArchiveTextureMemory -= pArchiveTexture->bytes;
        {
            static int32 numLetGo;
            if (numLetGo++ < 10)
                fprintf(stderr, "btx: let go of the texture %s\n", next->second->first.c_str());
        }
        gArchiveByTexture.erase(pArchiveTexture->pTexture);
        RwTextureDestroy(pArchiveTexture->pTexture);
        delete pArchiveTexture;
        gArchiveTextures.erase(next->second);
    }
}

// The threads end after the pictures they're on; the others aren't unpacked. A texture a model still has goes with it
void CTxdStore::ShutdownArchiveTextures()
{
    if (gPictureThreadsStarted)
    {
        gPictureThreadsStop = true;
        ReleaseSemaphore(gPicturesToDo, ARCHIVE_TEXTURE_THREADS, NULL);
        for (int32 i = 0; i < ARCHIVE_TEXTURE_THREADS; i++)
        {
            if (gPictureThreads[i] == NULL)
                continue;
            WaitForSingleObject(gPictureThreads[i], INFINITE);
            CloseHandle(gPictureThreads[i]);
        }
        CloseHandle(gPicturesToDo);
        DeleteCriticalSection(&gPictureLock);
        gPictureThreadsStarted = false;
        while (!gPictureQueue.empty())
        {
            delete gPictureQueue.front();
            gPictureQueue.pop_front();
        }
        while (!gPicturesDone.empty())
        {
            delete gPicturesDone.front();
            gPicturesDone.pop_front();
        }
        gPicturesDoneBytes = 0;
    }
    std::map<std::string, ArchiveTexture *>::iterator it;
    for (it = gArchiveTextures.begin(); it != gArchiveTextures.end(); ++it)
    {
        RwTextureDestroy(it->second->pTexture);
        delete it->second;
    }
    gArchiveTextures.clear();
    gArchiveTextureMemory = 0;
}
