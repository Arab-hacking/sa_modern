// Partial: declarations are added as decompiled units need them.
#pragma once

#include <rwcore.h>

#include "../Core/dma.h"
#include "../Templates/Pool.h"

// 0xc bytes here (CPlayerSkin::GetSkinTexture): Android's has its database name and keepCPU after these
typedef struct
{
    RwTexDictionary *pTxd;
    int32 refCount;  // int16s on PC
    int32 parentId;
    uint32 m_hashKey;
} TxdDef;

// the texture dictionary slots (RESOURCE_ID_COL - RESOURCE_ID_TXD); Android's name, which its text marks as its own
// and not confirmed
// PC has 5000
#define TXDSTORE_SIZE 20000
// the "*" slots Initialise adds for GetSpecialTxdSlot. Real name unknown: Android has the literal
#define NUM_TXD_SPECIAL_SLOTS 4  // real name unknown

struct BtxEdges;  // TxdLoad.h

class CTxdStore
{
private:
    static CPool<TxdDef, TxdDef> *ms_pTxdPool;
public:
    static RwTexDictionary *ms_pStoredTxd;
private:
    static int32 ms_lastSlotFound;

public:
    static void Initialise();
    static void Shutdown();
    static void GameShutdown();
    static bool PluginAttach();
    static int32 AddTxdSlot(const char *pName);
    static void RemoveTxdSlot(int32 index);
    static bool IsValidSlot(int32 index) { return ms_pTxdPool->GetSlot(index) != NULL; }
    static RwTexDictionary *GetTxd(int32 index) { return ms_pTxdPool->GetSlot(index)->pTxd; }
    static void SetParentTxdSlot(int32 index, int32 parent) { ms_pTxdPool->GetSlot(index)->parentId = parent; }
    static int32 GetParentTxdSlot(int32 index) { return ms_pTxdPool->GetSlot(index)->parentId; }
    static int32 FindTxdSlot(const char *pName);
    static int32 FindTxdSlotFromHashKey(const int32 hashKey);
    static void Create(int32 index);
    static bool LoadTxd(int32 index, const char *pFilename);
    static bool LoadTxd(int32 index, RwStream *pStream);
    static bool StartLoadTxd(int32 index, RwStream *pStream);
    static bool FinishLoadTxd(int32 index, RwStream *pStream);
    static void RemoveTxd(int32 index);
    static void SetCurrentTxd(int32 index);
    static void PushCurrentTxd();
    static void PopCurrentTxd();
    static void AddRef(int32 index);
    static void RemoveRef(int32 index);
    static void RemoveRefWithoutDelete(int32 index);
    static int32 GetNumRefs(int32 index);
    static int32 GetSpecialTxdSlot(int32 index);
    static RwTexture *TxdStoreFindCB(const char *pTexname);
    // ours (#5711, #5712): a given-up TXD's stand-in (MissingAssets.h)
    static void CreateStandIn(int32 index);

    // not PC's: a TXD no image has (CStreaming::RequestModel), whose textures are in textures/'s archives
    static void CreateEmpty(int32 index);
    static void LinkParent(int32 index);  // to a parent that came after CreateEmpty

    // BTX textures from textures/*.bpc (TxdStore.cpp's end). Not PC's
    static bool HasTextureArchives();
    // the archives' texture of that name, or NULL. A texture asked for the first time is made at once with its small
    // preview (or grey), and gets its picture when a thread has unpacked it (UpdateArchiveTextures)
    static RwTexture *FindArchiveTexture(const char *pTexname);
    // A terrain material's picture: its four landscape layers as pLayerA..pLayerR (any of the three inner ones NULL
    // where the material has none), blended by pMask the way the Android build's ground shader does - each layer by the
    // mask's channel of its own letter (A by alpha, B by blue, G by green, R by red). Made by the same threads that unpack the textures, so the material gets a
    // grey (or the first layer's preview) at once and the picture when it's ready; shared by every material with these
    // five textures, and let go by RemoveUnusedArchiveTextures like any other
    static RwTexture *FindTerrainBlendTexture(const char *pLayerA, const char *pLayerB, const char *pLayerG,
                                              const char *pLayerR, const char *pMask);
    static bool IsArchiveTexture(const char *pTexname);  // it's in the archives, whether it's loaded or not
    // the colours along its picture's edges (TxdLoad.h). False if the archives don't have it or it can't be read
    static bool GetArchiveTextureEdges(const char *pTexname, BtxEdges &edges);
    // each frame, and between the files of a long load: gives the unpacked textures their pictures
    static void UpdateArchiveTextures();
    // lets go of textures no model uses, the least recently asked for first, until all of them take at most maxBytes
    static void RemoveUnusedArchiveTextures(uint32 maxBytes);
    static uint32 GetArchiveTextureMemory();
    // ends the threads and destroys the textures, while RenderWare is still there (CGame::ShutdownRenderWare)
    static void ShutdownArchiveTextures();
    // while a model from mesh/ loads: its textures are the archives' before its TXD's, as in the game it comes from
    static bool ms_bArchiveTexturesFirst;

private:
    static void SetTxdParent(RwTexDictionary *pTxd, RwTexDictionary *pParent);
    static RwTexDictionary *GetTxdParent(RwTexDictionary *pTxd);
    static void SetupTxdParent(int32 index);
    static RwTexture *FindTextureInTxds(const char *pTexname);
};
