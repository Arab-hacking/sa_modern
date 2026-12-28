#include "TxdStore.h"

#include <windows.h>  // the archive textures' threads
#include <stdio.h>
#include <string.h>
#include <deque>
#include <map>
#include <string>
#include <vector>
#include <rpanisot.h>
#include <rpmatfx.h>  // RpMatFXSetTerrainBlendCallBack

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

namespace
{
// rpmatfx's question (rpmatfx.h): a terrain material's five textures as the one picture they make, which
// FindTerrainBlendTexture further down answers
RwTexture *TerrainBlendCallBack(const RwChar *pLayerA, const RwChar *pLayerB, const RwChar *pLayerG,
                               const RwChar *pLayerR, const RwChar *pMask);
}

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

    // Not PC's: a terrain material's four landscape layers are blended by their mask here, into the one picture the
    // game can draw (FindTerrainBlendTexture); without the archives the callback answers NULL and a material keeps the
    // first layer, as a model with no such slots does
    RpMatFXSetTerrainBlendCallBack(TerrainBlendCallBack);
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
    int32 file;  // in gTextureArchives, -1 for a blend
    std::string name;  // the texture's own: its file's, in the archives or loose next to them
    RwTexture *pTexture;
    uint32 bytes;  // its picture's, 0 while it has none
    uint32 lastAsked;  // gAskedCount when a model last asked for it
    bool bWaiting;  // for its picture: it stays until the threads are done with it
    // not PC's: a terrain material's picture is four layers blended by a mask (ReadBtxBlend), not one file - their
    // names are A, B, G and R, then the mask, in the archives, any of the first four absent where the material has none
    bool bBlend;
    std::string blendNames[5];
};

// a picture, from the queue to the main thread
struct ArchivePicture
{
    ArchiveTexture *pFor;
    std::vector<uint8> chunk;  // empty if it couldn't be read
};

// the containers are never destroyed: an exit() from anywhere (psFatalErrorMessage) would destroy them under the threads
std::map<std::string, ArchiveTexture *> &gArchiveTextures = *new std::map<std::string, ArchiveTexture *>;
uint32 gArchiveTextureMemory;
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

// A texture's bytes: from the archives, or a loose .btx file of the same name in textures/ (the packs ship the pictures
// as both, and a set that has only the files could be read by nothing before). A name neither has is the caller's to say
bool ReadTextureFile(const std::string &name, std::vector<uint8> &data)
{
    data.clear();

    if (gTextureArchives.IsOpen())
    {
        const int32 file = gTextureArchives.FindFile(name.c_str());
        if (file != -1)
        {
            data.resize(gTextureArchives.GetFileSize(file));
            if (!data.empty() && gTextureArchives.ReadFile(file, &data[0]))
                return true;
            data.clear();
        }
    }

    const std::string path = std::string("textures\\") + name + ".btx";
    FILE *pFile = fopen(path.c_str(), "rb");
    if (pFile == NULL)
        return false;
    fseek(pFile, 0, SEEK_END);
    const long size = ftell(pFile);
    fseek(pFile, 0, SEEK_SET);
    bool bRead = size > 0;
    if (bRead)
    {
        data.resize((size_t)size);
        bRead = fread(&data[0], 1, (size_t)size, pFile) == (size_t)size;
    }
    fclose(pFile);
    if (!bRead)
        data.clear();
    return bRead;
}

// whether a texture's bytes are there at all, without reading them
bool TextureFileExists(const std::string &name)
{
    if (gTextureArchives.IsOpen() && gTextureArchives.FindFile(name.c_str()) != -1)
        return true;
    const std::string path = std::string("textures\\") + name + ".btx";
    return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

// a picture's bytes decoded into the chunk a TXD would have, from wherever they are
bool ReadPictureChunk(const std::string &name, std::vector<uint8> &chunk)
{
    std::string pWhy;
    std::vector<uint8> data;

    if (!ReadTextureFile(name, data))
    {
        chunk.clear();
        return false;
    }
    if (BtxDecode(&data[0], (uint32)data.size(), chunk, pWhy))
        return true;
    fprintf(stderr, "btx: can't use the texture %s: %s\n", name.c_str(), pWhy.c_str());
    chunk.clear();
    return false;
}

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

// What a texture says in the log: its file's name, or a blend's mask (a blend has no file of its own)
const char *ArchiveTextureName(const ArchiveTexture *pArchiveTexture)
{
    if (pArchiveTexture->bBlend)
        return pArchiveTexture->blendNames[4].c_str();
    if (pArchiveTexture->file == -1)
        return pArchiveTexture->name.c_str();  /* a loose .btx file */
    return gTextureArchives.GetFileName(pArchiveTexture->file);
}

// A terrain material's picture: its four layers blended by its mask. The chunk is the one BtxDecode makes (TxdLoad.h's
// BtxBlend), so the main thread reads it as it reads any other texture's
void ReadBtxBlend(const ArchiveTexture &texture, std::vector<uint8> &chunk)
{
    std::vector<uint8> data[5];
    for (int32 i = 0; i < 5; i++)
    {
        const std::string &name = texture.blendNames[i];
        if (name.empty() || !ReadTextureFile(name, data[i]))
            data[i].clear();  // a layer the material doesn't have, or the mask (refused below)
    }

    if (data[4].empty())
    {
        fprintf(stderr, "btx: can't blend the terrain's layers: its mask %s can't be read\n",
                texture.blendNames[4].c_str());
        chunk.clear();
        return;
    }

    BtxLayer layers[4];
    for (int32 i = 0; i < 4; i++)
    {
        layers[i].pFile = data[i].empty() ? NULL : &data[i][0];
        layers[i].size = (uint32)data[i].size();
    }
    BtxLayer mask;
    mask.pFile = &data[4][0];
    mask.size = (uint32)data[4].size();

    std::string why;
    if (!BtxBlend(layers, mask, chunk, why))
    {
        fprintf(stderr, "btx: can't blend the terrain's layers by %s: %s\n", texture.blendNames[4].c_str(), why.c_str());
        chunk.clear();
    }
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

        if (pPicture->pFor->bBlend)
            ReadBtxBlend(*pPicture->pFor, pPicture->chunk);
        else
            ReadPictureChunk(pPicture->pFor->name, pPicture->chunk);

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

std::string LowerCaseName(const char *pName)
{
    std::string name(pName);
    for (size_t i = 0; i < name.size(); i++)
        if (name[i] >= 'A' && name[i] <= 'Z')
            name[i] += 'a' - 'A';
    return name;
}

// rpmatfx's question (rpmatfx.h's RpMatFXSetTerrainBlendCallBack): a terrain material's five textures, as the one
// picture they make. Read as the material is read, so the archives answer, and NULL where they have no such textures
RwTexture *TerrainBlendCallBack(const RwChar *pLayerA, const RwChar *pLayerB, const RwChar *pLayerG,
                               const RwChar *pLayerR, const RwChar *pMask)
{
    return CTxdStore::FindTerrainBlendTexture(pLayerA, pLayerB, pLayerG, pLayerR, pMask);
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
    if (pTexname[0] == '\0')
        return NULL;

    std::string name = LowerCaseName(pTexname);
    int32 file = gTextureArchives.IsOpen() ? gTextureArchives.FindFile(name.c_str()) : -1;
    if (file == -1)
    {
        // a model may name a picture's file: "wall.tga"
        const size_t dot = name.find('.');
        if (dot != std::string::npos && dot != 0)
        {
            name.erase(dot);
            file = gTextureArchives.IsOpen() ? gTextureArchives.FindFile(name.c_str()) : -1;
        }
    }

    // not in an archive: a loose .btx file of that name is the same texture (the packs ship both)
    if (file == -1 && !TextureFileExists(name))
    {
        static int32 numMissed;
        if (numMissed++ < 25)
            fprintf(stderr, "btx: no texture named %s in the archives or in textures\\*.btx\n", pTexname);
        return NULL;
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
    pArchiveTexture->bBlend = false;
    pArchiveTexture->lastAsked = ++gAskedCount;
    pArchiveTexture->bWaiting = true;
    gArchiveTextures[name] = pArchiveTexture;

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

RwTexture *CTxdStore::FindTerrainBlendTexture(const char *pLayerA, const char *pLayerB, const char *pLayerG,
                                              const char *pLayerR, const char *pMask)
{
    if (pLayerA == NULL || pMask == NULL || pLayerA[0] == '\0' || pMask[0] == '\0')
        return NULL;

    const char *pNames[5] = {pLayerA, pLayerB, pLayerG, pLayerR, pMask};
    const std::string firstName = LowerCaseName(pLayerA), maskName = LowerCaseName(pMask);

    // the picture is only worth making when the archives hold what it's made of: else the material keeps the first
    // layer, which is a whole texture, rather than a stand-in that would stay one (a layer of the five missing is
    // passed over by ReadBtxBlend, which draws the first in its place)
    if (!TextureFileExists(firstName) || !TextureFileExists(maskName))
        return NULL;

    // a name of the picture's own: no archive file has a colon in its name, and every material with these five shares
    // it, so the tiles of a street are blended once. All five are in it - a mask and a first layer can come with other
    // layers under them, and those are other pictures
    std::string name = "lndblend:";
    for (int32 i = 0; i < 5; i++)
    {
        if (i != 0)
            name += "|";
        if (pNames[i] != NULL)
            name += LowerCaseName(pNames[i]);
    }

    std::map<std::string, ArchiveTexture *>::iterator it = gArchiveTextures.find(name);
    if (it != gArchiveTextures.end())
    {
        it->second->lastAsked = ++gAskedCount;
        return it->second->pTexture;
    }

    // the first layer's preview stands in until the picture comes (TxdLoad.h's BtxBlend is a thread's job), so the
    // ground is its own colour at once rather than grey
    std::vector<uint8> chunk;
    const int32 preview = gTexturePreviews.FindFile(firstName.c_str());
    if (preview == -1 || !ReadBtx(gTexturePreviews, preview, chunk))
        BtxPlainColour(ARCHIVE_TEXTURE_PLAIN_GREY, chunk);
    RwTexture *pTexture = TextureFromChunk(chunk);
    if (pTexture == NULL)
    {
        static int32 numFailed;
        if (numFailed++ < 25)
            fprintf(stderr, "btx: the graphics card didn't take the stand-in of the terrain blend %s\n", name.c_str());
        return NULL;
    }
    RwTextureSetName(pTexture, name.substr(0, rwTEXTUREBASENAMELENGTH - 1).c_str());

    ArchiveTexture *pArchiveTexture = new ArchiveTexture;
    pArchiveTexture->file = -1;
    pArchiveTexture->name = name;
    pArchiveTexture->pTexture = pTexture;
    pArchiveTexture->bytes = 0;
    pArchiveTexture->lastAsked = ++gAskedCount;
    pArchiveTexture->bWaiting = true;
    pArchiveTexture->bBlend = true;
    for (int32 i = 0; i < 5; i++)
        pArchiveTexture->blendNames[i] = pNames[i] ? LowerCaseName(pNames[i]) : std::string();
    gArchiveTextures[name] = pArchiveTexture;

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
                    fprintf(stderr, "btx: the texture %s unpacked first\n", ArchiveTextureName(pFor));
                else if (numSwapped % 200 == 0)
                    fprintf(stderr, "btx: %d textures unpacked so far\n", numSwapped);
                GiveTexturePicture(pFor->pTexture, pNew);
                pFor->bytes = (uint32)pPicture->chunk.size();
                gArchiveTextureMemory += pFor->bytes;
                bytes += pFor->bytes;
            }
            else
                fprintf(stderr, "btx: the graphics card didn't take the texture %s\n", ArchiveTextureName(pFor));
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
