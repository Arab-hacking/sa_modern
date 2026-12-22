// TxdLoad.cpp's texture dictionary readers. Android declares these where it calls them; this is their home.
#pragma once

#include <rwcore.h>
#include <vector>

#include "../Core/dma.h"

RwTexDictionary *RwTexDictionaryGtaStreamRead(RwStream *pStream);
RwTexDictionary *RwTexDictionaryGtaStreamRead1(RwStream *pStream);
RwTexDictionary *RwTexDictionaryGtaStreamRead2(RwStream *pStream, RwTexDictionary *texDict);
RwTexture *RwTextureGtaStreamRead(RwStream *stream);

// BTX textures, not PC's (TxdLoad.cpp's end). A BTX file as the native texture chunk RwTextureGtaStreamRead reads; false
// and why if it can't be used. Any thread may call it
bool BtxDecode(const uint8 *pFile, uint32 size, std::vector<uint8> &chunk, const char *&pWhy);
// a 1 x 1 texture's chunk, in a grey
void BtxPlainColour(uint8 grey, std::vector<uint8> &chunk);
