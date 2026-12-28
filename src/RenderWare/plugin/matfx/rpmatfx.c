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
   beyond rpMATFXEFFECTDUALUVTRANSFORM, each a word in the effects' own place and then the effect's data:
    7  emissive: one texture, the last a material's base would come from;
    8  its shader settings: four bytes, two floats and a byte, no texture at all - skipped;
    9  five layers: R, G, B, A(base) and the mask of the terrain's blend (see ReadMatFXLayerMaterial);
    10 a "generic" material: nine lists of named values, one after the other, whose textures and colour stand in for the
       material's own (its struct says it has no texture, and gives a grey).
   Anything else the game has no renderer for is skipped, its number said once. */
#define rpMATFXEFFECTEXTRAFIRST 7
#define rpMATFXEFFECTEXTRAEMISSIVE 7
#define rpMATFXEFFECTEXTRASHADER 8
#define rpMATFXEFFECTEXTRALAYERS 9
#define rpMATFXEFFECTEXTRAGENERIC 10
#define rpMATFXEFFECTEXTRALAST 10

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

/* an effect's own texture becomes the material's base when it has none of its own (or only the checker) */
static void MatFXPromoteTexture(RpMaterial *material, RwTexture *texture)
{
    if (!MatFXIsMissingTexture(texture) && MatFXIsMissingTexture(RpMaterialGetTexture(material)))
    {
        RpMaterialSetTexture(material, texture);
        RwTextureAddRef(texture);
    }
}

/* The game's answer to a terrain material's five textures (rpmatfx.h): its archives blend the four layers by the mask
   into one picture, which the material then draws as its own. Unset where there are no such archives */
static rpMatFXTerrainBlendCallBack MatFXTerrainBlendCallBack = NULL;

RwBool RpMatFXSetTerrainBlendCallBack(rpMatFXTerrainBlendCallBack callBack)
{
    MatFXTerrainBlendCallBack = callBack;
    return TRUE;
}

/* The name of a slot's texture, or NULL for a slot the material doesn't have */
static const RwChar *MatFXTextureName(RwTexture *texture)
{
    return MatFXIsMissingTexture(texture) ? NULL : RwTextureGetName(texture);
}

/* A terrain's picture: the four layers its mask weighs, blended into one texture by the game (its archives hold the
   files). NULL when the game can't make it, and the material's first layer is drawn as before */
static RwTexture *MatFXTerrainTexture(RwTexture *layerA, RwTexture *layerB, RwTexture *layerG, RwTexture *layerR,
                                      RwTexture *mask)
{
    if (MatFXTerrainBlendCallBack == NULL || mask == NULL || MatFXIsMissingTexture(mask))
    {
        return NULL;
    }

    return MatFXTerrainBlendCallBack(MatFXTextureName(layerA), MatFXTextureName(layerB), MatFXTextureName(layerG),
                                     MatFXTextureName(layerR), MatFXTextureName(mask));
}

/* A texture slot no reader here takes is said once by its name: a pack's own slot names (a terrain's, a normal map's)
   show up in the log, so one that a material's base should come from is a table entry away, not a guess. The first
   eight distinct names are enough to name a pack's set, and a name said once is said for every material after it. */
#define rpGENERICMATERIALREPORTEDSLOTS 8
static void MatFXReportTextureSlot(const RwChar *name)
{
    static RwChar reported[rpGENERICMATERIALREPORTEDSLOTS][rpGENERICMATERIALNAMELENGTH];
    static RwUInt32 numReported;
    RwUInt32 i;

    for (i = 0; i < numReported; i++)
    {
        if (strcmp(reported[i], name) == 0)
        {
            return;
        }
    }

    if (numReported >= rpGENERICMATERIALREPORTEDSLOTS)
    {
        return;
    }

    strncpy(reported[numReported], name, rpGENERICMATERIALNAMELENGTH - 1);
    reported[numReported][rpGENERICMATERIALNAMELENGTH - 1] = '\0';
    numReported++;

    fprintf(stderr, "matfx: a material's texture slot \"%s\" isn't one this reader takes\n", reported[numReported - 1]);
}

/* A number among the exporter's own effects that this reader has no layout for (7 to 10 are read: see
   ReadMatFXExtraEffects). What follows it can't be measured, so the slot walk stops here and the rest of the block is
   stepped over by the caller; a material whose picture was only in that effect draws untextured. Each number is said once,
   which names the one a pack puts something this reader drops in. */
static void MatFXReportExtraEffect(RwInt32 effect)
{
    static RwInt32 reported[rpMATFXEFFECTEXTRAGENERIC - rpMATFXEFFECTEXTRAFIRST];
    static RwUInt32 numReported;
    const RwUInt32 maxReported = sizeof(reported) / sizeof(reported[0]);
    RwUInt32 i;

    for (i = 0; i < numReported; i++)
    {
        if (reported[i] == effect)
        {
            return;
        }
    }

    if (numReported >= maxReported)
    {
        return;
    }

    reported[numReported++] = effect;
    fprintf(stderr, "matfx: a material's effect %d has no reader here, so its textures are left out\n", (int)effect);
}

/* The dictionary's texture slots as the file names them and as they came out: one line per distinct set, so a material
   that ended with no picture says which of its slots missed, and the archives' own "no texture named" lines follow each of
   them. `trace` is built as the lists are read, one `name=texture` or `name=(missing)` per slot. */
#define rpGENERICMATERIALTRACELENGTH 512
static void MatFXReportDictionary(const RwChar *trace)
{
    static RwChar reported[rpGENERICMATERIALREPORTEDSLOTS][rpGENERICMATERIALTRACELENGTH];
    static RwUInt32 numReported;
    RwUInt32 i;

    if (trace[0] == '\0')
    {
        return;
    }

    for (i = 0; i < numReported; i++)
    {
        if (strcmp(reported[i], trace) == 0)
        {
            return;
        }
    }

    if (numReported >= rpGENERICMATERIALREPORTEDSLOTS)
    {
        return;
    }

    strcpy(reported[numReported++], trace);
    fprintf(stderr, "matfx: the dictionary's slots: %s\n", trace);
}

/* One slot's name and what it came out as, in the dictionary's trace */
static void MatFXAppendTrace(RwChar *trace, RwUInt32 *used, const RwChar *name, const RwChar *value)
{
    int written = snprintf(trace + *used, (size_t)(rpGENERICMATERIALTRACELENGTH - *used), "%s%s=%s",
                           (*used != 0) ? " " : "", name, value);

    if (written <= 0)
    {
        return;
    }

    *used += (RwUInt32)written;
    if (*used >= rpGENERICMATERIALTRACELENGTH)
    {
        *used = rpGENERICMATERIALTRACELENGTH - 1;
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
    RwTexture *landscape = NULL, *landscapeB = NULL, *landscapeG = NULL, *landscapeR = NULL, *mask = NULL;
    RwBool ok = TRUE;
    RwRGBA color;
    RwUInt32 list, count;
    RwChar trace[rpGENERICMATERIALTRACELENGTH];
    RwUInt32 used = 0;

    color.red = color.green = color.blue = color.alpha = 255;
    trace[0] = '\0';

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
                else if (strcmp(name, "landscapeMapA") == 0)
                    slot = &landscape;
                else if (strcmp(name, "landscapeMapB") == 0)
                    slot = &landscapeB;
                else if (strcmp(name, "landscapeMapG") == 0)
                    slot = &landscapeG;
                else if (strcmp(name, "landscapeMapR") == 0)
                    slot = &landscapeR;
                else if (strcmp(name, "landscapeMask") == 0)
                    slot = &mask;
                else if (list == 1 && strcmp(name, "diffuseTex") == 0)
                    slot = &diffuse2;
                else if (list == 1 && strcmp(name, "albedoTex") == 0)
                    slot = &albedo2;
                else if (strcmp(name, "layer0") == 0)
                    slot = &layer;
                else
                    MatFXReportTextureSlot(name);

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

                if (ok && slot != NULL)
                {
                    const RwChar *picture = MatFXIsMissingTexture(*slot) ? NULL : RwTextureGetName(*slot);

                    MatFXAppendTrace(trace, &used, name, (picture != NULL) ? picture : "(missing)");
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
        RwTexture *candidates[] = {diffuse, albedo, baseColor, landscape, landscapeB, landscapeG, landscapeR,
                                   diffuse2, albedo2, layer};
        RwTexture *terrain;
        RwUInt32 i;

        /* A terrain's picture first: the game blends its four layers by their mask into one texture (its archives
           hold them), which is what the ground is painted with. Without one the first layer stands for it, as it does
           for a model whose materials have no such slots at all; a diffuse, albedo or base colour still comes first
           otherwise, and the chunk's own texture stays when none of these is found */
        terrain = MatFXTerrainTexture(landscape, landscapeB, landscapeG, landscapeR, mask);
        if (!MatFXIsMissingTexture(terrain))
        {
            RpMaterialSetTexture(material, terrain);
        }
        else
        {
            for (i = 0; i < sizeof(candidates) / sizeof(candidates[0]); i++)
                if (!MatFXIsMissingTexture(candidates[i]))
                {
                    RpMaterialSetTexture(material, candidates[i]);
                    break;
                }
        }
        RpMaterialSetColor(material, &color);
    }

    MatFXReportDictionary(trace);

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
    if (landscape)
        RwTextureDestroy(landscape);
    if (landscapeB)
        RwTextureDestroy(landscapeB);
    if (landscapeG)
        RwTextureDestroy(landscapeG);
    if (landscapeR)
        RwTextureDestroy(landscapeR);
    if (mask)
        RwTextureDestroy(mask);

    return ok;
}

/* The exporter's five landscape layers (its effect 9): five slots, in the file's own order, and nothing else - the names
   of their textures are in the TEXTURE chunks alone. The order is the blend's: slot 0 weighs red, 1 green, 2 blue, 3 is
   the alpha channel's - the base the others go over - and 4 is the mask (MapViewerCpp's ЧТЕНИЕ_MOD/README.md, and the
   models whose same five sit in the Generic dictionary under landscapeMapR/G/B/A + landscapeMask).
   Each slot is a float (how much of the blend the layer takes, which no reader here uses) and a texture. An empty slot
   keeps its place: the positions are what says which layer is which, not the order of the names that came out.
   The picture is the game's blend of the four by their mask, as the Generic dictionary's five make it; without one, the
   base layer stands for the material. */
#define rpMATFXLAYERSLOTS 5

/* The names of the five slots, once per distinct set: a slot the file leaves empty keeps its place, and a material with no
   mask has no blend to make, so which slot is empty is the whole answer to why a ground came out as one texture. Eight
   distinct sets are enough to name a pack's. */
#define rpMATFXREPORTEDLAYERSETS 8
static void MatFXReportLayerSet(RwTexture *const *layer)
{
    static RwChar reported[rpMATFXREPORTEDLAYERSETS][5 * rpGENERICMATERIALNAMELENGTH];
    static RwUInt32 numReported;
    RwChar set[5 * rpGENERICMATERIALNAMELENGTH];
    RwUInt32 slot;
    RwUInt32 i;
    size_t used = 0;

    set[0] = '\0';
    for (slot = 0; slot < rpMATFXLAYERSLOTS; slot++)
    {
        const RwChar *name = MatFXTextureName(layer[slot]);
        size_t length = (name != NULL) ? strlen(name) : 0;

        if (length > rpGENERICMATERIALNAMELENGTH - 1)
        {
            length = rpGENERICMATERIALNAMELENGTH - 1;
        }

        if (slot != 0)
        {
            set[used++] = ' ';
        }

        if (length == 0)
        {
            set[used++] = '-';
        }
        else
        {
            memcpy(set + used, name, length);
            used += length;
        }

        set[used] = '\0';
    }

    for (i = 0; i < numReported; i++)
    {
        if (strcmp(reported[i], set) == 0)
        {
            return;
        }
    }

    if (numReported >= rpMATFXREPORTEDLAYERSETS)
    {
        return;
    }

    strcpy(reported[numReported++], set);
    fprintf(stderr, "matfx: five layers, R G B A(base) mask: %s\n", set);
}

static RwStream *ReadMatFXLayerMaterial(RwStream *stream, RpMaterial *material)
{
    RwTexture *layer[rpMATFXLAYERSLOTS];
    RwUInt32 slot;

    for (slot = 0; slot < rpMATFXLAYERSLOTS; slot++)
    {
        RwReal param;

        layer[slot] = NULL;

        if (!RwStreamReadReal(stream, &param, sizeof(RwReal)))
        {
            return NULL;
        }
        (void)param; /* how much of the blend the layer takes: the game's blend doesn't use it */

        if (!_rpMatFXStreamReadTexture(stream, &layer[slot]))
        {
            return NULL;
        }
    }

    MatFXReportLayerSet(layer);

    {
        RwTexture *picture = MatFXTerrainTexture(layer[3], layer[2], layer[1], layer[0], layer[4]);

        if (!MatFXIsMissingTexture(picture))
        {
            RpMaterialSetTexture(material, picture);
        }
        else
        {
            /* its base: slot 3, or the first slot that has a texture */
            for (slot = 3; slot < rpMATFXLAYERSLOTS; slot++)
            {
                if (!MatFXIsMissingTexture(layer[slot]))
                {
                    MatFXPromoteTexture(material, layer[slot]);
                    break;
                }
            }

            if (slot >= rpMATFXLAYERSLOTS)
            {
                for (slot = 0; slot < 3; slot++)
                {
                    if (!MatFXIsMissingTexture(layer[slot]))
                    {
                        MatFXPromoteTexture(material, layer[slot]);
                        break;
                    }
                }
            }
        }
    }

    for (slot = 0; slot < rpMATFXLAYERSLOTS; slot++)
    {
        if (layer[slot] != NULL)
        {
            RwTextureDestroy(layer[slot]);
        }
    }

    return stream;
}

/* One of the exporter's effect textures that could stand for a material's picture, and how much it deserves to against
   the others: the smaller the number the better, as MapViewerCpp ranks them (its bump map's first texture is 30, a dual's
   40, an env map's 70, an emissive's 80 and a bump map's normal map 90). Only the best is kept, and only its texture has
   a reference to give back. */
static RwBool TakeMatFXEffectTexture(RwStream *stream, RwInt32 priority, RwTexture **best, RwInt32 *bestPriority)
{
    RwTexture *texture = NULL;

    if (!_rpMatFXStreamReadTexture(stream, &texture))
    {
        return FALSE;
    }

    if (!MatFXIsMissingTexture(texture))
    {
        if (*best == NULL || priority < *bestPriority)
        {
            if (*best != NULL)
            {
                RwTextureDestroy(*best);
            }

            *best = texture;
            *bestPriority = priority;

            return TRUE;
        }
    }

    if (texture != NULL)
    {
        RwTextureDestroy(texture);
    }

    return TRUE;
}

/* The word in the effects' place isn't the exporter's effect number (7 to 10) yet the first slot's type is: the block is
   the exporter's all the same, and the reference reads it without looking at that word at all ((void)effectsType). Said
   once per pair, so a pack whose files write something else there is named rather than guessed at. */
#define rpMATFXREPORTEDEFFECTSWORDS 8
static void MatFXReportEffectsWord(RwInt32 effects, RwInt32 firstSlot)
{
    static RwInt32 reported[rpMATFXREPORTEDEFFECTSWORDS][2];
    static RwUInt32 numReported;
    RwUInt32 i;

    for (i = 0; i < numReported; i++)
    {
        if (reported[i][0] == effects && reported[i][1] == firstSlot)
        {
            return;
        }
    }

    if (numReported >= rpMATFXREPORTEDEFFECTSWORDS)
    {
        return;
    }

    reported[numReported][0] = effects;
    reported[numReported][1] = firstSlot;
    numReported++;
    fprintf(stderr, "matfx: the effects word is %d, which isn't the exporter's, but the first slot is %d - read as "
                    "the exporter's\n", (int)effects, (int)firstSlot);
}

/* A .mod material's shape, once per distinct one: the word in the effects' place, the two slots' types and the picture it
   ended with, or that it ended with none. One line per shape, so an untextured material says which of the places the
   reader knows about it was expecting its picture in, and the file's own names follow it in the "no texture named" lines
   the archives print. */
#define rpMATFXREPORTEDMATERIALS 24
static void MatFXReportMaterial(RwInt32 effects, RwInt32 slot0, RwInt32 slot1, const RpMaterial *material)
{
    static RwChar reported[rpMATFXREPORTEDMATERIALS][rpGENERICMATERIALNAMELENGTH + 32];
    static RwUInt32 numReported;
    RwTexture *texture = RpMaterialGetTexture((RpMaterial *)material);
    const RwChar *name = MatFXTextureName(texture);
    RwChar line[rpGENERICMATERIALNAMELENGTH + 32];
    RwUInt32 i;

    snprintf(line, sizeof(line), "effects %d, slots %d/%d, picture \"%s\"", (int)effects, (int)slot0, (int)slot1,
             (name != NULL) ? name : "(none)");

    for (i = 0; i < numReported; i++)
    {
        if (strcmp(reported[i], line) == 0)
        {
            return;
        }
    }

    if (numReported >= rpMATFXREPORTEDMATERIALS)
    {
        return;
    }

    strcpy(reported[numReported++], line);
    fprintf(stderr, "matfx: a .mod material: %s\n", line);
}

/* What the exporter's effects say about a material, one after the other: its bump, env and dual maps (the SDK's numbering,
   its own layout: every texture behind a present-or-not word), its emissive texture, its shader settings and its five
   landscape layers, or the generic dictionary that stands for the material altogether.
   The material's own picture is what the highest-ranked of these textures is wherever neither the dictionary nor the
   layers gave one, which is what a model whose material chunk says "no texture" has left. */
static RwBool ReadMatFXExtraEffects(RwStream *stream, RwUInt32 end, RpMaterial *material, RwInt32 effects)
{
    RwTexture *best = NULL;
    RwInt32 bestPriority = 0;
    RwBool ok = TRUE;
    RwInt32 types[2] = {-1, -1};
    RwUInt32 slot;

    for (slot = 0; ok && slot < 2; slot++)
    {
        RwInt32 type;

        if (stream->Type.memory.position >= end)
        {
            break;
        }

        if (!RwStreamReadInt32(stream, &type, sizeof(RwInt32)))
        {
            ok = FALSE;
            break;
        }

        types[slot] = type;

        switch (type)
        {
        case 0: /* nothing */
            break;
        case 1: /* its bump map: a coefficient, the base texture, the normal map */
        {
            RwReal coefficient;

            ok = RwStreamReadReal(stream, &coefficient, sizeof(RwReal)) != NULL &&
                 TakeMatFXEffectTexture(stream, 30, &best, &bestPriority) &&
                 TakeMatFXEffectTexture(stream, 90, &best, &bestPriority);
        }
        break;
        case 2: /* its env map: a coefficient, frame-buffer alpha, the texture */
        {
            RwReal coefficient;
            RwInt32 frameBufferAlpha;

            ok = RwStreamReadReal(stream, &coefficient, sizeof(RwReal)) != NULL &&
                 RwStreamReadInt32(stream, &frameBufferAlpha, sizeof(RwInt32)) != NULL &&
                 TakeMatFXEffectTexture(stream, 70, &best, &bestPriority);
        }
        break;
        case 4: /* its dual texture: two blend functions, then the texture */
        {
            RwInt32 blend[2];

            ok = RwStreamReadInt32(stream, blend, sizeof(blend)) != NULL &&
                 TakeMatFXEffectTexture(stream, 40, &best, &bestPriority);
        }
        break;
        case rpMATFXEFFECTEXTRAEMISSIVE: /* its emissive texture: lights, the last thing a picture would come from */
            ok = TakeMatFXEffectTexture(stream, 80, &best, &bestPriority);
            break;
        case rpMATFXEFFECTEXTRASHADER: /* four bytes, two floats and a byte, and no texture among them */
            ok = RwStreamSkip(stream, 13) != NULL;
            break;
        case rpMATFXEFFECTEXTRALAYERS: /* the terrain's five: R, G, B, A(base), mask */
            ok = ReadMatFXLayerMaterial(stream, material) != NULL;
            break;
        case rpMATFXEFFECTEXTRAGENERIC: /* the dictionary that stands for the material's own name and colour */
            ok = ReadGenericMaterial(stream, material);
            break;
        default: /* a number whose data can't be measured, so neither can what follows it */
            MatFXReportExtraEffect(type);
            slot = 2;
            break;
        }
    }

    if (ok && best != NULL)
    {
        MatFXPromoteTexture(material, best);
        RwTextureDestroy(best);
    }
    else if (best != NULL)
    {
        RwTextureDestroy(best);
    }

    MatFXReportMaterial(effects, types[0], types[1], material);

    return ok;
}

/* Not the original's, and must not be read as such: the branch on the first word (7 to 10, the exporter's own effects, see
   ReadMatFXExtraEffects and docs/mod-files.md) was added for mesh/'s .mod models, and its nodes take this function's
   inliner size past the window below, so the bytes it compiles to are no longer the original's. What follows it - the SDK's
   effects, read exactly as before - is still the text the rest of this comment measures; the verdicts below are about that
   arm alone. A pack that wants the original's bytes back deletes the branch and nothing else.
   The SDK arm: accepted as the original's, classes U and T, maintainer 2026-11-20 on #3296 (was FAKEMATCH #2316). libGTASA's rows
   can't tell `if (texture)` from `texture != NULL` (rwnull, below), and VC6 rejects Android's bare form; any 3 to 8
   explicit comparisons give the same bytes (idavc6, below), so which tests are spelled out is open.
   The five texture tests are written `!= NULL` (Android: `if (texture)`) for VC6's inline budget.
   rpmatfx.lib's rpmatfx.obj (the same VC6, the original's code) inlines both MatFXGetData calls of the env map arm and
   calls RpMatFXMaterialSetDualBlendModes, which needs the SDK arm's inliner size to be 515 to 527 (sim.py over the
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
    RwBool extra;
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

    /* not the SDK's: see ReadMatFXExtraEffects. The material keeps no effect.
       The word in the effects' place is the exporter's effect number - 7 to 10 - but the reference never looks at it
       ((void)effectsType): what says whose block this is, is the first slot's type, since the SDK's own effects are 0 to 6
       (rpMATFXEFFECTDUALUVTRANSFORM is 6) and the exporter's are 7 to 10. So a file that wrote something else in that
       word takes this path all the same, and says so once */
    extra = (RwUInt32)flags >= rpMATFXEFFECTEXTRAFIRST && (RwUInt32)flags <= rpMATFXEFFECTEXTRALAST;

    if (!extra && stream->type == rwSTREAMMEMORY && binaryLength > 2 * (RwInt32)sizeof(RwInt32))
    {
        RwUInt32 position = stream->Type.memory.position;
        RwInt32 firstSlot = -1;

        if (RwStreamReadInt32(stream, &firstSlot, sizeof(RwInt32)))
        {
            extra = (RwUInt32)firstSlot >= rpMATFXEFFECTEXTRAFIRST && (RwUInt32)firstSlot <= rpMATFXEFFECTEXTRALAST;

            if (extra)
            {
                MatFXReportEffectsWord((RwInt32)flags, firstSlot);
            }
        }

        stream->Type.memory.position = position;
    }

    if (extra)
    {
        RwUInt32 end;

        if (stream->type != rwSTREAMMEMORY || binaryLength < 2 * (RwInt32)sizeof(RwInt32))
            return RwStreamSkip(stream, binaryLength - sizeof(RwInt32));

        end = stream->Type.memory.position + binaryLength - sizeof(RwInt32);
        if (end > stream->Type.memory.nSize || !ReadMatFXExtraEffects(stream, end, material, (RwInt32)flags))
            return NULL;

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
