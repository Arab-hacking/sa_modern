/* Partial: declarations are added as decompiled units need them. */
#pragma once

#include <rwcore.h>
#include <rpworld.h>
#include <rpmatfx.h>
#include "matfx.h"

/* The material plugin's data, which the SDK headers don't declare. Android's effectPipes.h and effectPipesMBR.h, with
   sizes this build's RpMatFXMaterialGetEffects proves: it reads the flags at 0x30, after two 0x18-byte passes */
typedef struct rpMatFXMaterialData rpMatFXMaterialData;

enum MatFXPass
{
    rpSECONDPASS,
    rpTHIRDPASS,
    rpMAXPASS
};

typedef struct MatFXBumpMapData MatFXBumpMapData;

typedef struct MatFXEnvMapData MatFXEnvMapData;

struct MatFXEnvMapData
{
    RwFrame *frame;
    RwTexture *texture;
    RwReal coef;
    RwBool useFrameBufferAlpha;
};

typedef struct MatFXUVAnimData MatFXUVAnimData;

struct MatFXUVAnimData
{
    RwMatrix *baseTransform;
    RwMatrix *dualTransform;
};

typedef struct MatFXDualData MatFXDualData;

/* the platform's pipelines, with the bump map and dual pass data (Android's mbr/effectPipesMBR.h) */
#include "d3d9/effectPipesD3D9.h"

typedef union MatFXEffectUnion MatFXEffectUnion;

union MatFXEffectUnion
{
    MatFXBumpMapData bumpMap;
    MatFXEnvMapData envMap;
    MatFXDualData dual;
    MatFXUVAnimData uvAnim;
};

typedef struct MatFXEffectData MatFXEffectData;

struct MatFXEffectData
{
    MatFXEffectUnion data;
    RpMatFXMaterialFlags flag;
};

/* Materials of another game's exporter (mesh/'s .mod models, Directory.h's CBpcFolder), not the SDK's: effects 7 to 10,
   beyond rpMATFXEFFECTDUALUVTRANSFORM. 10 is a "generic" material: nine lists of named values, one after the other, whose
   textures and colour stand in for the material's own (its struct says it has no texture, and gives a grey). 7 is an
   emissive texture, 8 a shader description (13 bytes the game doesn't read) and 9 the terrain's: five slots, a float and
   a texture each, red, green, blue, alpha and the mask, which are the only textures such a model has (its own chunk has
   none). rpmatfx.c reads them; a landscape material keeps its flag (rpMATFXEFFECTEXTRALAYERS) for the renderer, which
   branches on it (plugin/matfx/mbr/effectPipesMBR.cpp, plugin/matfx/d3d9/effectPipesD3D9.c) */
#define rpMATFXEFFECTEXTRAFIRST 7
#define rpMATFXEFFECTEXTRAEMISSIVE 7
#define rpMATFXEFFECTEXTRASHADER 8
#define rpMATFXEFFECTEXTRALAYERS 9
#define rpMATFXEFFECTEXTRAGENERIC 10
#define rpMATFXEFFECTEXTRALAST 10

/* Not the SDK's: a BR terrain material's five pictures, in the file's order - the mask's red, green and blue channels'
   layers, the ground's own and the mask itself (rpmatfx.c's ReadExtraLayers), each with the float its slot carried. The
   renderer's blend binds them by slot (RpMatFXMaterialGetLayerTexture, RpMatFXMaterialGetLayerParam); the material's own
   base texture is the fourth of them. */
#define rpMATFXLAYERCOUNT 5

struct rpMatFXMaterialData
{
    MatFXEffectData data[rpMAXPASS];
    RpMatFXMaterialFlags flags;
    RwTexture *layer[rpMATFXLAYERCOUNT];
    RwReal layerParam[rpMATFXLAYERCOUNT];
};

#define MATFXMATERIALGETDATA(_material) ((rpMatFXMaterialData **)(((RwUInt8 *)(_material)) + MatFXMaterialDataOffset))
