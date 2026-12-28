// A landscape material's four layers and the mask that weighs them (MatFX effect 9, read in plugin/matfx/rpmatfx.c): the
// mask's channels say how much of each layer's texture shows where, and the renderer mixes them. This is that
// arithmetic without the GL, so tests pin the numbers and the shader the renderer runs (TerrainLayerFragmentSource)
// is written from the same formulas, line for line.
#pragma once

#include "../Core/dma.h"

// How the four layers mix where the mask's weights are these (the viewer's four, its `--land-blend` and `;` / `'`)
enum TerrainLayerBlendMode
{
    // The four by their weights, divided by their sum. Honest to the weights, but the base layer is lost wherever the
    // mask is nearly black (a landscape mask averages 5 of 255), and its noise is blown up into whole layers
    TERRAIN_LAYER_BLEND_AVERAGE = 0,
    // One over another, red at the bottom and the base (alpha) on top
    TERRAIN_LAYER_BLEND_STACK = 1,
    // The base layer alpha, then blue, green and red over it: what the data reads as, a black mask leaving the base
    TERRAIN_LAYER_BLEND_BASE = 2,
    // The weights inverted, 0 meaning the layer shows and 255 that it doesn't
    TERRAIN_LAYER_BLEND_INVERTED = 3,
    // What a landscape material starts as: the game's own look, the base then B, G and R
    TERRAIN_LAYER_BLEND_DEFAULT = TERRAIN_LAYER_BLEND_BASE
};

// The mask's four channels as weights, 0 to 1, in the layers' own order: red, green, blue, alpha
struct TerrainLayerWeights
{
    float red, green, blue, alpha;
};

// A mask texel's weights. A .btx without an alpha channel (its BTX_HAS_ALPHA clear, TxdLoad.cpp) gives no alpha
// weight at all: its fourth byte is opaque filler there, not "all of the base layer", and the base shows through
// wherever the other three are black
void TerrainLayerWeightsFromTexel(uint8 red, uint8 green, uint8 blue, uint8 alpha, bool bHasAlpha,
                                  TerrainLayerWeights &weights);

// The colour four layer colours make where the mask gives these weights. The layers come red, green, blue and alpha,
// the order the material's slots are read in; a layer's colour is used as it is, so the vertex colour (the baked
// light) is applied to the result, as for any other material
void TerrainLayerBlend(const float layers[4][3], const TerrainLayerWeights &weights, TerrainLayerBlendMode mode,
                       float out[3]);

// The fragment shader a landscape material is drawn with, in RWMBR's own dialect: GLSL ES 1.00, with the builder's
// varyings (Out_Tex0 is the cell's UV, Out_Color the vertex colour) and Diffuse for the base layer's sampler. The
// renderer appends it after its prelude (RQES2ShaderBuilder.cpp), and binds TerrainLayerR/G/B, TerrainMask,
// TerrainBlendMode, TerrainMaskAlpha and TerrainTile for it
const char *TerrainLayerFragmentSource();
