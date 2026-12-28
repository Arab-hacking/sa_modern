#include "effectPipes.h"
#include "d3d9/effectPipesD3D9.h"

/* The numbers left in this file: the free list's block size and the 32-bit images the mask is blended in (#4452) */

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/plugin/matfx/rpmatfx.c#1 $";

/* The rest of rpmatfx.c is still in asm (#382) */

static RwInt32 _rpMatFXMaterialDataFreeListBlockSize = 128; /* a free list's default block size */
static RwInt32 _rpMatFXMaterialDataFreeListPreallocBlocks = 1;

void RpMatFXMaterialDataSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rpMatFXMaterialDataFreeListBlockSize = blockSize;
    _rpMatFXMaterialDataFreeListPreallocBlocks = numBlocksToPrealloc;
}

RwStream *_rpMatFXStreamWriteTexture(RwStream *stream, const RwTexture *texture)
{
    RwBool present;

    present = (texture != NULL);

    if (!RwStreamWriteInt32(stream, &present, sizeof(RwBool)))
        return NULL;

    if (present)
    {
        if (!RwTextureStreamWrite(texture, stream))
            return NULL;
    }

    return stream;
}

RwStream *_rpMatFXStreamReadTexture(RwStream *stream, RwTexture **texture)
{
    RwBool present;

    if (!RwStreamReadInt32(stream, &present, sizeof(RwBool)))
        return NULL;

    if (present)
    {
        RwError err;

        if (!RwStreamFindChunk(stream, rwID_TEXTURE, NULL, NULL))
            return NULL;

        RwErrorGet(&err);

        *texture = RwTextureStreamRead(stream);

        /* a texture that isn't found (or whose mask couldn't be read) isn't an error: the effect goes on without it */
        if (*texture == NULL)
        {
            RwErrorGet(&err);

            if (err.errorCode != E_RW_NOERROR && err.errorCode != E_RW_READTEXMASK)
            {
                RwErrorSet(&err);
                return NULL;
            }
        }
    }
    else
    {
        *texture = NULL;
    }

    return stream;
}

RwUInt32 _rpMatFXStreamSizeTexture(const RwTexture *texture)
{
    RwUInt32 size;

    size = sizeof(RwBool);

    if (texture)
        size += rwCHUNKHEADERSIZE + RwTextureStreamGetSize(texture);

    return size;
}

static void GenBumpedTextureName(RwChar *bumpedTexName, const RwTexture *baseTexture, const RwTexture *maskTexture)
{
    RwInt32 i, j;
    const RwChar *oldName[2];
    RwChar *newPtr;

    /* PC sets these up before the names, and leaves the clearing to its caller's newName (Android memsets
     * bumpedTexName here): the SDK's rpmatfx.obj clears newName with one zeroed byte and 31 more */
    i = 0;
    newPtr = bumpedTexName;

    if (baseTexture)
    {
        oldName[0] = baseTexture->name;
        oldName[1] = maskTexture->name;
    }
    else
    {
        oldName[1] = maskTexture->name;
        oldName[0] = oldName[1];
    }

    /* the bumped texture's name interleaves the two names' characters */
    while (i < rwTEXTUREBASENAMELENGTH - 2)
    {
        if (!*oldName[0] && !*oldName[1])
            break;

        for (j = 0; j < 2; j++)
        {
            if (*oldName[j])
            {
                *newPtr++ = *oldName[j]++;
                i++;
            }
        }
    }

    *newPtr = '\0';
}

RwTexture *_rpMatFXTextureMaskCreate(const RwTexture *baseTexture, const RwTexture *maskTexture)
{
    RwRaster *baseRaster;
    RwRaster *maskRaster;
    RwRaster *newRaster;
    RwInt32 maskX, maskY;
    RwInt32 baseX, baseY;
    RwImage *maskImage;
    RwImage *baseImage;
    RwTexture *result;
    RwTextureFilterMode filterMode;
    RwTextureAddressMode addrsMode;

    baseRaster = NULL;

    maskRaster = RwTextureGetRaster(maskTexture);
    maskX = RwRasterGetWidth(maskRaster);
    maskY = RwRasterGetHeight(maskRaster);

    maskImage = RwImageCreate(maskX, maskY, 32);
    RwImageAllocatePixels(maskImage);
    RwImageSetFromRaster(maskImage, maskRaster);

    if (baseTexture)
    {
        baseRaster = RwTextureGetRaster(baseTexture);
        baseX = RwRasterGetWidth(baseRaster);
        baseY = RwRasterGetHeight(baseRaster);

        baseImage = RwImageCreate(baseX, baseY, 32);
        RwImageAllocatePixels(baseImage);
        RwImageSetFromRaster(baseImage, baseRaster);
    }
    else
    {
        /* no base texture: the mask is applied to opaque white */
        RwInt32 y, x;

        baseX = RwRasterGetWidth(maskRaster);
        baseY = RwRasterGetHeight(maskRaster);

        baseImage = RwImageCreate(baseX, baseY, 32);
        RwImageAllocatePixels(baseImage);

        for (y = 0; y < baseY; y++)
        {
            for (x = 0; x < baseX; x++)
                ((RwUInt32 *)(baseImage->cpPixels + y * baseImage->stride))[x] = 0xFFFFFFFF;
        }
    }

    if (baseX != maskX || baseY != maskY)
    {
        RwImage *resampleImage;

        resampleImage = RwImageCreate(baseX, baseY, 32);
        RwImageAllocatePixels(resampleImage);
        RwImageResample(resampleImage, maskImage);
        RwImageDestroy(maskImage);
        maskImage = resampleImage;
    }

    RwImageMakeMask(maskImage);
    RwImageApplyMask(baseImage, maskImage);

    {
        RwInt32 rasterWidth, rasterHeight;
        RwInt32 rasterDepth, rasterFlags, rasterBaseFlags;

        RwImageFindRasterFormat(baseImage, rwRASTERTYPETEXTURE, &rasterWidth, &rasterHeight, &rasterDepth,
                                &rasterFlags);

        if (baseTexture)
            rasterBaseFlags = RwRasterGetFormat(baseRaster);
        else
            rasterBaseFlags = RwRasterGetFormat(maskRaster);

        if (rasterBaseFlags & rwRASTERFORMATMIPMAP)
        {
            rasterFlags |= rwRASTERFORMATMIPMAP | rwRASTERFORMATAUTOMIPMAP;
        }

        newRaster = RwRasterCreate(rasterWidth, rasterHeight, rasterDepth, rasterFlags);
        RwRasterSetFromImage(newRaster, baseImage);
    }

    result = RwTextureCreate(newRaster);

    if (baseTexture)
    {
        filterMode = RwTextureGetFilterMode(baseTexture);
        addrsMode = RwTextureGetAddressing(baseTexture);
    }
    else
    {
        filterMode = RwTextureGetFilterMode(maskTexture);
        addrsMode = RwTextureGetAddressing(maskTexture);
    }

    RwTextureSetAddressing(result, addrsMode);
    RwTextureSetFilterMode(result, filterMode);

    RwImageDestroy(baseImage);
    RwImageDestroy(maskImage);

    {
        RwChar newName[rwTEXTUREBASENAMELENGTH] = { 0 };

        GenBumpedTextureName(newName, baseTexture, maskTexture);
        RwTextureSetName(result, newName);
    }

    return result;
}

/* From here on: #382 */

#include <string.h>

#include <rpcriter.h>

typedef struct MatFXWorldSectorData MatFXWorldSectorData;

struct MatFXWorldSectorData
{
    RwBool enabled;
};

typedef struct MatFXAtomicData MatFXAtomicData;

struct MatFXAtomicData
{
    RwBool enabled;
};

#define MATFXMATERIALGETCONSTDATA(_material) \
    ((const rpMatFXMaterialData *const *)(((const RwUInt8 *)(_material)) + MatFXMaterialDataOffset))
#define MATFXATOMICGETDATA(_atomic) ((MatFXAtomicData *)(((RwUInt8 *)(_atomic)) + MatFXAtomicDataOffset))
#define MATFXATOMICGETCONSTDATA(_atomic) \
    ((const MatFXAtomicData *)(((const RwUInt8 *)(_atomic)) + MatFXAtomicDataOffset))
#define MATFXWORLDSECTORGETDATA(_sector) ((MatFXWorldSectorData *)(((RwUInt8 *)(_sector)) + MatFXWorldSectorDataOffset))
#define MATFXWORLDSECTORGETCONSTDATA(_sector) \
    ((const MatFXWorldSectorData *)(((const RwUInt8 *)(_sector)) + MatFXWorldSectorDataOffset))

static RwFreeList _rpMatFXMaterialDataFreeList;

RwInt32 MatFXMaterialDataOffset = 0;
/* set to 0: the original has it in the file's .bss between the two offsets (c9ab78), not with the commons, which
   VC6 gives only to a definition with an initialiser */
RwMatFXInfo MatFXInfo = {{0, 0}, NULL};

static RwInt32 MatFXAtomicDataOffset = 0;
static RwInt32 MatFXWorldSectorDataOffset = 0;

static void *MatFXOpen(void *instance, RwInt32 offset, RwInt32 size);
static void *MatFXClose(void *instance, RwInt32 offset, RwInt32 size);
static void *MatFXMaterialConstructor(void *object, RwInt32 offset, RwInt32 size);
static void *MatFXMaterialDestructor(void *object, RwInt32 offset, RwInt32 size);
static void *MatFXMaterialCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size);
static RwStream *MatFXMaterialStreamRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                                         RwInt32 sizeInObject);
static RwStream *MatFXMaterialStreamWrite(RwStream *stream, RwInt32 binaryLength, const void *object,
                                          RwInt32 offsetInObject, RwInt32 sizeInObject);
static RwInt32 MatFXMaterialStreamGetSize(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);
static void *MatFXAtomicConstructor(void *object, RwInt32 offset, RwInt32 size);
static void *MatFXAtomicDestructor(void *object, RwInt32 offset, RwInt32 size);
static void *MatFXAtomicCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size);
static RwStream *MatFXAtomicStreamRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                                       RwInt32 sizeInObject);
static RwStream *MatFXAtomicStreamWrite(RwStream *stream, RwInt32 binaryLength, const void *object,
                                        RwInt32 offsetInObject, RwInt32 sizeInObject);
static RwInt32 MatFXAtomicStreamGetSize(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);
static void *MatFXWorldSectorConstructor(void *object, RwInt32 offset, RwInt32 size);
static void *MatFXWorldSectorDestructor(void *object, RwInt32 offset, RwInt32 size);
static void *MatFXWorldSectorCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size);
static RwStream *MatFXWorldSectorStreamRead(RwStream *stream, RwInt32 binaryLength, void *object,
                                            RwInt32 offsetInObject, RwInt32 sizeInObject);
static RwStream *MatFXWorldSectorStreamWrite(RwStream *stream, RwInt32 binaryLength, const void *object,
                                             RwInt32 offsetInObject, RwInt32 sizeInObject);
static RwInt32 MatFXWorldSectorStreamGetSize(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);

RwBool RpMatFXPluginAttach(void)
{
    RwInt32 offset;

    offset = RwEngineRegisterPlugin(0, rwID_MATERIALEFFECTSPLUGIN, MatFXOpen, MatFXClose);
    if (offset < 0)
        return FALSE;

    MatFXMaterialDataOffset =
        RpMaterialRegisterPlugin(sizeof(rpMatFXMaterialData *), rwID_MATERIALEFFECTSPLUGIN, MatFXMaterialConstructor,
                                 MatFXMaterialDestructor, MatFXMaterialCopy);
    if (MatFXMaterialDataOffset < 0)
        return FALSE;

    offset = RpMaterialRegisterPluginStream(rwID_MATERIALEFFECTSPLUGIN, MatFXMaterialStreamRead,
                                            MatFXMaterialStreamWrite, MatFXMaterialStreamGetSize);
    if (offset < 0)
        return FALSE;

    MatFXAtomicDataOffset = RpAtomicRegisterPlugin(sizeof(MatFXAtomicData), rwID_MATERIALEFFECTSPLUGIN,
                                                   MatFXAtomicConstructor, MatFXAtomicDestructor, MatFXAtomicCopy);
    if (MatFXAtomicDataOffset < 0)
        return FALSE;

    offset = RpAtomicRegisterPluginStream(rwID_MATERIALEFFECTSPLUGIN, MatFXAtomicStreamRead, MatFXAtomicStreamWrite,
                                          MatFXAtomicStreamGetSize);
    if (offset < 0)
        return FALSE;

    MatFXWorldSectorDataOffset =
        RpWorldSectorRegisterPlugin(sizeof(MatFXWorldSectorData), rwID_MATERIALEFFECTSPLUGIN,
                                    MatFXWorldSectorConstructor, MatFXWorldSectorDestructor, MatFXWorldSectorCopy);
    if (MatFXWorldSectorDataOffset < 0)
        return FALSE;

    offset = RpWorldSectorRegisterPluginStream(rwID_MATERIALEFFECTSPLUGIN, MatFXWorldSectorStreamRead,
                                               MatFXWorldSectorStreamWrite, MatFXWorldSectorStreamGetSize);
    if (offset < 0)
        return FALSE;

    return TRUE;
}

static void *MatFXClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (--MatFXInfo.Module.numInstances == 0)
        _rpMatFXPipelinesDestroy();

    if (MatFXInfo.MaterialData)
    {
        RwFreeListDestroy(MatFXInfo.MaterialData);
        MatFXInfo.MaterialData = NULL;
    }

    return instance;
}

static void *MatFXOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    if (MatFXInfo.Module.numInstances == 0)
    {
        MatFXInfo.MaterialData = RwFreeListCreateAndPreallocateSpace(
            sizeof(rpMatFXMaterialData), _rpMatFXMaterialDataFreeListBlockSize, sizeof(RwUInt32),
            _rpMatFXMaterialDataFreeListPreallocBlocks, &_rpMatFXMaterialDataFreeList,
            rwMEMHINTDUR_GLOBAL | rwID_MATERIALEFFECTSPLUGIN);
        if (MatFXInfo.MaterialData == NULL)
            return NULL;

        if (!_rpMatFXPipelinesCreate())
            return NULL;
    }

    MatFXInfo.Module.numInstances++;

    return instance;
}

static void *MatFXMaterialConstructor(void *object, RwInt32 offset, RwInt32 size)
{
    *MATFXMATERIALGETDATA(object) = NULL;

    return object;
}

static rpMatFXMaterialData *MatFXMaterialDataClean(rpMatFXMaterialData *materialData);

static void *MatFXMaterialDestructor(void *object, RwInt32 offset, RwInt32 size)
{
    rpMatFXMaterialData *materialData;

    materialData = *MATFXMATERIALGETDATA(object);

    if (materialData)
    {
        MatFXMaterialDataClean(materialData);
        RwFreeListFree(MatFXInfo.MaterialData, materialData);
        *MATFXMATERIALGETDATA(object) = NULL;
    }

    return object;
}

static rpMatFXMaterialData *MatFXMaterialDataClean(rpMatFXMaterialData *materialData)
{
    RwUInt8 pass;

    for (pass = rpSECONDPASS; pass < rpMAXPASS; pass++)
    {
        switch (materialData->data[pass].flag)
        {
        case rpMATFXEFFECTNULL:
            break;
        case rpMATFXEFFECTBUMPMAP:
        {
            MatFXBumpMapData *bumpMapData = &materialData->data[pass].data.bumpMap;

            if (bumpMapData->texture)
                RwTextureDestroy(bumpMapData->texture);

            if (bumpMapData->bumpTexture)
                RwTextureDestroy(bumpMapData->bumpTexture);
        }
        break;
        case rpMATFXEFFECTENVMAP:
        {
            MatFXEnvMapData *envMapData = &materialData->data[pass].data.envMap;

            if (envMapData->texture)
                RwTextureDestroy(envMapData->texture);
        }
        break;
        case rpMATFXEFFECTDUAL:
        {
            MatFXDualData *dualData = &materialData->data[pass].data.dual;

            if (dualData->texture)
                RwTextureDestroy(dualData->texture);
        }
        break;
        case rpMATFXEFFECTUVTRANSFORM:
        {
            MatFXUVAnimData *uvAnimData = &materialData->data[pass].data.uvAnim;

            uvAnimData->baseTransform = NULL;
            uvAnimData->dualTransform = NULL;
        }
        break;
        default:
            break;
        }
    }

    /* Not the SDK's: the terrain's five layer pictures, which only the renderer's blend uses (ReadExtraLayers). The
       checker in a missing slot is never one of them, so a plain destroy is right; the memset below would lose them */
    {
        RwUInt32 slot;

        for (slot = 0; slot < rpMATFXLAYERCOUNT; slot++)
        {
            if (materialData->layer[slot])
                RwTextureDestroy(materialData->layer[slot]);
        }
    }

    memset(materialData, 0, sizeof(rpMatFXMaterialData));

    /* Android's returns NULL */
    return materialData;
}

static rpMatFXMaterialData *MatFXMaterialGetData(RpMaterial *material)
{
    rpMatFXMaterialData *materialData;

    materialData = *MATFXMATERIALGETDATA(material);

    if (materialData == NULL)
    {
        materialData = (rpMatFXMaterialData *)RwFreeListAlloc(MatFXInfo.MaterialData,
                                                              rwMEMHINTDUR_EVENT | rwID_MATERIALEFFECTSPLUGIN);
        if (materialData == NULL)
            return NULL;

        memset(materialData, 0, sizeof(rpMatFXMaterialData));
        *MATFXMATERIALGETDATA(material) = materialData;
    }

    return materialData;
}

/* Matches against rpmatfx.lib's rpmatfx.obj (the game's bytes) with the inline forms MatFXMaterialStreamRead's comment
   gives (rw2, sdk, rwsdk2; the helpers' braces are libGTASA's rows', see there) and RpMatFXMaterialGetUVTransformMatrices'
   pointer tests written `NULL != baseTransform`: VC6 keeps those tests of the caller's &baseTransform/&dualTransform
   after inlining (`lea edx, [esp+34h]; test edx, edx`), which leaves both locals in slots of their own, where
   `if (baseTransform)` folds them away and changes the frame and srcMaterial's register (rwline2). Not in
   #ifdef NONMATCHING: RpMatFXPluginAttach registers it. */
static void *MatFXMaterialCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size)
{
    const RpMaterial *srcMaterial;
    const rpMatFXMaterialData *srcMaterialData;
    RpMaterial *dstMaterial;
    rpMatFXMaterialData *dstMaterialData;
    RpMaterial *ret;
    RwUInt8 pass;

    srcMaterial = (const RpMaterial *)srcObject;
    srcMaterialData = *MATFXMATERIALGETCONSTDATA(srcMaterial);

    if (srcMaterialData == NULL)
        return NULL;

    dstMaterial = (RpMaterial *)dstObject;
    dstMaterialData = MatFXMaterialGetData(dstMaterial);

    if (dstMaterialData == NULL)
        return NULL;

    ret = RpMatFXMaterialSetEffects(dstMaterial, srcMaterialData->flags);

    /* Not the SDK's: a cloned terrain material keeps its layers (the loop below is the effects' own textures) */
    {
        RwUInt32 slot;

        for (slot = 0; slot < rpMATFXLAYERCOUNT; slot++)
        {
            dstMaterialData->layer[slot] = srcMaterialData->layer[slot];

            if (dstMaterialData->layer[slot])
                RwTextureAddRef(dstMaterialData->layer[slot]);
        }
    }

    for (pass = rpSECONDPASS; pass < rpMAXPASS; pass++)
    {
        RpMatFXMaterialFlags effect;

        effect = srcMaterialData->data[pass].flag;

        switch (effect)
        {
        case rpMATFXEFFECTNULL:
            break;
        case rpMATFXEFFECTBUMPMAP:
        {
            const MatFXBumpMapData *srcBumpMapData;
            MatFXBumpMapData *dstBumpMapData;
            RwFrame *frame;
            RwReal coef;

            frame = RpMatFXMaterialGetBumpMapFrame(srcMaterial);
            coef = RpMatFXMaterialGetBumpMapCoefficient(srcMaterial);

            RpMatFXMaterialSetBumpMapFrame(dstMaterial, frame);
            RpMatFXMaterialSetBumpMapCoefficient(dstMaterial, coef);

            srcBumpMapData = &srcMaterialData->data[pass].data.bumpMap;
            dstBumpMapData = &dstMaterialData->data[pass].data.bumpMap;

            dstBumpMapData->texture = srcBumpMapData->texture;
            dstBumpMapData->bumpTexture = srcBumpMapData->bumpTexture;

            if (dstBumpMapData->texture)
                RwTextureAddRef(dstBumpMapData->texture);

            if (dstBumpMapData->bumpTexture)
                RwTextureAddRef(dstBumpMapData->bumpTexture);
        }
        break;
        case rpMATFXEFFECTENVMAP:
        {
            RwTexture *texture;
            RwFrame *frame;
            RwReal coef;
            RwBool useFrameBufferAlpha;

            texture = RpMatFXMaterialGetEnvMapTexture(srcMaterial);
            frame = RpMatFXMaterialGetEnvMapFrame(srcMaterial);
            coef = RpMatFXMaterialGetEnvMapCoefficient(srcMaterial);
            useFrameBufferAlpha = RpMatFXMaterialGetEnvMapFrameBufferAlpha(srcMaterial);

            if (texture)
                RpMatFXMaterialSetEnvMapTexture(dstMaterial, texture);

            RpMatFXMaterialSetEnvMapFrame(dstMaterial, frame);
            RpMatFXMaterialSetEnvMapFrameBufferAlpha(dstMaterial, useFrameBufferAlpha);
            RpMatFXMaterialSetEnvMapCoefficient(dstMaterial, coef);
        }
        break;
        case rpMATFXEFFECTDUAL:
        {
            RwTexture *texture;
            RwBlendFunction srcBlendMode;
            RwBlendFunction dstBlendMode;

            texture = RpMatFXMaterialGetDualTexture(srcMaterial);
            RpMatFXMaterialGetDualBlendModes(srcMaterial, &srcBlendMode, &dstBlendMode);

            if (texture)
                RpMatFXMaterialSetDualTexture(dstMaterial, texture);

            RpMatFXMaterialSetDualBlendModes(dstMaterial, srcBlendMode, dstBlendMode);
        }
        break;
        case rpMATFXEFFECTUVTRANSFORM:
        {
            RwMatrix *baseTransform;
            RwMatrix *dualTransform;

            RpMatFXMaterialGetUVTransformMatrices(srcMaterial, &baseTransform, &dualTransform);
            RpMatFXMaterialSetUVTransformMatrices(dstMaterial, baseTransform, dualTransform);
        }
        break;
        default:
            break;
        }
    }

    return dstObject;
}

static MatFXEffectUnion *MatFXGetData(RpMaterial *material, RpMatFXMaterialFlags flags)
{
    rpMatFXMaterialData *materialData;
    RwUInt8 pass;

    materialData = *MATFXMATERIALGETDATA(material);

    for (pass = rpSECONDPASS; pass < rpMAXPASS; pass++)
    {
        if (materialData->data[pass].flag == flags)
        {
            return &(materialData->data[pass].data);
        }
    }

    return NULL;
}

static const MatFXEffectUnion *MatFXGetConstData(const RpMaterial *material, RpMatFXMaterialFlags flags)
{
    const rpMatFXMaterialData *materialData;
    RwUInt8 pass;

    materialData = *MATFXMATERIALGETCONSTDATA(material);

    for (pass = rpSECONDPASS; pass < rpMAXPASS; pass++)
    {
        if (materialData->data[pass].flag == flags)
        {
            return &(materialData->data[pass].data);
        }
    }

    return NULL;
}

static RwStream *MatFXMaterialStreamWrite(RwStream *stream, RwInt32 binaryLength, const void *object,
                                          RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    const RpMaterial *material;
    const rpMatFXMaterialData *materialData;
    RwUInt8 pass;
    RwInt32 temp;

    material = (const RpMaterial *)object;
    materialData = *MATFXMATERIALGETCONSTDATA(material);

    temp = materialData->flags;
    if (!RwStreamWriteInt32(stream, &temp, sizeof(RwInt32)))
        return NULL;

    for (pass = rpSECONDPASS; pass < rpMAXPASS; pass++)
    {
        RpMatFXMaterialFlags effect;

        effect = materialData->data[pass].flag;

        if (!RwStreamWriteInt32(stream, (RwInt32 *)&effect, sizeof(RwInt32)))
            return NULL;

        switch (effect)
        {
        case rpMATFXEFFECTBUMPMAP:
        {
            const MatFXBumpMapData *bumpData;
            RwReal coef;

            bumpData = &materialData->data[pass].data.bumpMap;

            coef = -bumpData->coef;
            if (!RwStreamWriteReal(stream, &coef, sizeof(RwReal)))
                return NULL;

            if (!_rpMatFXStreamWriteTexture(stream, bumpData->texture))
                return NULL;

            if (!_rpMatFXStreamWriteTexture(stream, bumpData->bumpTexture))
                return NULL;
        }
        break;
        case rpMATFXEFFECTENVMAP:
        {
            const MatFXEnvMapData *envData;

            envData = &materialData->data[pass].data.envMap;

            if (!RwStreamWriteReal(stream, &envData->coef, sizeof(RwReal)))
                return NULL;

            temp = envData->useFrameBufferAlpha;
            if (!RwStreamWriteInt32(stream, &temp, sizeof(RwInt32)))
                return NULL;

            if (!_rpMatFXStreamWriteTexture(stream, envData->texture))
                return NULL;
        }
        break;
        case rpMATFXEFFECTDUAL:
        {
            const MatFXDualData *dualData;

            dualData = &materialData->data[pass].data.dual;

            temp = dualData->srcBlendMode;
            if (!RwStreamWriteInt32(stream, &temp, sizeof(RwInt32)))
                return NULL;

            temp = dualData->dstBlendMode;
            if (!RwStreamWriteInt32(stream, &temp, sizeof(RwInt32)))
                return NULL;

            if (!_rpMatFXStreamWriteTexture(stream, dualData->texture))
                return NULL;
        }
        break;
        default:
            break;
        }
    }

    return stream;
}

/* Materials of another game's exporter (mesh/'s .mod models, Directory.h's CBpcFolder), not the SDK's: effects 7 to 10,
   beyond rpMATFXEFFECTDUALUVTRANSFORM (their constants are effectPipes.h's, so the renderers' own units see them too). 9
   is the terrain's: five slots, a float and a texture each, red, green, blue, alpha and the mask, which are the only
   textures such a model has (its own chunk has none). Its layers are kept on the material and its flag is
   rpMATFXEFFECTEXTRALAYERS, for the renderer's blend (ReadExtraLayers). */

/* The generic material's lists, by the values each entry has after its name */
#define rpGENERICMATERIALTEXTURELISTS 2
#define rpGENERICMATERIALNAMELENGTH 32

/* A name in a generic material: a length, then so many characters. A longer one than the buffer is cut */
static RwBool ReadGenericName(RwStream *stream, RwChar *name)
{
    RwUInt32 length, kept;

    if (!RwStreamReadInt32(stream, (RwInt32 *)&length, sizeof(length)))
        return FALSE;

    kept = length < rpGENERICMATERIALNAMELENGTH ? length : rpGENERICMATERIALNAMELENGTH - 1;
    memset(name, 0, rpGENERICMATERIALNAMELENGTH);

    if (RwStreamRead(stream, name, kept) != kept)
        return FALSE;

    return length == kept || RwStreamSkip(stream, length - kept) != NULL;
}

/* a texture that isn't found resolves to the missing-assets checker in a stand-in TXD's chain, which is no
   texture for picking a material's base */
static RwBool MatFXIsMissingTexture(RwTexture *texture)
{
    return texture == NULL ||
           (RwTextureGetName(texture) && strcmp(RwTextureGetName(texture), "missing_checker") == 0);
}

/* An effect's own texture becomes the material's base when it has none of its own (or only the checker). The material
   takes its own reference inside RpMaterialSetTexture (world/bamateri.c: texture->refCount++), so the effect's is the
   caller's to release: a second reference here would keep every promoted texture's rasters alive for good */
static void MatFXPromoteTexture(RpMaterial *material, RwTexture *texture)
{
    if (!MatFXIsMissingTexture(texture) && MatFXIsMissingTexture(RpMaterialGetTexture(material)))
    {
        RpMaterialSetTexture(material, texture);
    }
}

static RwBool ReadGenericMaterial(RwStream *stream, RpMaterial *material)
{
    /* the bytes of each list's values, after the texture lists: float, 2, 3 and 4 floats, a matrix, a string (its own
       length), an integer */
    static const RwUInt32 valueSizes[] = {4, 8, 12, 16, 64, 0, 4};
    RwChar name[rpGENERICMATERIALNAMELENGTH];
    RwTexture *diffuse = NULL, *albedo = NULL, *baseColor = NULL;
    RwTexture *diffuse2 = NULL, *albedo2 = NULL, *layer = NULL;
    RwBool ok = TRUE;
    RwRGBA color;
    RwUInt32 list, count;

    color.red = color.green = color.blue = color.alpha = 255;

    for (list = 0; ok && list < rpGENERICMATERIALTEXTURELISTS + sizeof(valueSizes) / sizeof(valueSizes[0]); list++)
    {
        ok = RwStreamReadInt32(stream, (RwInt32 *)&count, sizeof(count)) != NULL;

        while (ok && count-- > 0)
        {
            RwUInt32 size;

            if (!ReadGenericName(stream, name))
            {
                ok = FALSE;
            }
            else if (list < rpGENERICMATERIALTEXTURELISTS)
            {
                RwTexture **slot = NULL;

                if (list == 0 && strcmp(name, "diffuseTex") == 0)
                    slot = &diffuse;
                else if (list == 0 && strcmp(name, "albedoTex") == 0)
                    slot = &albedo;
                else if (list == 0 && (strcmp(name, "baseColorTex") == 0 || strcmp(name, "colorTex") == 0))
                    slot = &baseColor;
                else if (list == 1 && strcmp(name, "diffuseTex") == 0)
                    slot = &diffuse2;
                else if (list == 1 && strcmp(name, "albedoTex") == 0)
                    slot = &albedo2;
                else if (strcmp(name, "layer0") == 0)
                    slot = &layer;

                /* the chunk's own length places what follows: a texture that isn't found leaves the stream in it */
                ok = RwStreamFindChunk(stream, rwID_TEXTURE, &size, NULL);
                if (ok && slot && *slot == NULL && stream->type == rwSTREAMMEMORY)
                {
                    RwUInt32 end = stream->Type.memory.position + size;

                    *slot = RwTextureStreamRead(stream);
                    if (*slot == NULL)
                    {
                        RwError error;

                        RwErrorGet(&error); /* a texture that isn't found isn't an error (_rpMatFXStreamReadTexture) */
                    }
                    ok = end <= stream->Type.memory.nSize;
                    if (ok)
                        stream->Type.memory.position = end;
                }
                else if (ok)
                {
                    ok = RwStreamSkip(stream, size) != NULL;
                }
            }
            else
            {
                size = valueSizes[list - rpGENERICMATERIALTEXTURELISTS];

                if (size == 0)
                {
                    RwChar value[rpGENERICMATERIALNAMELENGTH];

                    ok = ReadGenericName(stream, value);
                }
                else if (size == 16 && strcmp(name, "albedoColor") == 0)
                {
                    RwReal value[4];
                    RwUInt8 channels[4];
                    RwUInt32 i;

                    ok = RwStreamReadReal(stream, value, sizeof(value)) != NULL;
                    for (i = 0; ok && i < 4; i++)
                        channels[i] = (RwUInt8)(value[i] > 0.0f ? (value[i] < 1.0f ? value[i] * 255.0f + 0.5f : 255.0f)
                                                                : 0.0f);
                    if (ok)
                    {
                        color.red = channels[0];
                        color.green = channels[1];
                        color.blue = channels[2];
                        color.alpha = channels[3];
                    }
                }
                else
                {
                    ok = RwStreamSkip(stream, size) != NULL;
                }
            }
        }
    }

    if (ok)
    {
        RwTexture *candidates[] = {diffuse, albedo, baseColor, diffuse2, albedo2, layer};
        RwUInt32 i;

        /* the material's base texture, by priority (a terrain's too: its diffuse is the ground's picture);
           the chunk's own texture stays when none of these is found */
        for (i = 0; i < sizeof(candidates) / sizeof(candidates[0]); i++)
            if (!MatFXIsMissingTexture(candidates[i]))
            {
                RpMaterialSetTexture(material, candidates[i]);
                break;
            }
        RpMaterialSetColor(material, &color);
    }

    if (diffuse)
        RwTextureDestroy(diffuse);
    if (albedo)
        RwTextureDestroy(albedo);
    if (baseColor)
        RwTextureDestroy(baseColor);
    if (diffuse2)
        RwTextureDestroy(diffuse2);
    if (albedo2)
        RwTextureDestroy(albedo2);
    if (layer)
        RwTextureDestroy(layer);

    return ok;
}

/* effect 8's bytes after its type: a colour, two floats and a flag */
#define rpEXTRASHADERSIZE 13

/* the layer effect's slots, in file order, and where the ground's own picture and the mask sit */
#define rpEXTRALAYERCOUNT 5
#define rpEXTRALAYERBASE 3
#define rpEXTRALAYERMASK 4

/* A texture an effect read and released: one of the dictionary's, which the material now holds a reference of its own
   to, or the missing-assets checker, which is neither's to destroy */
static void MatFXReleaseTexture(RwTexture *texture)
{
    if (!MatFXIsMissingTexture(texture))
        RwTextureDestroy(texture);
}

/* The material's base, from an effect's slots in the order given, when the material's own chunk has no texture (a
   terrain's: its alpha slot's picture is the ground's, else the first slot that isn't empty). The material keeps a
   reference of its own; the caller releases the effect's */
static void MatFXPromoteBase(RpMaterial *material, RwTexture *const *order, RwUInt32 count)
{
    RwUInt32 i;

    if (!MatFXIsMissingTexture(RpMaterialGetTexture(material)))
        return;

    for (i = 0; i < count; i++)
        if (!MatFXIsMissingTexture(order[i]))
        {
            RpMaterialSetTexture(material, order[i]);
            return;
        }
}

/* A slot's texture, in either of the two shapes the files have. The SDK's paths give a flag first - 1 with the
   texture's chunk after it, 0 for a slot without one - and the exporter's effects give the chunk at once, with its type
   (rwID_TEXTURE, 6) where the flag would be: the reference's reader of effect 9 has no flag at all, a float and then the
   chunk (rwformat.cpp, case 9), and the models' slots begin 06 00 00 00. The first word therefore says which shape it
   is; once the chunk's type has been read, what is left of its header is the length and the library's id (_rwMark's two
   words, babinary.c), and the texture is read from after them, as the SDK's own paths read it */
static RwStream *ReadExtraTexture(RwStream *stream, RwTexture **texture)
{
    RwInt32 first;

    *texture = NULL;

    if (!RwStreamReadInt32(stream, &first, sizeof(RwInt32)))
        return NULL;

    if (first == (RwInt32)rwID_TEXTURE)
    {
        RwInt32 rest[2];

        if (!RwStreamReadInt32(stream, rest, sizeof(rest)))
            return NULL;
    }
    else if (first != 0)
    {
        if (!RwStreamFindChunk(stream, rwID_TEXTURE, NULL, NULL))
            return NULL;
    }
    else
    {
        return stream;  /* a slot the export left empty */
    }

    *texture = RwTextureStreamRead(stream);

    if (*texture == NULL)
    {
        RwError err;

        RwErrorGet(&err);

        if (err.errorCode != E_RW_NOERROR && err.errorCode != E_RW_READTEXMASK)
        {
            RwErrorSet(&err);
            return NULL;
        }
    }

    return stream;
}

/* effect 7: a present flag and a texture (BR's emissive material) */
static RwBool ReadExtraEmissive(RwStream *stream, RpMaterial *material)
{
    RwTexture *texture;
    RwBool ok;

    texture = NULL;

    ok = ReadExtraTexture(stream, &texture) != NULL;

    if (ok)
        MatFXPromoteBase(material, &texture, 1);

    MatFXReleaseTexture(texture);

    return ok;
}

/* effect 9, a terrain material's: five slots, a float and a texture each, in the order red, green, blue, alpha and the
   mask. An empty slot doesn't move the ones after it, so they're counted, not taken in turn. The float before each is
   read and dropped: the viewer keeps it as Material::layerParam (1.5 on the red slot, 1.0 on the others, on the
   landscape models read) and prints it, and weighs nothing by it. The layers' blending is Pipes/TerrainLayers.cpp's;
   until the renderer runs it, only the base is kept */
static RwBool ReadExtraLayers(RwStream *stream, RpMaterial *material)
{
    RwTexture *layers[rpEXTRALAYERCOUNT];
    RwTexture *order[4];
    RwReal params[rpEXTRALAYERCOUNT];
    RwReal param;
    RwUInt32 i;
    RwBool ok;

    memset(layers, 0, sizeof(layers));
    memset(params, 0, sizeof(params));

    param = 0.0f;
    ok = TRUE;

    for (i = 0; ok && i < rpEXTRALAYERCOUNT; i++)
    {
        ok = RwStreamReadReal(stream, &param, sizeof(RwReal)) && ReadExtraTexture(stream, &layers[i]) != NULL;

        params[i] = param;
    }

    if (ok)
    {
        order[0] = layers[rpEXTRALAYERBASE];
        order[1] = layers[0];
        order[2] = layers[1];
        order[3] = layers[2];

        MatFXPromoteBase(material, order, sizeof(order) / sizeof(order[0]));

        /* Not the SDK's: the five kept on the material, in the file's order, for the renderer's blend
           (RpMatFXMaterialGetLayerTexture): the mask's channels weigh the first four, whose fourth is the material's own
           picture. A layer that wasn't found is the checker, which is no layer: the slot stays empty. The kept
           references are the material's own, released by MatFXMaterialDataClean (MatFXMaterialCopy's are its clone's) */
        {
            rpMatFXMaterialData *materialData;
            RwUInt32 slot;

            materialData = MatFXMaterialGetData(material);

            for (slot = 0; materialData != NULL && slot < rpMATFXLAYERCOUNT && slot < rpEXTRALAYERCOUNT; slot++)
            {
                if (!MatFXIsMissingTexture(layers[slot]))
                {
                    RwTextureAddRef(layers[slot]);

                    materialData->layer[slot] = layers[slot];
                    materialData->layerParam[slot] = params[slot];
                }
            }

            /* the flag the renderer branches on: a landscape material, which no effect of the SDK's is (the mask's own
               channels weigh the layers, not one of the SDK's blend modes) */
            if (materialData != NULL)
                materialData->flags = rpMATFXEFFECTEXTRALAYERS;
        }
    }

    for (i = 0; i < rpEXTRALAYERCOUNT; i++)
        MatFXReleaseTexture(layers[i]);

    return ok;
}

/* An effect beyond the SDK's, by its type. An unknown one has nothing known after it: the chunk's length is what ends
   it, so the caller's own skip covers it */
static RwBool ReadExtraEffect(RwStream *stream, RpMaterial *material, RwUInt32 effect)
{
    switch (effect)
    {
    case rpMATFXEFFECTNULL:
        return TRUE;
    case rpMATFXEFFECTEXTRAEMISSIVE:
        return ReadExtraEmissive(stream, material);
    case rpMATFXEFFECTEXTRASHADER:
        return RwStreamSkip(stream, rpEXTRASHADERSIZE) != NULL;
    case rpMATFXEFFECTEXTRALAYERS:
        return ReadExtraLayers(stream, material);
    case rpMATFXEFFECTEXTRAGENERIC:
        return ReadGenericMaterial(stream, material);
    default:
        break;
    }

    return TRUE;
}

/* Accepted as the original's: classes U and T, maintainer 2026-11-20 on #3296 (was FAKEMATCH #2316). libGTASA's rows
   can't tell `if (texture)` from `texture != NULL` (rwnull, below), and VC6 rejects Android's bare form; any 3 to 8
   explicit comparisons give the same bytes (idavc6, below), so which tests are spelled out is open.
   The five texture tests are written `!= NULL` (Android: `if (texture)`) for VC6's inline budget.
   rpmatfx.lib's rpmatfx.obj (the same VC6, the original's code) inlines both MatFXGetData calls of the env map arm and
   calls RpMatFXMaterialSetDualBlendModes, which needs this function's inliner size to be 515 to 527 (sim.py over the
   logged inliner): Android's form is 488, with braces round every single-statement `if` body (here and in
   MatFXGetData/MatFXGetConstData) 510, and with the comparisons 520. The PC revision takes bumpMapData at the top of
   the bump map case (the SDK object computes it before reading the coefficient), which made the rest match.
   (rwnull) libGTASA's rows back the braces: the bump map arm's `if (texture)` is on 1085 and its RwTextureDestroy on
   1088, and MatFXGetData returns two lines under its test. Each texture is NULL where it's
   declared (the zero stores sit at the declarations, 1065:37, 1142:37 and 1183:37), as here, which changes nothing
   under VC6. The texture tests' rows load the texture at the condition's first column (1097:21, 1117:26, 1164:21,
   1199:21), which rules out `NULL != texture` (r15c gives that load the right operand's column) but can't tell
   `if (texture)` from `texture != NULL`. RWRETURN's bracketed, cast returns add nothing to the size (510).
   (idavc6) The exact replay of VC6's inliner (docs/symptoms/2026-11-14-1107-*) gives the same window, 515 to 527. A bare
   test has no node and `!= NULL` adds the comparison and the constant, 2 each, so the five tests take 510 to 520; but
   `== NULL` on the six RwStreamRead* results instead gives 522, and any 3 to 8 explicit comparisons fit. The budget
   proves 5 to 17 nodes more than Android's text with braces, not which spelling: Android's `if (texture)` is a
   decompilation of ARM code, which is the same for both.
   (fm8) raster, nWidth and width are declared at the top of the bump map arm's `if (texture)` body, ahead of the two
   stores, as libGTASA's DWARF has them (declared 1099-1101, the stores' rows 1104 and 1105, and the block's range
   starting at the first store), not in a nested block after the stores. That changes no size: with one of the tests
   bare it still matches, with four bare it doesn't, as before. */
static RwStream *MatFXMaterialStreamRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                                         RwInt32 sizeInObject)
{
    RpMaterial *material;
    rpMatFXMaterialData *materialData;
    RpMatFXMaterialFlags flags;
    RwUInt8 pass;

    material = (RpMaterial *)object;

    materialData = MatFXMaterialGetData(material);
    if (materialData == NULL)
    {
        return NULL;
    }

    if (!RwStreamReadInt32(stream, (RwInt32 *)&flags, sizeof(RwInt32)))
    {
        return NULL;
    }

    /* not the SDK's: see ReadExtraEffect. The material keeps no effect */
    if ((RwUInt32)flags >= rpMATFXEFFECTEXTRAFIRST && (RwUInt32)flags <= rpMATFXEFFECTEXTRALAST)
    {
        RwInt32 effect;
        RwUInt32 end;
        RwUInt32 slot;

        if (stream->type != rwSTREAMMEMORY || binaryLength < 2 * (RwInt32)sizeof(RwInt32))
            return RwStreamSkip(stream, binaryLength - sizeof(RwInt32));

        end = stream->Type.memory.position + binaryLength - sizeof(RwInt32);
        if (end > stream->Type.memory.nSize)
            return NULL;

        /* the word above only says which effects are on: each of the two passes names its own type after it */
        for (slot = 0; slot < 2 && stream->Type.memory.position < end; slot++)
        {
            if (!RwStreamReadInt32(stream, &effect, sizeof(RwInt32)))
                return NULL;

            if (!ReadExtraEffect(stream, material, (RwUInt32)effect))
                return NULL;
        }

        stream->Type.memory.position = end;
        return stream;
    }

    RpMatFXMaterialSetEffects(material, flags);

    for (pass = rpSECONDPASS; pass < rpMAXPASS; pass++)
    {
        RpMatFXMaterialFlags effect;

        if (!RwStreamReadInt32(stream, (RwInt32 *)&effect, sizeof(RwInt32)))
        {
            return NULL;
        }

        switch (effect)
        {
        case rpMATFXEFFECTNULL:
            break;
        case rpMATFXEFFECTBUMPMAP:
        {
            RwReal coef;
            RwTexture *texture = NULL;
            RwTexture *bumpTexture = NULL;
            MatFXBumpMapData *bumpMapData;

            bumpMapData = &materialData->data[pass].data.bumpMap;

            if (!RwStreamReadReal(stream, &coef, sizeof(RwReal)))
            {
                return NULL;
            }

            if (!_rpMatFXStreamReadTexture(stream, &texture))
            {
                return NULL;
            }

            if (!_rpMatFXStreamReadTexture(stream, &bumpTexture))
            {
                if (texture != NULL)
                {
                    RwTextureDestroy(texture);
                }

                return NULL;
            }

            if (texture != NULL)
            {
                RwRaster *raster;
                RwInt32 nWidth;
                RwReal width;

                bumpMapData->texture = texture;
                bumpMapData->bumpTexture = bumpTexture;
                MatFXPromoteTexture(material, texture);

                raster = RwTextureGetRaster(texture);
                nWidth = RwRasterGetWidth(raster);
                width = (RwReal)nWidth;
                bumpMapData->invBumpWidth = 1.0f / width;
            }
            else if (bumpTexture != NULL)
            {
                RpMatFXMaterialSetBumpMapTexture(material, bumpTexture);
                RwTextureDestroy(bumpTexture);
            }
            else
            {
                bumpMapData->texture = NULL;
                bumpMapData->bumpTexture = NULL;
            }

            RpMatFXMaterialSetBumpMapCoefficient(material, coef);
        }
        break;
        case rpMATFXEFFECTENVMAP:
        {
            RwReal coef;
            RwBool useFrameBufferAlpha;
            RwTexture *texture = NULL;

            if (!RwStreamReadReal(stream, &coef, sizeof(RwReal)))
            {
                return NULL;
            }

            if (!RwStreamReadInt32(stream, &useFrameBufferAlpha, sizeof(RwInt32)))
            {
                return NULL;
            }

            if (!_rpMatFXStreamReadTexture(stream, &texture))
            {
                return NULL;
            }

            if (texture != NULL)
            {
                RpMatFXMaterialSetEnvMapTexture(material, texture);
                MatFXPromoteTexture(material, texture);
                RwTextureDestroy(texture);
            }

            RpMatFXMaterialSetEnvMapCoefficient(material, coef);
            RpMatFXMaterialSetEnvMapFrameBufferAlpha(material, useFrameBufferAlpha);
        }
        break;
        case rpMATFXEFFECTDUAL:
        {
            RwBlendFunction blendFuncs[2];
            RwTexture *texture = NULL;

            if (!RwStreamReadInt32(stream, (RwInt32 *)blendFuncs, sizeof(blendFuncs)))
            {
                return NULL;
            }

            if (!_rpMatFXStreamReadTexture(stream, &texture))
            {
                return NULL;
            }

            if (texture != NULL)
            {
                RpMatFXMaterialSetDualTexture(material, texture);
                MatFXPromoteTexture(material, texture);
                RwTextureDestroy(texture);
            }

            RpMatFXMaterialSetDualBlendModes(material, blendFuncs[0], blendFuncs[1]);
        }
        break;
        case rpMATFXEFFECTEXTRAEMISSIVE:
        case rpMATFXEFFECTEXTRASHADER:
        case rpMATFXEFFECTEXTRALAYERS:
        case rpMATFXEFFECTEXTRAGENERIC:
            /* not the SDK's: an effect of the exporter's, in a material whose mask word is the SDK's own. Read for the
               base picture, as the branch above does, so the pass after it starts where this one ends */
            if (!ReadExtraEffect(stream, material, (RwUInt32)effect))
            {
                return NULL;
            }
            break;
        default:
            break;
        }
    }

    return stream;
}

static RwInt32 MatFXMaterialStreamGetSize(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    const RpMaterial *material;
    const rpMatFXMaterialData *materialData;
    RwInt32 size;
    RwUInt8 pass;

    material = (const RpMaterial *)object;
    materialData = *MATFXMATERIALGETCONSTDATA(material);

    if (materialData == NULL || materialData->flags == rpMATFXEFFECTNULL)
        return 0;

    size = sizeof(RwInt32);

    for (pass = rpSECONDPASS; pass < rpMAXPASS; pass++)
    {
        RpMatFXMaterialFlags effect;

        effect = materialData->data[pass].flag;

        size += sizeof(RwInt32);

        switch (effect)
        {
        case rpMATFXEFFECTNULL:
            break;
        case rpMATFXEFFECTBUMPMAP:
            size += sizeof(RwReal);
            size += _rpMatFXStreamSizeTexture(materialData->data[pass].data.bumpMap.texture);
            size += _rpMatFXStreamSizeTexture(materialData->data[pass].data.bumpMap.bumpTexture);
            break;
        case rpMATFXEFFECTENVMAP:
            size += sizeof(RwReal);
            size += sizeof(RwInt32);
            size += _rpMatFXStreamSizeTexture(materialData->data[pass].data.envMap.texture);
            break;
        case rpMATFXEFFECTDUAL:
            size += sizeof(RwInt32);
            size += sizeof(RwInt32);
            size += _rpMatFXStreamSizeTexture(materialData->data[pass].data.dual.texture);
            break;
        default:
            break;
        }
    }

    return size;
}

static void *MatFXAtomicConstructor(void *object, RwInt32 offset, RwInt32 size)
{
    MatFXAtomicData *atomicData = MATFXATOMICGETDATA(object);

    atomicData->enabled = FALSE;

    return object;
}

static void *MatFXAtomicDestructor(void *object, RwInt32 offset, RwInt32 size)
{
    MatFXAtomicData *atomicData = MATFXATOMICGETDATA(object);

    atomicData->enabled = FALSE;

    return object;
}

static void *MatFXAtomicCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size)
{
    const RpAtomic *srcAtomic = (const RpAtomic *)srcObject;
    const MatFXAtomicData *srcAtomicData = MATFXATOMICGETCONSTDATA(srcAtomic);

    RpAtomic *dstAtomic = (RpAtomic *)dstObject;
    MatFXAtomicData *dstAtomicData = MATFXATOMICGETDATA(dstAtomic);

    if (srcAtomicData->enabled)
        dstAtomicData->enabled = TRUE;

    return dstObject;
}

static RwStream *MatFXAtomicStreamWrite(RwStream *stream, RwInt32 binaryLength, const void *object,
                                        RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    const MatFXAtomicData *atomicData = MATFXATOMICGETCONSTDATA(object);
    RwStream *streamOut;
    RwInt32 temp;

    temp = atomicData->enabled;
    streamOut = RwStreamWriteInt32(stream, &temp, sizeof(RwInt32));

    return streamOut;
}

static RwStream *MatFXAtomicStreamRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                                       RwInt32 sizeInObject)
{
    RpAtomic *atomic = (RpAtomic *)object;
    RwBool enabled;

    if (!RwStreamReadInt32(stream, &enabled, sizeof(RwBool)))
        return NULL;

    if (enabled)
        RpMatFXAtomicEnableEffects(atomic);

    return stream;
}

static RwInt32 MatFXAtomicStreamGetSize(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    const MatFXAtomicData *atomicData = MATFXATOMICGETCONSTDATA(object);

    if (atomicData->enabled)
        return sizeof(RwBool);

    return 0;
}

static void *MatFXWorldSectorConstructor(void *object, RwInt32 offset, RwInt32 size)
{
    MatFXWorldSectorData *worldSectorData = MATFXWORLDSECTORGETDATA(object);

    worldSectorData->enabled = FALSE;

    return object;
}

static void *MatFXWorldSectorDestructor(void *object, RwInt32 offset, RwInt32 size)
{
    MatFXWorldSectorData *worldSectorData = MATFXWORLDSECTORGETDATA(object);

    worldSectorData->enabled = FALSE;

    return object;
}

static void *MatFXWorldSectorCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size)
{
    const RpWorldSector *srcWorldSector = (const RpWorldSector *)srcObject;
    const MatFXWorldSectorData *srcWorldSectorData = MATFXWORLDSECTORGETCONSTDATA(srcWorldSector);

    RpWorldSector *dstWorldSector = (RpWorldSector *)dstObject;
    MatFXWorldSectorData *dstWorldSectorData = MATFXWORLDSECTORGETDATA(dstWorldSector);

    if (srcWorldSectorData->enabled)
        dstWorldSectorData->enabled = TRUE;

    return dstObject;
}

static RwStream *MatFXWorldSectorStreamWrite(RwStream *stream, RwInt32 binaryLength, const void *object,
                                             RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    RwStream *streamOut;
    RwInt32 temp;
    const MatFXWorldSectorData *sectorData = MATFXWORLDSECTORGETCONSTDATA(object);

    temp = sectorData->enabled;
    streamOut = RwStreamWriteInt32(stream, &temp, sizeof(RwInt32));

    return streamOut;
}

static RwStream *MatFXWorldSectorStreamRead(RwStream *stream, RwInt32 binaryLength, void *object,
                                            RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    RpWorldSector *worldSector = (RpWorldSector *)object;
    RwBool enabled;

    if (!RwStreamReadInt32(stream, &enabled, sizeof(RwBool)))
        return NULL;

    if (enabled)
        RpMatFXWorldSectorEnableEffects(worldSector);

    return stream;
}

static RwInt32 MatFXWorldSectorStreamGetSize(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    const MatFXWorldSectorData *sectorData = MATFXWORLDSECTORGETCONSTDATA(object);

    if (sectorData->enabled)
        return sizeof(RwBool);

    return 0;
}

RpAtomic *RpMatFXAtomicEnableEffects(RpAtomic *atomic)
{
    MatFXAtomicData *atomicData;

    atomicData = MATFXATOMICGETDATA(atomic);

    if (!atomicData->enabled)
    {
        if (!_rpMatFXPipelineAtomicSetup(atomic))
            return NULL;

        atomicData->enabled = TRUE;
    }

    return atomic;
}

RwBool RpMatFXAtomicQueryEffects(RpAtomic *atomic)
{
    MatFXAtomicData *atomicData = MATFXATOMICGETDATA(atomic);

    return atomicData->enabled;
}

RpWorldSector *RpMatFXWorldSectorEnableEffects(RpWorldSector *worldSector)
{
    MatFXWorldSectorData *worldSectorData;

    worldSectorData = MATFXWORLDSECTORGETDATA(worldSector);

    if (!worldSectorData->enabled)
    {
        if (!_rpMatFXPipelineWorldSectorSetup(worldSector))
            return NULL;

        worldSectorData->enabled = TRUE;
    }

    return worldSector;
}

RwBool RpMatFXWorldSectorQueryEffects(RpWorldSector *worldSector)
{
    MatFXWorldSectorData *worldSectorData = MATFXWORLDSECTORGETDATA(worldSector);

    return worldSectorData->enabled;
}

RpMaterial *RpMatFXMaterialSetEffects(RpMaterial *material, RpMatFXMaterialFlags flags)
{
    rpMatFXMaterialData *materialData;

    materialData = MatFXMaterialGetData(material);
    if (materialData == NULL)
        return NULL;

    if (flags == rpMATFXEFFECTNULL || (materialData->flags != rpMATFXEFFECTNULL && materialData->flags != flags))
        MatFXMaterialDataClean(materialData);

    materialData->flags = flags;

    switch (flags)
    {
    case rpMATFXEFFECTBUMPMAP:
        materialData->data[rpSECONDPASS].flag = rpMATFXEFFECTBUMPMAP;
        break;
    case rpMATFXEFFECTENVMAP:
        materialData->data[rpSECONDPASS].flag = rpMATFXEFFECTENVMAP;
        break;
    case rpMATFXEFFECTBUMPENVMAP:
        materialData->data[rpSECONDPASS].flag = rpMATFXEFFECTBUMPMAP;
        materialData->data[rpTHIRDPASS].flag = rpMATFXEFFECTENVMAP;
        break;
    case rpMATFXEFFECTDUAL:
        materialData->data[rpSECONDPASS].flag = rpMATFXEFFECTDUAL;
        RpMatFXMaterialSetDualBlendModes(material, rwBLENDSRCALPHA, rwBLENDINVSRCALPHA);
        break;
    case rpMATFXEFFECTUVTRANSFORM:
        materialData->data[rpSECONDPASS].flag = rpMATFXEFFECTUVTRANSFORM;
        break;
    /* not in Android's */
    case rpMATFXEFFECTDUALUVTRANSFORM:
        materialData->data[rpSECONDPASS].flag = rpMATFXEFFECTUVTRANSFORM;
        materialData->data[rpTHIRDPASS].flag = rpMATFXEFFECTDUAL;
        RpMatFXMaterialSetDualBlendModes(material, rwBLENDSRCALPHA, rwBLENDINVSRCALPHA);
        break;
    default:
        break;
    }

    return material;
}

RpMaterial *RpMatFXMaterialSetupBumpMap(RpMaterial *material, RwTexture *texture, RwFrame *frame, RwReal coef)
{
    if (!RpMatFXMaterialSetBumpMapTexture(material, texture))
        return NULL;

    if (!RpMatFXMaterialSetBumpMapFrame(material, frame))
        return NULL;

    if (!RpMatFXMaterialSetBumpMapCoefficient(material, coef))
        return NULL;

    return material;
}

RpMaterial *RpMatFXMaterialSetupEnvMap(RpMaterial *material, RwTexture *texture, RwFrame *frame,
                                       RwBool useFrameBufferAlpha, RwReal coef)
{
    /* Android's doesn't test the results */
    if (!RpMatFXMaterialSetEnvMapTexture(material, texture))
        return NULL;

    if (!RpMatFXMaterialSetEnvMapFrame(material, frame))
        return NULL;

    if (!RpMatFXMaterialSetEnvMapFrameBufferAlpha(material, useFrameBufferAlpha))
        return NULL;

    if (!RpMatFXMaterialSetEnvMapCoefficient(material, coef))
        return NULL;

    return material;
}

RpMaterial *RpMatFXMaterialSetupDualTexture(RpMaterial *material, RwTexture *texture, RwBlendFunction srcBlendMode,
                                            RwBlendFunction dstBlendMode)
{
    /* Android's doesn't test the results */
    if (!RpMatFXMaterialSetDualTexture(material, texture))
        return NULL;

    if (!RpMatFXMaterialSetDualBlendModes(material, srcBlendMode, dstBlendMode))
        return NULL;

    return material;
}

RpMatFXMaterialFlags RpMatFXMaterialGetEffects(const RpMaterial *material)
{
    const rpMatFXMaterialData *materialData;

    materialData = *MATFXMATERIALGETCONSTDATA(material);

    if (materialData == NULL)
        return rpMATFXEFFECTNULL;

    return materialData->flags;
}

RpMaterial *RpMatFXMaterialSetBumpMapTexture(RpMaterial *material, RwTexture *bumpTexture)
{
    MatFXBumpMapData *bumpMapData;

    bumpMapData = &MatFXGetData(material, rpMATFXEFFECTBUMPMAP)->bumpMap;

    if (bumpMapData->bumpTexture)
    {
        RwTextureDestroy(bumpMapData->bumpTexture);
        bumpMapData->bumpTexture = NULL;
    }

    if (bumpMapData->texture)
    {
        RwTextureDestroy(bumpMapData->texture);
        bumpMapData->texture = NULL;
        bumpMapData->invBumpWidth = 0.0f;
    }

    if (bumpTexture)
    {
        RwBool dummyTextures;
        RwRaster *bumpRaster;
        RwTexture *baseTexture;

        bumpMapData->bumpTexture = bumpTexture;
        /* Android adds the reference through bumpTexture */
        RwTextureAddRef(bumpMapData->bumpTexture);

        bumpRaster = RwTextureGetRaster(bumpTexture);
        dummyTextures = (RwRasterGetWidth(bumpRaster) == 0);

        baseTexture = RpMaterialGetTexture(material);

        /* Android tests baseTexture first */
        if (!dummyTextures && baseTexture)
        {
            RwRaster *baseRaster;

            baseRaster = RwTextureGetRaster(baseTexture);
            dummyTextures = (RwRasterGetWidth(baseRaster) == 0);
        }

        if (!dummyTextures)
        {
            RwChar bumpedName[rwTEXTUREBASENAMELENGTH] = { 0 };
            RwTexDictionary *dict;
            RwRaster *bumpedRaster;

            GenBumpedTextureName(bumpedName, baseTexture, bumpTexture);

            dict = RwTexDictionaryGetCurrent();
            bumpMapData->texture = NULL;

            if (dict)
            {
                bumpMapData->texture = RwTexDictionaryFindNamedTexture(dict, bumpedName);
            }

            if (bumpMapData->texture == NULL)
            {
                bumpMapData->texture = _rpMatFXSetupBumpMapTexture(baseTexture, bumpTexture);

                if (bumpMapData->texture == NULL)
                {
                    return NULL;
                }

                if (dict)
                {
                    RwTexDictionaryAddTexture(dict, bumpMapData->texture);
                }
            }
            else
            {
                RwTextureAddRef(bumpMapData->texture);
            }

            bumpedRaster = RwTextureGetRaster(bumpMapData->texture);
            bumpMapData->invBumpWidth = 1.0f / (RwReal)RwRasterGetWidth(bumpedRaster);
        }
    }
    else
    {
        RwTexture *baseTexture;
        RwRaster *raster;

        baseTexture = RpMaterialGetTexture(material);
        raster = RwTextureGetRaster(baseTexture);
        bumpMapData->invBumpWidth = 1.0f / (RwReal)RwRasterGetWidth(raster);
    }

    return material;
}

/* (sdk) No result local (Android's form, 38 for VC6's inliner): with braces round the single-statement `if` bodies in
   MatFXGetData/MatFXGetConstData (84 each) and MatFXMaterialStreamRead, every inline verdict in this file is the SDK
   object's (rw8's result local was a stand-in for those braces) */
RpMaterial *RpMatFXMaterialSetBumpMapFrame(RpMaterial *material, RwFrame *frame)
{
    MatFXBumpMapData *bumpMapData;

    bumpMapData = &MatFXGetData(material, rpMATFXEFFECTBUMPMAP)->bumpMap;
    bumpMapData->frame = frame;

    return material;
}

RpMaterial *RpMatFXMaterialSetBumpMapCoefficient(RpMaterial *material, RwReal coef)
{
    MatFXBumpMapData *bumpMapData;

    bumpMapData = &MatFXGetData(material, rpMATFXEFFECTBUMPMAP)->bumpMap;
    /* kept negated: the getter and the stream writer negate it back */
    bumpMapData->coef = -coef;

    return material;
}

RwTexture *RpMatFXMaterialGetBumpMapBumpedTexture(const RpMaterial *material)
{
    const MatFXBumpMapData *bumpMapData;

    bumpMapData = &MatFXGetConstData(material, rpMATFXEFFECTBUMPMAP)->bumpMap;

    return bumpMapData->texture;
}

RwTexture *RpMatFXMaterialGetBumpMapTexture(const RpMaterial *material)
{
    const MatFXBumpMapData *bumpMapData;

    bumpMapData = &MatFXGetConstData(material, rpMATFXEFFECTBUMPMAP)->bumpMap;

    return bumpMapData->bumpTexture;
}

RwFrame *RpMatFXMaterialGetBumpMapFrame(const RpMaterial *material)
{
    const MatFXBumpMapData *bumpMapData;

    bumpMapData = &MatFXGetConstData(material, rpMATFXEFFECTBUMPMAP)->bumpMap;

    return bumpMapData->frame;
}

RwReal RpMatFXMaterialGetBumpMapCoefficient(const RpMaterial *material)
{
    const MatFXBumpMapData *bumpMapData;

    bumpMapData = &MatFXGetConstData(material, rpMATFXEFFECTBUMPMAP)->bumpMap;

    return -bumpMapData->coef;
}

RpMaterial *RpMatFXMaterialSetEnvMapTexture(RpMaterial *material, RwTexture *texture)
{
    MatFXEnvMapData *envMapData;

    envMapData = &MatFXGetData(material, rpMATFXEFFECTENVMAP)->envMap;

    RwTextureAddRef(texture);

    if (envMapData->texture)
    {
        RwTextureDestroy(envMapData->texture);
        envMapData->texture = NULL;
    }

    envMapData->texture = texture;

    return material;
}

RpMaterial *RpMatFXMaterialSetEnvMapFrame(RpMaterial *material, RwFrame *frame)
{
    MatFXEnvMapData *envMapData;

    envMapData = &MatFXGetData(material, rpMATFXEFFECTENVMAP)->envMap;
    envMapData->frame = frame;

    return material;
}

RpMaterial *RpMatFXMaterialSetEnvMapFrameBufferAlpha(RpMaterial *material, RwBool useFrameBufferAlpha)
{
    MatFXEnvMapData *envMapData;

    envMapData = &MatFXGetData(material, rpMATFXEFFECTENVMAP)->envMap;
    envMapData->useFrameBufferAlpha = useFrameBufferAlpha;

    return material;
}

RpMaterial *RpMatFXMaterialSetEnvMapCoefficient(RpMaterial *material, RwReal coef)
{
    MatFXEnvMapData *envMapData;

    envMapData = &MatFXGetData(material, rpMATFXEFFECTENVMAP)->envMap;
    envMapData->coef = coef;

    return material;
}

RwTexture *RpMatFXMaterialGetEnvMapTexture(const RpMaterial *material)
{
    const MatFXEnvMapData *envMapData;

    envMapData = &MatFXGetConstData(material, rpMATFXEFFECTENVMAP)->envMap;

    return envMapData->texture;
}

RwFrame *RpMatFXMaterialGetEnvMapFrame(const RpMaterial *material)
{
    const MatFXEnvMapData *envMapData;

    envMapData = &MatFXGetConstData(material, rpMATFXEFFECTENVMAP)->envMap;

    return envMapData->frame;
}

RwBool RpMatFXMaterialGetEnvMapFrameBufferAlpha(const RpMaterial *material)
{
    const MatFXEnvMapData *envMapData;

    envMapData = &MatFXGetConstData(material, rpMATFXEFFECTENVMAP)->envMap;

    return envMapData->useFrameBufferAlpha;
}

RwReal RpMatFXMaterialGetEnvMapCoefficient(const RpMaterial *material)
{
    const MatFXEnvMapData *envMapData;

    envMapData = &MatFXGetConstData(material, rpMATFXEFFECTENVMAP)->envMap;

    /* RWRETURN(envMapData->coef) as the SDK writes its returns: the bracket makes MatFXMaterialCopy copy the
       coefficient through the FPU, as the original does */
    return (envMapData->coef);
}

RpMaterial *RpMatFXMaterialSetDualTexture(RpMaterial *material, RwTexture *texture)
{
    MatFXDualData *dualData;

    dualData = &MatFXGetData(material, rpMATFXEFFECTDUAL)->dual;

    RwTextureAddRef(texture);

    if (dualData->texture)
    {
        RwTextureDestroy(dualData->texture);
        dualData->texture = NULL;
    }

    dualData->texture = texture;

    _rpMatFXSetupDualRenderState(dualData, rwRENDERSTATETEXTUREADDRESS);
    _rpMatFXSetupDualRenderState(dualData, rwRENDERSTATETEXTURERASTER);

    return material;
}

RpMaterial *RpMatFXMaterialSetDualBlendModes(RpMaterial *material, RwBlendFunction srcBlendMode,
                                             RwBlendFunction dstBlendMode)
{
    MatFXDualData *dualData;

    dualData = &MatFXGetData(material, rpMATFXEFFECTDUAL)->dual;

    dualData->srcBlendMode = srcBlendMode;
    dualData->dstBlendMode = dstBlendMode;

    _rpMatFXSetupDualRenderState(dualData, rwRENDERSTATESRCBLEND);
    _rpMatFXSetupDualRenderState(dualData, rwRENDERSTATEDESTBLEND);

    return material;
}

RwTexture *RpMatFXMaterialGetDualTexture(const RpMaterial *material)
{
    const MatFXDualData *dualData;

    dualData = &MatFXGetConstData(material, rpMATFXEFFECTDUAL)->dual;

    return dualData->texture;
}

const RpMaterial *RpMatFXMaterialGetDualBlendModes(const RpMaterial *material, RwBlendFunction *srcBlendMode,
                                                   RwBlendFunction *dstBlendMode)
{
    const MatFXDualData *dualData;

    dualData = &MatFXGetConstData(material, rpMATFXEFFECTDUAL)->dual;

    *srcBlendMode = dualData->srcBlendMode;
    *dstBlendMode = dualData->dstBlendMode;

    return material;
}

/* Not the SDK's: a terrain material's layer, by slot (rpmatfx.h's RpMatFXLayerSlot), as its effect 9 read it. NULL for
   an empty slot, for a material that isn't a terrain's, and for a slot beyond the five */
RwTexture *RpMatFXMaterialGetLayerTexture(const RpMaterial *material, RwUInt32 slot)
{
    const rpMatFXMaterialData *materialData;

    if (slot >= rpMATFXLAYERCOUNT)
        return NULL;

    materialData = *MATFXMATERIALGETCONSTDATA(material);

    if (materialData == NULL)
        return NULL;

    return materialData->layer[slot];
}

/* Not the SDK's: the float a landscape material's slot carried, which the game's exporter leaves at what the layer's
   place in the blend needs (1.5 for a grass on grass, 0 for a mask); 0 for a slot that has no layer */
RwReal RpMatFXMaterialGetLayerParam(const RpMaterial *material, RwUInt32 slot)
{
    const rpMatFXMaterialData *materialData;

    if (slot >= rpMATFXLAYERCOUNT)
        return 0.0f;

    materialData = *MATFXMATERIALGETCONSTDATA(material);

    if (materialData == NULL || materialData->layer[slot] == NULL)
        return 0.0f;

    return materialData->layerParam[slot];
}

RpMaterial *RpMatFXMaterialSetUVTransformMatrices(RpMaterial *material, RwMatrix *baseTransform,
                                                  RwMatrix *dualTransform)
{
    MatFXEffectUnion *effect;

    /* Not the SDK's, whose code writes through NULL here: a model of another game's exporter (mesh/) can have a UV
       animation on a material without this effect (MatFXMaterialStreamRead's 7 to 10 among them) or without any MatFX
       data, and RpMaterialUVAnimApplyUpdate calls this for each. Nothing would draw the matrices: they aren't kept */
    if (*MATFXMATERIALGETDATA(material) == NULL)
        return material;

    effect = MatFXGetData(material, rpMATFXEFFECTUVTRANSFORM);
    if (effect == NULL)
        return material;

    effect->uvAnim.baseTransform = baseTransform;
    effect->uvAnim.dualTransform = dualTransform;

    return material;
}

const RpMaterial *RpMatFXMaterialGetUVTransformMatrices(const RpMaterial *material, RwMatrix **baseTransform,
                                                        RwMatrix **dualTransform)
{
    const MatFXUVAnimData *uvAnimData;

    uvAnimData = &MatFXGetConstData(material, rpMATFXEFFECTUVTRANSFORM)->uvAnim;

    if (NULL != baseTransform)
        *baseTransform = uvAnimData->baseTransform;

    if (NULL != dualTransform)
        *dualTransform = uvAnimData->dualTransform;

    return material;
}
