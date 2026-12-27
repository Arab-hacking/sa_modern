// TxdLoad.cpp's texture dictionary readers. Android declares these where it calls them; this is their home.
#pragma once

#include <rwcore.h>
#include <string>
#include <vector>

#include "../Core/dma.h"

RwTexDictionary *RwTexDictionaryGtaStreamRead(RwStream *pStream);
RwTexDictionary *RwTexDictionaryGtaStreamRead1(RwStream *pStream);
RwTexDictionary *RwTexDictionaryGtaStreamRead2(RwStream *pStream, RwTexDictionary *texDict);
RwTexture *RwTextureGtaStreamRead(RwStream *stream);

// BTX textures, not PC's (TxdLoad.cpp's end). A BTX file as the native texture chunk RwTextureGtaStreamRead reads; false
// and why if it can't be used. Any thread may call it
bool BtxDecode(const uint8 *pFile, uint32 size, std::vector<uint8> &chunk, std::string &pWhy);
// the colours along a BTX file's four edges, each from left to right or from top to bottom (Radar.cpp's tiles)
#define BTX_EDGE_SAMPLES 32
struct BtxEdges
{
    uint8 top[BTX_EDGE_SAMPLES][3], bottom[BTX_EDGE_SAMPLES][3], left[BTX_EDGE_SAMPLES][3], right[BTX_EDGE_SAMPLES][3];
};
bool BtxReadEdges(const uint8 *pFile, uint32 size, BtxEdges &edges);
// a 1 x 1 texture's chunk, in a grey
void BtxPlainColour(uint8 grey, std::vector<uint8> &chunk);
// A terrain material's texture, not PC's: names[0..3] are its layers (landscapeMapA, B, G, R: the mask's red, green,
// blue and alpha weights) and names[4] its mask (landscapeMask), each NULL if the material has none. The layers are
// blended by the mask into a 512 x 512 chunk, read from textures/'s archives. False if none of the layers can be read
bool BtxTerrainSplatChunk(const char *const names[5], std::vector<uint8> &chunk);
