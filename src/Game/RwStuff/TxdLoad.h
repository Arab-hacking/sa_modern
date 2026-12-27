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
// one of a terrain material's layers as the blend takes it: the file and its size, pFile NULL where the material has no
// such layer (its weight goes to the first layer, so the ground keeps its picture)
struct BtxLayer
{
    const uint8 *pFile;
    uint32 size;
};
// A terrain material's picture as the Android build's terrain shader makes it: the mask weighs the four layers, each by
// the channel of its own letter (landscapeMapR by red, G by green, B by blue, A by alpha), the sum of the weights
// divides the result, and a mask with no weight at a texel is the first layer there alone. A layer covers the cell eight
// times over and the mask once (the shader's uv * 8 for the four, uv for the mask): once across a cell of tens of metres
// a texel of a 512 layer is 10-15 cm of ground, which is the mush the ground was drawn with before. The chunk is the one BtxDecode makes (DXT, or 888 for a small picture), so every renderer draws it
// as it draws any other texture. Any thread may call it
bool BtxBlend(const BtxLayer layers[4], const BtxLayer &mask, std::vector<uint8> &chunk, std::string &pWhy);
// the colours along a BTX file's four edges, each from left to right or from top to bottom (Radar.cpp's tiles)
#define BTX_EDGE_SAMPLES 32
struct BtxEdges
{
    uint8 top[BTX_EDGE_SAMPLES][3], bottom[BTX_EDGE_SAMPLES][3], left[BTX_EDGE_SAMPLES][3], right[BTX_EDGE_SAMPLES][3];
};
bool BtxReadEdges(const uint8 *pFile, uint32 size, BtxEdges &edges);
// a 1 x 1 texture's chunk, in a grey
void BtxPlainColour(uint8 grey, std::vector<uint8> &chunk);
