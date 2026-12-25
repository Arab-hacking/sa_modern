#include "FileLoader.h"
#include "FileMgr.h"
#include "General.h"  // align4bytes
#include "KeyGen.h"
#include "ModelIndices.h"
#include "SurfaceTable.h"  // MakeVehicleCollision
#include "../Buildings/Building.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColStore.h"
#include "../Collision/Collision.h"
#include "../Collision/CollisionPlugin.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/TimeModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Collision/ColTriangle.h"
#include "../Maths/Quaternion.h"
#include "../Objects/DummyObject.h"
#include "../Objects/Object.h"
#include "../Pipes/PC_PlantsMgr.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/glass.h"
#include "../RwStuff/ClumpLoad.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../RwStuff/handy.h"
#include "../Vehicles/cargen.h"
#include "Pools.h"
#include <math.h>
#include <algorithm>
#include <new>
#include <map>
#include <set>
#include <vector>
#include <stdio.h>
#include <string.h>
// the original's file works out Camera.h and handlingMgr.h's constants at startup (84dcf0-84dd90, #383)
#include "../Vehicles/handlingMgr.h"

// Maths.h's RADTODEG: its parentheses are what LoadCarGenerator needs, and libGTASA's row 1703:16 puts the multiply
// and the divide in one column (was `(pFileCarGen->m_r) * 180.0f / PI`)

#include "../win/osw.h"
#include "../RwStuff/NodeNamePlugin.h"

// The numbers left bare in this file (#4452) are Android's literals too: the "_dam" and "_L0" name suffixes' lengths,
// the collision files' sizes (explained where they're used: the 28 bytes before a CColModelFile, the static_asserts'
// model sizes), name buffers (21 characters for an IDE name and its terminator), the quaternion's 0.05f tolerance for
// an unrotated object and the crossing barrier's 0.43f of PI; model 508 is explained where it's tested

typedef struct
{
    char tag[4];
    int32 size;
} ColTag;

char CFileLoader::ms_line[FILELOADER_LINE_LEN];

static int32 gpRelatedModelInfoIndex;

// CompressTranslationVector is an inline in CompressedFloat.h, as Android's: LoadCollisionModel has it inlined, and its
// out-of-line copy (536e90), which CAutomobile::UpdateMovingCollision calls, sits just before this file's functions

char *CFileLoader::LoadLine(s_native fid)
{
    int32 linePosn;
    char *pLineStart = ms_line;

    if (!CFileMgr::ReadLine(fid, ms_line, FILELOADER_LINE_LEN))
        return NULL;

    for (linePosn = 0; ms_line[linePosn] != '\0'; linePosn++)
    {
        if (ms_line[linePosn] < ' ' || ms_line[linePosn] == ',')
            ms_line[linePosn] = ' ';
    }

    while (*pLineStart <= ' ' && *pLineStart != '\0')
        pLineStart++;

    return pLineStart;
}

char *CFileLoader::LoadLine(uint8 **ppData, int32 &size)
{
    char *pLineStart = (char *)PC_Scratch;
    uint8 *pData = *ppData;

    if (size <= 0 || *pData == '\0')
        return NULL;

    while (size > 0 && *pData != '\n' && *pData != '\0')
    {
        if (*pData < ' ' || *pData == ',')
            *pLineStart = ' ';
        else
            *pLineStart = *pData;
        pLineStart++;
        pData++;
        size--;
    }
    pData++;
    *ppData = pData;
    *pLineStart = '\0';

    pLineStart = (char *)PC_Scratch;
    while (*pLineStart <= ' ' && *pLineStart != '\0')
        pLineStart++;

    return pLineStart;
}

RpClump *CFileLoader::LoadAtomicFile2Return(const char *pFilename)
{
    RwStream *pStream;
    RpClump *pClump = NULL;

    pStream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, pFilename);

    if (RwStreamFindChunk(pStream, rwID_CLUMP, NULL, NULL))
        pClump = RpClumpStreamRead(pStream);

    RwStreamClose(pStream, NULL);

    return pClump;
}

void GetNameAndDamage(const char *pName, char *pObjName, bool &bIsDamageModel)
{
    const char *pChar = pName;  // unused: libGTASA's DWARF (240, pName's value throughout)
    const char *pExtension;  // unused: libGTASA's DWARF declares it here, with no location
    int32 len = (int32)strlen(pName);

    // Fix: PC read before the start of a name shorter than the ending
    if (len >= 4 && pName[len - 4] == '_' && pName[len - 3] == 'd' && pName[len - 2] == 'a' && pName[len - 1] == 'm')
    {
        bIsDamageModel = true;
        strncpy(pObjName, pName, len - 4);
        pObjName[len - 4] = '\0';
    }
    else if (len >= 3 && pName[len - 3] == '_' && (pName[len - 2] == 'L' || pName[len - 2] == 'l') && pName[len - 1] == '0')
    {
        bIsDamageModel = false;
        strncpy(pObjName, pName, len - 3);
        pObjName[len - 3] = '\0';
    }
    else
    {
        bIsDamageModel = false;
        strcpy(pObjName, pName);
    }
}

static bool HasTexture(RpAtomic *pAtomic)
{
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);
    for (int32 i = 0; i < RpGeometryGetNumMaterials(pGeometry); i++)
        if (RpMaterialGetTexture(RpGeometryGetMaterial(pGeometry, i)))
            return true;
    return false;
}

RpAtomic *CFileLoader::SetRelatedModelInfoCB(RpAtomic *pAtomic, void *data)
{
    CAtomicModelInfo *pModelInfo = CModelInfo::GetModelInfo(gpRelatedModelInfoIndex)->AsAtomicModelInfoPtr();
    RpClump *pClump = (RpClump *)data;
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
    RwFrame *pNewFrame;
    char objName[NODE_NAME_SIZE];  // PC: 21, which a 23-character name overran
    bool bDamage;

    GetNameAndDamage(GetFrameNodeName(pFrame), objName, bDamage);

    // Not PC's: some of mesh/'s models have their collision's mesh as a second, untextured atomic. PC takes a clump's
    // last atomic as the model, which would be that one. It's left in the clump, and goes with it
    if (CTxdStore::ms_bArchiveTexturesFirst && !bDamage && pModelInfo->GetRwObject() && !HasTexture(pAtomic))
        return pAtomic;

    CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, NULL);

    if (bDamage)
    {
        CDamageAtomicModelInfo *pDamageInfo = pModelInfo->AsDamageAtomicModelInfoPtr();
        pDamageInfo->SetDamagedAtomic(pAtomic);
    }
    else
    {
        pModelInfo->SetAtomic(pAtomic);

        // Not PC's: what CEntity::GetDrawnBounds has for a model without a collision. The file has a sphere too, but
        // nothing has needed it to be right
        RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);
        RpMorphTarget *pMorphTarget = RpGeometryGetMorphTarget(pGeometry, 0);
        if (HasMadeUpBounds(pModelInfo) && RpGeometryGetNumVertices(pGeometry) > 0 &&
            RpMorphTargetGetVertices(pMorphTarget))
        {
            RwSphere sphere;
            RpMorphTargetCalcBoundingSphere(pMorphTarget, &sphere);
            RpMorphTargetSetBoundingSphere(pMorphTarget, &sphere);
        }
    }

    RpClumpRemoveAtomic(pClump, pAtomic);
    pNewFrame = RwFrameCreate();
    RpAtomicSetFrame(pAtomic, pNewFrame);

    CVisibilityPlugins::SetModelInfoIndex(pAtomic, gpRelatedModelInfoIndex);

    RpGeometry *pGeom;  // unused: libGTASA's DWARF declares it here, with no location

    return pAtomic;
}

bool CFileLoader::LoadAtomicFile(RwStream *pStream, uint32 index)
{
    RpClump *pClump;
    CAtomicModelInfo *pModelInfo = CModelInfo::GetModelInfo(index)->AsAtomicModelInfoPtr();
    bool bIsUpgrade = false;

    if (pModelInfo && pModelInfo->GetIsUpgrade())
    {
        bIsUpgrade = true;
        CVehicleModelInfo::UseCommonVehicleTexDicationary();
    }

    if (RwStreamFindChunk(pStream, rwID_CLUMP, NULL, NULL))
    {
        pClump = RpClumpStreamRead(pStream);

        if (pClump)
        {
            gpRelatedModelInfoIndex = index;
            RpClumpForAllAtomics(pClump, SetRelatedModelInfoCB, pClump);
            RpClumpDestroy(pClump);
        }
        else
        {
            if (bIsUpgrade)
                CVehicleModelInfo::StopUsingCommonVehicleTexDicationary();
            return false;
        }
    }

    if (pModelInfo->GetRwObject() == NULL)
        return false;

    if (bIsUpgrade)
        CVehicleModelInfo::StopUsingCommonVehicleTexDicationary();

    return true;
}

static RpAtomic *ClumpAtomicCloneAndAttach(RpAtomic *atomic, void *pData)
{
    RpClump *pClump = (RpClump *)pData;
    RpAtomic *newAtomic = RpAtomicClone(atomic);
    RwFrame *frame = RpAtomicGetFrame(atomic);

    RpAtomicSetFrame(newAtomic, frame->root);

    RpClumpAddAtomic(pClump, newAtomic);

    return atomic;
}

// Not PC's: a collision for a vehicle whose file has none. PC's vehicles all have theirs in the DFF, and the game crashes
// on one without. A model of mesh/ (.mod) has it in a .cls file (LoadMeshCollisionFile), or nowhere, and then this one
// is made from the model's own size: a box, and two rows of spheres in it, which are what touches the ground and walls
#define MADE_COLLISION_MAX_ROW 8

static RpAtomic *AddVerticesToBoxCB(RpAtomic *pAtomic, void *pData)
{
    CBox *pBox = (CBox *)pData;
    RpMorphTarget *pMorphTarget = RpGeometryGetMorphTarget(RpAtomicGetGeometry(pAtomic), 0);
    const RwV3d *pVertices = RpMorphTargetGetVertices(pMorphTarget);
    RwMatrix *pMatrix = RwFrameGetLTM(RpAtomicGetFrame(pAtomic));

    for (int32 i = 0; pVertices && i < RpGeometryGetNumVertices(RpAtomicGetGeometry(pAtomic)); i++)
    {
        RwV3d point;
        RwV3dTransformPoints(&point, &pVertices[i], 1, pMatrix);
        pBox->m_vecMin.x = MIN(pBox->m_vecMin.x, point.x);
        pBox->m_vecMin.y = MIN(pBox->m_vecMin.y, point.y);
        pBox->m_vecMin.z = MIN(pBox->m_vecMin.z, point.z);
        pBox->m_vecMax.x = MAX(pBox->m_vecMax.x, point.x);
        pBox->m_vecMax.y = MAX(pBox->m_vecMax.y, point.y);
        pBox->m_vecMax.z = MAX(pBox->m_vecMax.z, point.z);
    }
    return pAtomic;
}

static void MakeVehicleCollision(CClumpModelInfo *pModelInfo, RpClump *pClump, uint32 index)
{
    static bool bSaid = false;
    if (!bSaid)
        fprintf(stderr, "bpc: vehicle model %d has no collision in its file: a simple one is made (for others too)\n",
                index);
    bSaid = true;

    CBox box;
    box.m_vecMin = CVector(1000.0f, 1000.0f, 1000.0f);
    box.m_vecMax = CVector(-1000.0f, -1000.0f, -1000.0f);
    RpClumpForAllAtomics(pClump, AddVerticesToBoxCB, &box);
    if (box.m_vecMin.x >= box.m_vecMax.x || box.m_vecMin.y >= box.m_vecMax.y || box.m_vecMin.z >= box.m_vecMax.z)
    {
        box.m_vecMin = CVector(-1.0f, -2.0f, -0.5f);  // no vertices: a small car's
        box.m_vecMax = CVector(1.0f, 2.0f, 0.8f);
    }
    // the lowest third is the wheels', which the suspension holds up
    const float bottom = box.m_vecMin.z + (box.m_vecMax.z - box.m_vecMin.z) / 3.0f;
    const CVector centre((box.m_vecMin.x + box.m_vecMax.x) / 2.0f, (box.m_vecMin.y + box.m_vecMax.y) / 2.0f,
                         (bottom + box.m_vecMax.z) / 2.0f);
    const CVector half(box.m_vecMax.x - centre.x, box.m_vecMax.y - centre.y, box.m_vecMax.z - centre.z);
    const float radius = MIN(MIN(half.x / 2.0f, half.y), half.z);
    const int32 row = MIN((int32)(half.y / radius) + 1, MADE_COLLISION_MAX_ROW);

    CColModel *pColModel = new CColModel;
    pColModel->AllocateData(row * 2, 1, 0, 0, 0, false);
    CCollisionData *pColData = pColModel->GetCollisionData();
    for (int32 i = 0; i < row * 2; i++)
    {
        const float along = row > 1 ? (i / 2) / (float)(row - 1) * 2.0f - 1.0f : 0.0f;
        const CVector posn(centre.x + (i & 1 ? half.x - radius : radius - half.x), centre.y + along * (half.y - radius),
                           bottom + radius);
        pColData->m_pSphereArray[i].Set(radius, posn, SURFACE_TYPE_CAR, 0, 0xff);
    }
    pColData->m_pBoxArray[0].Set(CVector(box.m_vecMin.x, box.m_vecMin.y, bottom), box.m_vecMax, SURFACE_TYPE_CAR, 0, 0xff);
    pColModel->GetBoundBox() = box;
    const CVector size = box.m_vecMax - box.m_vecMin;
    pColModel->SetBoundOffset((box.m_vecMin + box.m_vecMax) * 0.5f);
    pColModel->SetBoundRadius(size.Magnitude() / 2.0f);
    pColModel->m_hasCollisionVolumes = true;
    pColModel->MakeMultipleAlloc();
    pModelInfo->SetColModel(pColModel, true);
    pModelInfo->SetCollisionWasStreamedWithModel(true);
}

bool CFileLoader::LoadClumpFile(RwStream *pStream, uint32 index)
{
    CClumpModelInfo *pModelInfo = (CClumpModelInfo *)CModelInfo::GetModelInfo(index);
    RpClump *pClump;
    bool bIsVehicle = pModelInfo->GetModelType() == MI_TYPE_VEHICLE;

    if (pModelInfo->GetHasComplexHierarchy())
    {
        RpClump *pRootClump = RpClumpCreate();
        RwFrame *pRootFrame = RwFrameCreate();

        RpClumpSetFrame(pRootClump, pRootFrame);

        while (RwStreamFindChunk(pStream, rwID_CLUMP, NULL, NULL))
        {
            pClump = RpClumpStreamRead(pStream);

            if (pClump == NULL)
                return false;

            RwFrame *pNewFrame = _rwFrameCloneAndLinkClones(RpClumpGetFrame(pClump));
            RwFrameAddChild(pRootFrame, pNewFrame);
            RpClumpForAllAtomics(pClump, ClumpAtomicCloneAndAttach, pRootClump);

            RpClumpDestroy(pClump);
        }

        pModelInfo->SetClump(pRootClump);
    }
    else
    {
        if (!RwStreamFindChunk(pStream, rwID_CLUMP, NULL, NULL))
            return false;

        if (bIsVehicle)
        {
            CCollisionPlugin::SetModelInfo(pModelInfo);
            CVehicleModelInfo::UseCommonVehicleTexDicationary();
        }

        pClump = RpClumpStreamRead(pStream);

        if (bIsVehicle)
        {
            CCollisionPlugin::SetModelInfo(NULL);
            CVehicleModelInfo::StopUsingCommonVehicleTexDicationary();
        }

        if (pClump)
        {
            if (bIsVehicle && !pModelInfo->HasColModel())
                MakeVehicleCollision(pModelInfo, pClump, index);

            // Not PC's: a ped's hit spheres are made from its bones, and the game crashed on one with none
            if (pModelInfo->GetModelType() == MI_TYPE_PED &&
                (!IsClumpSkinned(pClump) || GetAnimHierarchyFromClump(pClump) == NULL))
            {
                fprintf(stderr, "ped model %d has no skin or skeleton: not used\n", index);
                RpClumpDestroy(pClump);
                return false;
            }
            pModelInfo->SetClump(pClump);

            // model 508, the Journey in vehicles.ide (model ids stay numbers for now)
            if (index == 508)
                ((CVehicleModelInfo *)pModelInfo)->SetNumberOfDoors(2);
        }
        else
            return false;
    }

    return true;
}

bool CFileLoader::StartLoadClumpFile(RwStream *pStream, uint32 index)
{
    RpClump *pClump;
    bool rt;
    bool bIsVehicle = CModelInfo::GetModelInfo(index)->GetModelType() == MI_TYPE_VEHICLE;

    if (RwStreamFindChunk(pStream, rwID_CLUMP, NULL, NULL))
    {
        if (bIsVehicle)
            CVehicleModelInfo::UseCommonVehicleTexDicationary();

        rt = RpClumpGtaStreamRead1(pStream);

        if (bIsVehicle)
            CVehicleModelInfo::StopUsingCommonVehicleTexDicationary();

        return rt;
    }

    return false;
}

bool CFileLoader::FinishLoadClumpFile(RwStream *pStream, uint32 index)
{
    bool bIsVehicle = CModelInfo::GetModelInfo(index)->GetModelType() == MI_TYPE_VEHICLE;
    RpClump *pClump;

    if (bIsVehicle)
        CVehicleModelInfo::UseCommonVehicleTexDicationary();

    pClump = RpClumpGtaStreamRead2(pStream);

    if (bIsVehicle)
        CVehicleModelInfo::StopUsingCommonVehicleTexDicationary();

    if (pClump)
    {
        CClumpModelInfo *pModel = (CClumpModelInfo *)CModelInfo::GetModelInfo(index);
        pModel->SetClump(pClump);
        return true;
    }

    return false;
}

// iCollType below: the version of a collision file's record, from its tag
enum
{
    COLLTYPE1,
    COLLTYPE2,
    COLLTYPE3,
    COLLTYPE4,
};

bool CFileLoader::LoadCollisionFile(uint8 *pBuffer, uint32 size, uint16 level)
{
    ColTag tag;
    CBaseModelInfo *pModel = NULL;
    char colModelName[24];
    int32 index;
    int32 iCollType;

    while (size > 8)  // a ColTag (the tag and the record's size)
    {
        memcpy(&tag, pBuffer, sizeof(ColTag));
        pBuffer += sizeof(ColTag);
        size -= sizeof(ColTag);

        switch (*(uint32 *)tag.tag)
        {
        case COL_FILE_TAG_COLL:
            iCollType = COLLTYPE1;
            break;
        case COL_FILE_TAG_COL2:
            iCollType = COLLTYPE2;
            break;
        case COL_FILE_TAG_COL3:
            iCollType = COLLTYPE3;
            break;
        case COL_FILE_TAG_COL4:
            iCollType = COLLTYPE4;
            break;
        default:
            return true;
        }

        // after the tag: the model's name (22 bytes) and its index (a uint16), 24 bytes the tag's size counts
        memcpy(colModelName, pBuffer, COL_FILE_NAME_LENGTH);
        // libGTASA's DWARF has `uint16 index16` here (line 680, no location; Android's `uint16 index16 = *(uint16
        // *)(pBuffer + 22); pBuffer += 24;`, row 680:20) and leaves `index` (648) unused. PC's bytes rule it out
        // (RV): PC steps pBuffer by 22 and 2 around a movzx into an int and compares signed (jge); index16 gives a
        // 16-bit unsigned compare
        pBuffer += COL_FILE_NAME_LENGTH;
        index = *(uint16 *)pBuffer;
        pBuffer += 2;
        size -= COL_FILE_HEADER_SIZE;

        if (index < NUM_MODEL_INFOS)
            pModel = CModelInfo::GetModelInfo(index);

        if (pModel == NULL || pModel->GetHashKey() != CKeyGen::GetUppercaseKey(colModelName))
            // PC looked from the slot's first model to its last, which is where LoadCollisionFileFirstTime's one is
            pModel = CModelInfo::GetModelInfoFromHashKey(CKeyGen::GetUppercaseKey(colModelName), &index);

        // not PC's: a model of mesh/'s archives keeps the collision of theirs (LoadMeshCollisionFile)
        if (pModel && !HasMeshCollision(index))
        {
            if (pModel->DoesItOwnTheColModel())
            {
                CColModel *pColModel;
                if (!pModel->HasColModel())
                {
                    pColModel = new CColModel;
                    pModel->SetColModel(pColModel, true);
                }
                else
                    pColModel = &pModel->GetColModel();

                switch (iCollType)
                {
                case COLLTYPE1:
                    LoadCollisionModel(pBuffer, *pColModel, colModelName);
                    break;
                case COLLTYPE2:
                    LoadCollisionModelVer2(pBuffer, tag.size - COL_FILE_HEADER_SIZE, *pColModel, colModelName);
                    break;
                case COLLTYPE3:
                    LoadCollisionModelVer3(pBuffer, tag.size - COL_FILE_HEADER_SIZE, *pColModel, colModelName);
                    break;
                case COLLTYPE4:
                    LoadCollisionModelVer4(pBuffer, tag.size - COL_FILE_HEADER_SIZE, *pColModel, colModelName);
                    break;
                }

                pColModel->SetLevel(level);

                if (pModel->GetModelType() == MI_TYPE_ATOMIC)
                    CPlantMgr::SetPlantFriendlyFlagInAtomicMI((CAtomicModelInfo *)pModel);
            }
        }

        pBuffer += tag.size - COL_FILE_HEADER_SIZE;
        size -= tag.size - COL_FILE_HEADER_SIZE;
    }

    return true;
}

// Not PC's: the collisions of mesh/'s archives, .cls files. They're records like a .COL's (a tag, the size of what
// follows it, the model's name), with zeros between them or not, of four kinds:
//   CLST  as COL3, with a header of its own: the sphere before the box, and no shadow mesh
//   COL3  the game's own, whose shadow mesh isn't read
//   CLSF  as COLL, with the box before the sphere, or a kind with boxes or triangles only
//   COLL  the game's own
// The names are the models' only link: there's no index. Every offset, count and index is tested, as the files aren't
// the game's. Real names unknown
#define CLS_FILE_TAG_CLST 0x54534C43  // "CLST"
#define CLS_FILE_TAG_CLSF 0x46534C43  // "CLSF"
#define CLS_NAME_LENGTH 24  // 20 with CLS_NAME_MARK after them
#define CLS_NAME_MARK "CED2"
#define CLS_HEADER_SIZE (sizeof(ColTag) + CLS_NAME_LENGTH)  // where the model starts in the record
#define CLS_ARRAY_BASE 4  // the arrays' offsets are from here in the record, as in the game's own
#define CLST_MODEL_SIZE 72  // the model without its arrays
#define COL3_MODEL_SIZE 88
#define COL_BOUNDS_SIZE 40
#define CLS_FLAG_SECTIONS 8
#define CLS_SPHERE_SIZE 20
#define CLS_BOX_SIZE 28
#define CLS_VERTEX_SIZE 6
#define CLS_TRIANGLE_SIZE 8
#define CLS_SECTION_SIZE 28
#define COLL_VERTEX_SIZE 12
#define COLL_TRIANGLE_SIZE 16
#define NUM_OLD_ARRAYS 5  // COLL's spheres, lines, boxes, vertices and triangles
#define CLS_MAX_COORD 100000.0f  // no map is this big
#define CLS_BOUNDS_MARGIN 0.05f  // so that a flat model's box isn't
// CCollision::ProcessColModels has room for a model's spheres and its wheels' disks
#define CLS_MAX_SPHERES (MAX_COLMODEL_TEST_SPHERES - 16)

struct MeshCollisionShape
{
    std::vector<CColSphere> spheres;
    std::vector<CColBox> boxes;
    std::vector<CollisionVector> vertices;
    std::vector<CColTriangle> triangles;
    std::vector<CColModelSection> sections;
};

template <class T>
static T ReadAs(const uint8 *p)
{
    T value;
    memcpy(&value, p, sizeof(T));
    return value;
}

// false for a NaN too
static bool ReadFloats(const uint8 *p, int32 num, float *pFloats)
{
    memcpy(pFloats, p, num * sizeof(float));
    for (int32 i = 0; i < num; i++)
        if (!(fabsf(pFloats[i]) <= CLS_MAX_COORD))
            return false;
    return true;
}

static bool ArrayFits(uint32 size, uint32 posn, uint32 num, uint32 stride)
{
    return posn <= size && num <= (size - posn) / stride;
}

// the surfaces the game doesn't have have no friction or sounds of their own here
static uint8 GetKnownSurface(uint8 surface)
{
    return surface < NUM_SURFACE_TYPES ? surface : SURFACE_TYPE_DEFAULT;
}

// Real names unknown, both
static void AddToBox(CBox &box, const CVector &min, const CVector &max)
{
    box.m_vecMin = CVector(MIN(box.m_vecMin.x, min.x), MIN(box.m_vecMin.y, min.y), MIN(box.m_vecMin.z, min.z));
    box.m_vecMax = CVector(MAX(box.m_vecMax.x, max.x), MAX(box.m_vecMax.y, max.y), MAX(box.m_vecMax.z, max.z));
}

static void AddToBox(CBox &box, const CVector &point)
{
    AddToBox(box, point, point);
}

// from the point to the box's furthest corner. Real name unknown
static float GetRadiusOfBox(const CBox &box, const CVector &centre)
{
    return CVector(MAX(box.m_vecMax.x - centre.x, centre.x - box.m_vecMin.x),
                   MAX(box.m_vecMax.y - centre.y, centre.y - box.m_vecMin.y),
                   MAX(box.m_vecMax.z - centre.z, centre.z - box.m_vecMin.z))
        .Magnitude();
}

static bool ReadColSphere(const uint8 *p, bool bRadiusFirst, std::vector<CColSphere> &spheres)
{
    float f[4];
    if (!ReadFloats(p, 4, f) || f[bRadiusFirst ? 0 : 3] < 0.0f)
        return false;
    CColSphere sphere;
    if (bRadiusFirst)
        sphere.Set(f[0], CVector(f[1], f[2], f[3]), GetKnownSurface(p[16]), p[17], p[19]);
    else
        sphere.Set(f[3], CVector(f[0], f[1], f[2]), GetKnownSurface(p[16]), p[17], p[18]);
    if (spheres.size() < CLS_MAX_SPHERES)
        spheres.push_back(sphere);
    return true;
}

static bool ReadColBox(const uint8 *p, bool bOldLighting, std::vector<CColBox> &boxes)
{
    float f[6];
    if (!ReadFloats(p, 6, f))
        return false;
    CColBox box;
    box.Set(CVector(MIN(f[0], f[3]), MIN(f[1], f[4]), MIN(f[2], f[5])),
            CVector(MAX(f[0], f[3]), MAX(f[1], f[4]), MAX(f[2], f[5])), GetKnownSurface(p[24]), p[25],
            bOldLighting ? p[27] : p[26]);
    boxes.push_back(box);
    return true;
}

// CLST and COL3: the arrays are where their offsets say, so a wrong sphere, box or triangle is left out alone: without
// the rest of its model there'd be nothing to stand on
static bool ReadMeshShape(const uint8 *pRecord, uint32 size, uint32 modelSize, MeshCollisionShape &shape)
{
    const uint8 *pModel = pRecord + CLS_HEADER_SIZE;
    const uint32 first = CLS_HEADER_SIZE + modelSize;
    const int32 numSpheres = ReadAs<int16>(pModel + 0x28);
    const int32 numBoxes = ReadAs<int16>(pModel + 0x2a);
    const int32 numTriangles = ReadAs<int16>(pModel + 0x2c);
    const uint32 sphereOffset = ReadAs<uint32>(pModel + 0x34);
    const uint32 boxOffset = ReadAs<uint32>(pModel + 0x38);
    const uint32 vertexOffset = ReadAs<uint32>(pModel + 0x40);
    const uint32 triangleOffset = ReadAs<uint32>(pModel + 0x44);
    int32 i;

    if (numSpheres < 0 || numBoxes < 0 || numTriangles < 0 || sphereOffset > size || boxOffset > size ||
        vertexOffset > size || triangleOffset > size)
        return false;

    const uint32 spheres = sphereOffset + CLS_ARRAY_BASE;
    if (numSpheres && (spheres < first || !ArrayFits(size, spheres, numSpheres, CLS_SPHERE_SIZE)))
        return false;
    for (i = 0; i < numSpheres; i++)
        ReadColSphere(pRecord + spheres + i * CLS_SPHERE_SIZE, false, shape.spheres);

    const uint32 boxes = boxOffset + CLS_ARRAY_BASE;
    if (numBoxes && (boxes < first || !ArrayFits(size, boxes, numBoxes, CLS_BOX_SIZE)))
        return false;
    for (i = 0; i < numBoxes; i++)
        ReadColBox(pRecord + boxes + i * CLS_BOX_SIZE, false, shape.boxes);

    if (numTriangles == 0)
        return true;
    const uint32 vertices = vertexOffset + CLS_ARRAY_BASE;
    const uint32 triangles = triangleOffset + CLS_ARRAY_BASE;
    if (vertices < first || triangles < first || !ArrayFits(size, triangles, numTriangles, CLS_TRIANGLE_SIZE))
        return false;
    if (vertices > size)
        return false;
    // how many vertices there are the file doesn't say
    const uint32 maxVertices = ((vertices < triangles ? triangles : size) - vertices) / CLS_VERTEX_SIZE;
    uint32 numVertices = 0;
    for (i = 0; i < numTriangles; i++)
    {
        const uint8 *p = pRecord + triangles + i * CLS_TRIANGLE_SIZE;
        CColTriangle triangle;
        triangle.Set(ReadAs<uint16>(p), ReadAs<uint16>(p + 2), ReadAs<uint16>(p + 4), GetKnownSurface(p[6]), p[7]);
        const uint32 last = MAX(MAX(triangle.m_nIndex1, triangle.m_nIndex2), triangle.m_nIndex3);
        if (last >= maxVertices || last >= 0xffff)  // CCollisionData::Copy counts them in 16 bits
            continue;
        numVertices = MAX(numVertices, last + 1);
        shape.triangles.push_back(triangle);
    }
    for (i = 0; i < (int32)numVertices; i++)
    {
        CollisionVector vertex;
        DecompressFileCollisionVector(vertex, ReadAs<FileCollisionVector>(pRecord + vertices + i * CLS_VERTEX_SIZE));
        shape.vertices.push_back(vertex);
    }
    if ((int32)shape.triangles.size() != numTriangles)
        return true;  // the groups count those left out

    // the groups of triangles go backwards from their number, which is just before the triangles. The game does without
    // them if they aren't right, only slower
    if (!(ReadAs<uint32>(pModel + 0x30) & CLS_FLAG_SECTIONS) || triangles < first + sizeof(int32))
        return true;
    const uint32 countPosn = triangles - sizeof(int32);
    const uint32 numSections = ReadAs<uint32>(pRecord + countPosn);
    if (numSections == 0 || numSections > (countPosn - first) / CLS_SECTION_SIZE)
        return true;
    std::vector<bool> isInSection(numTriangles, false);
    for (i = 0; i < (int32)numSections; i++)
    {
        CColModelSection section = ReadAs<CColModelSection>(pRecord + countPosn - (i + 1) * CLS_SECTION_SIZE);
        if (section.startIndex < 0 || section.endIndex >= numTriangles)
        {
            shape.sections.clear();
            return true;
        }
        // a triangle outside of its group's box would never be hit
        for (int32 j = section.startIndex; j <= section.endIndex; j++)
        {
            const CColTriangle &triangle = shape.triangles[j];
            AddToBox(section.bb, shape.vertices[triangle.m_nIndex1]);
            AddToBox(section.bb, shape.vertices[triangle.m_nIndex2]);
            AddToBox(section.bb, shape.vertices[triangle.m_nIndex3]);
            isInSection[j] = true;
        }
        shape.sections.push_back(section);
    }
    if (std::find(isInSection.begin(), isInSection.end(), false) != isInSection.end())
        shape.sections.clear();
    return true;
}

// COLL's vertices and triangles
static bool ReadOldMesh(const uint8 *pVertices, uint32 numVertices, const uint8 *pTriangles, uint32 numTriangles,
                        MeshCollisionShape &shape)
{
    uint32 i;

    if (numVertices > 0xffff || numTriangles > 0x7fff)
        return false;
    for (i = 0; i < numVertices; i++)
    {
        float f[3];
        if (!ReadFloats(pVertices + i * COLL_VERTEX_SIZE, 3, f))
            return false;
        shape.vertices.push_back(CVector(f[0], f[1], f[2]));
    }
    for (i = 0; i < numTriangles; i++)
    {
        const uint8 *p = pTriangles + i * COLL_TRIANGLE_SIZE;
        const uint32 a = ReadAs<uint32>(p), b = ReadAs<uint32>(p + 4), c = ReadAs<uint32>(p + 8);
        if (a >= numVertices || b >= numVertices || c >= numVertices)
            return false;
        CColTriangle triangle;
        triangle.Set(a, b, c, GetKnownSurface(p[12]), p[15]);
        shape.triangles.push_back(triangle);
    }
    return true;
}

// COLL: each array after its number of items: spheres, lines (not used), boxes, vertices, triangles
static bool ReadOldShape(const uint8 *pRecord, uint32 size, MeshCollisionShape &shape)
{
    static const uint32 strides[NUM_OLD_ARRAYS] = {CLS_SPHERE_SIZE, 2 * sizeof(CVector), CLS_BOX_SIZE,
                                                   COLL_VERTEX_SIZE, COLL_TRIANGLE_SIZE};
    uint32 num[NUM_OLD_ARRAYS];
    uint32 posns[NUM_OLD_ARRAYS];
    uint32 posn = CLS_HEADER_SIZE + COL_BOUNDS_SIZE;
    uint32 i;

    for (i = 0; i < NUM_OLD_ARRAYS; i++)
    {
        if (size - posn < sizeof(uint32))
            return false;
        num[i] = ReadAs<uint32>(pRecord + posn);
        posns[i] = posn += sizeof(uint32);
        if (!ArrayFits(size, posn, num[i], strides[i]))
            return false;
        posn += num[i] * strides[i];
    }
    // more after the end is another kind of record
    for (; posn < size; posn++)
        if (pRecord[posn] != 0)
            return false;
    if (num[2] > 0x7fff)
        return false;

    for (i = 0; i < num[0]; i++)
        if (!ReadColSphere(pRecord + posns[0] + i * CLS_SPHERE_SIZE, true, shape.spheres))
            return false;
    for (i = 0; i < num[2]; i++)
        if (!ReadColBox(pRecord + posns[2] + i * CLS_BOX_SIZE, true, shape.boxes))
            return false;
    return ReadOldMesh(pRecord + posns[3], num[3], pRecord + posns[4], num[4], shape);
}

// CLSF's other kind: after two numbers that are 0, the number of boxes and the boxes, or 0 and the number of triangles,
// then the vertices, a list that isn't known, and the triangles at the record's end
static bool ReadShortShape(const uint8 *pRecord, uint32 size, MeshCollisionShape &shape)
{
    const uint32 counts = CLS_HEADER_SIZE + COL_BOUNDS_SIZE + 2 * sizeof(uint32);
    uint32 i;

    if (size < counts + sizeof(uint32) || ReadAs<uint32>(pRecord + counts - 8) || ReadAs<uint32>(pRecord + counts - 4))
        return false;
    const uint32 numBoxes = ReadAs<uint32>(pRecord + counts);
    if (numBoxes)
    {
        if (numBoxes > 0x7fff || !ArrayFits(size, counts + sizeof(uint32), numBoxes, CLS_BOX_SIZE))
            return false;
        for (i = 0; i < numBoxes; i++)
            if (!ReadColBox(pRecord + counts + sizeof(uint32) + i * CLS_BOX_SIZE, true, shape.boxes))
                return false;
        return true;
    }
    if (size < counts + 2 * sizeof(uint32))
        return true;  // nothing in it
    const uint32 numTriangles = ReadAs<uint32>(pRecord + counts + sizeof(uint32));
    const uint32 vertices = counts + 2 * sizeof(uint32);
    if (!ArrayFits(size, vertices, numTriangles, COLL_TRIANGLE_SIZE))
        return false;
    const uint32 triangles = size - numTriangles * COLL_TRIANGLE_SIZE;
    uint32 lastVertex = 0;
    for (i = 0; i < numTriangles * 3; i++)
        lastVertex = MAX(lastVertex, ReadAs<uint32>(pRecord + triangles + i / 3 * COLL_TRIANGLE_SIZE + i % 3 * 4));
    if (numTriangles == 0)
        return true;
    if (lastVertex >= 0xffff || !ArrayFits(triangles, vertices, lastVertex + 1, COLL_VERTEX_SIZE))
        return false;
    return ReadOldMesh(pRecord + vertices, lastVertex + 1, pRecord + triangles, numTriangles, shape);
}

// The collision of a whole record, tag and all, into a model that has no volumes. False, and the model is as it was, if
// the record can't be used
static bool ReadMeshCollision(const uint8 *pRecord, uint32 size, CColModel &colModel)
{
    const uint32 tag = ReadAs<uint32>(pRecord);
    const bool bSphereFirst = tag == CLS_FILE_TAG_CLST || tag == COL_FILE_TAG_COLL;
    MeshCollisionShape shape;
    float f[COL_BOUNDS_SIZE / sizeof(float)];
    bool rt;

    const uint32 modelSize = tag == CLS_FILE_TAG_CLST ? CLST_MODEL_SIZE
                             : tag == COL_FILE_TAG_COL3 ? COL3_MODEL_SIZE
                                                        : COL_BOUNDS_SIZE;
    if (size < CLS_HEADER_SIZE + modelSize)
        return false;
    const bool bNumbers = ReadFloats(pRecord + CLS_HEADER_SIZE, COL_BOUNDS_SIZE / sizeof(float), f);
    // the sphere is the centre and the radius, but COLL's the radius and the centre
    const float *pSphere = bSphereFirst ? f : f + 6;
    const float *pBox = bSphereFirst ? f + 4 : f;
    const float radius = tag == COL_FILE_TAG_COLL ? pSphere[0] : pSphere[3];
    const float *pCentre = tag == COL_FILE_TAG_COLL ? pSphere + 1 : pSphere;
    const bool bBounds =
        bNumbers && radius > 0.0f && pBox[0] <= pBox[3] && pBox[1] <= pBox[4] && pBox[2] <= pBox[5];

    if (tag == CLS_FILE_TAG_CLST || tag == COL_FILE_TAG_COL3)
    {
        rt = ReadMeshShape(pRecord, size, modelSize, shape);
    }
    else
    {
        rt = ReadOldShape(pRecord, size, shape);
        if (!rt && tag == CLS_FILE_TAG_CLSF)
        {
            shape = MeshCollisionShape();
            rt = ReadShortShape(pRecord, size, shape);
        }
    }
    if (!rt)
        return false;

    const bool bVolumes = !shape.spheres.empty() || !shape.boxes.empty() || !shape.triangles.empty();
    if (!bBounds && !bVolumes)
        return false;

    // The record's bounds, with all that's in it: what's outside of them would never be hit
    CBox box;
    CVector centre;
    float boundRadius = 0.0f;
    if (bBounds)
    {
        box.Set(CVector(pBox[0], pBox[1], pBox[2]), CVector(pBox[3], pBox[4], pBox[5]));
        centre = CVector(pCentre[0], pCentre[1], pCentre[2]);
        boundRadius = radius;
    }
    else
    {
        const CVector first = !shape.spheres.empty() ? shape.spheres[0].m_vecCentre
                              : !shape.boxes.empty() ? shape.boxes[0].m_vecMin
                                                     : shape.vertices[shape.triangles[0].m_nIndex1];
        box.Set(first, first);
    }
    if (bVolumes)
    {
        const CVector margin(CLS_BOUNDS_MARGIN, CLS_BOUNDS_MARGIN, CLS_BOUNDS_MARGIN);
        const CBox fileBox = box;
        uint32 i;
        for (i = 0; i < shape.spheres.size(); i++)
        {
            const float r = shape.spheres[i].m_fRadius;
            AddToBox(box, shape.spheres[i].m_vecCentre - CVector(r, r, r) - margin,
                     shape.spheres[i].m_vecCentre + CVector(r, r, r) + margin);
        }
        for (i = 0; i < shape.boxes.size(); i++)
            AddToBox(box, shape.boxes[i].m_vecMin - margin, shape.boxes[i].m_vecMax + margin);
        for (i = 0; i < shape.triangles.size(); i++)
        {
            const uint16 indices[3] = {shape.triangles[i].m_nIndex1, shape.triangles[i].m_nIndex2,
                                       shape.triangles[i].m_nIndex3};
            for (int32 j = 0; j < 3; j++)
                AddToBox(box, shape.vertices[indices[j]] - margin, shape.vertices[indices[j]] + margin);
        }
        if (!bBounds)
            centre = (box.m_vecMin + box.m_vecMax) * 0.5f;
        if (!bBounds || (box.m_vecMin - fileBox.m_vecMin).MagnitudeSqr() > 0.0f ||
            (box.m_vecMax - fileBox.m_vecMax).MagnitudeSqr() > 0.0f)
            boundRadius = MAX(boundRadius, GetRadiusOfBox(box, centre));
    }
    colModel.SetBoundRadius(boundRadius);
    colModel.SetBoundOffset(centre);
    colModel.GetBoundBox() = box;
    colModel.m_hasCollisionVolumes = bVolumes;
    if (!colModel.m_hasCollisionVolumes)
        return true;

    // one allocation, as LoadCollisionModelVer3's: the sections and their number just before the triangles
    const uint32 spheres = sizeof(CCollisionData);
    const uint32 boxes = spheres + shape.spheres.size() * sizeof(CColSphere);
    const uint32 vertices = boxes + shape.boxes.size() * sizeof(CColBox);
    const uint32 sections = align4bytes(vertices + shape.vertices.size() * sizeof(CollisionVector));
    const uint32 triangles = sections + shape.sections.size() * sizeof(CColModelSection) + sizeof(int32);
    colModel.AllocateData(triangles + shape.triangles.size() * sizeof(CColTriangle));
    uint8 *pData = (uint8 *)colModel.m_pColData;
    CCollisionData *pColData = new (pData) CCollisionData;
    if (!shape.spheres.empty())
    {
        pColData->m_nNoOfSpheres = shape.spheres.size();
        pColData->m_pSphereArray = (CColSphere *)(pData + spheres);
        memcpy((void *)pColData->m_pSphereArray, &shape.spheres[0], shape.spheres.size() * sizeof(CColSphere));
    }
    if (!shape.boxes.empty())
    {
        pColData->m_nNoOfBoxes = shape.boxes.size();
        pColData->m_pBoxArray = (CColBox *)(pData + boxes);
        memcpy((void *)pColData->m_pBoxArray, &shape.boxes[0], shape.boxes.size() * sizeof(CColBox));
    }
    if (!shape.triangles.empty())
    {
        pColData->m_nNoOfTriangles = shape.triangles.size();
        pColData->m_pTriCompressedVectorArray = (CollisionVector *)(pData + vertices);
        memcpy((void *)pColData->m_pTriCompressedVectorArray, &shape.vertices[0],
               shape.vertices.size() * sizeof(CollisionVector));
        pColData->m_pTriangleArray = (CColTriangle *)(pData + triangles);
        memcpy(pColData->m_pTriangleArray, &shape.triangles[0], shape.triangles.size() * sizeof(CColTriangle));
        pColData->m_useColModelSections = !shape.sections.empty();
        ((int32 *)pColData->m_pTriangleArray)[-1] = shape.sections.size();
        for (uint32 i = 0; i < shape.sections.size(); i++)
            memcpy((void *)&pColData->GetColModelSection(i), &shape.sections[i], sizeof(CColModelSection));
    }
    return true;
}

// the models with a collision of a .cls file
static std::vector<bool> IsMeshCollision;
// the models a .cls can have the collision of, while the files are read
static std::multimap<uint32, int32> MeshModelsByKey;
static int32 NumMeshRecords, NumMeshModels, NumMeshVehicles, NumEmptyMeshRecords, NumBadMeshRecords, NumMeshNoModel;
static int32 MeshCollisionBytes;

// A name both games have is the archives' model's, so only a model with a file of mesh/ or one of common.bpc's gets a
// collision here
static void FindMeshModels()
{
    IsMeshCollision.resize(NUM_MODEL_INFOS, false);
    for (int32 i = 0; i < NUM_MODEL_INFOS; i++)
    {
        CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(i);
        if (pModelInfo && pModelInfo->GetModelType() != MI_TYPE_PED &&  // whose collision is one for all
            (CStreaming::IsFileFromMesh(i) || CModelInfo::IsCommonModel(i)))
            MeshModelsByKey.insert(std::pair<const uint32, int32>(pModelInfo->GetHashKey(), i));
    }
}

bool CFileLoader::HasMeshCollision(int32 index)
{
    return index >= 0 && index < (int32)IsMeshCollision.size() && IsMeshCollision[index];
}

// The model's collision from its record. It stays in memory for good, as in the game the files come from: a file is one
// for a whole archive, whose models stand all over the map, and one that wasn't loaded in time was a hole in the ground
static void AddMeshCollision(const uint8 *pRecord, uint32 size, int32 index)
{
    CBaseModelInfo *pModel = CModelInfo::GetModelInfo(index);
    const bool bVehicle = pModel->GetModelType() == MI_TYPE_VEHICLE;
    const bool bFromMesh = IsMeshCollision[index];

    if (bVehicle && (pModel->HasColModel() || !CStreaming::IsFileFromMesh(index)))
        return;
    // The first of a name that has something to hit is the one used: a file can have an empty one of a model whose own
    // is in another file. A col file of the game's own can have one of the name too, which doesn't count
    if (bFromMesh && pModel->GetColModel().m_hasCollisionVolumes)
        return;

    // A record with nothing in it, or one whose shapes couldn't be read, leaves the model's own collision (the game's
    // col file, or the one made from the model's mesh) as it is: an empty one installed here would make HasColModel()
    // true, and the model would be drawn with nothing to stand on. The first of a name that has something to hit is the
    // one used, so a full record of the same name later still gets in
    CColModel *pColModel = new CColModel;
    if (!ReadMeshCollision(pRecord, size, *pColModel) || !pColModel->m_hasCollisionVolumes)
    {
        delete pColModel;
        return;
    }
    if (bVehicle)
    {
        // without spheres nothing of it touches the ground or walls: LoadClumpFile makes one with them
        if (pColModel->GetCollisionData() == NULL || pColModel->GetCollisionData()->m_nNoOfSpheres == 0)
        {
            delete pColModel;
            return;
        }
        pColModel->GetCollisionData()->m_useColModelSections = false;  // which the copy hasn't
        pColModel->MakeMultipleAlloc();  // for the wheels' lines
        pModel->SetColModel(pColModel, true);
        NumMeshVehicles++;
        return;
    }

    // a time model has its collision with another, which one of them owns: they both get this one
    CTimeInfo *pTimeInfo = pModel->GetTimeInfo();
    const int32 otherModel = pTimeInfo ? pTimeInfo->GetOtherTimeModel() : -1;
    pModel->DeleteCollisionModel();
    if (otherModel != -1)
    {
        CModelInfo::GetModelInfo(otherModel)->DeleteCollisionModel();
        IsMeshCollision[otherModel] = true;
    }
    pModel->SetColModel(pColModel, true);
    pColModel->m_isInMemoryForGood = true;
    IsMeshCollision[index] = true;
    NumMeshModels += !bFromMesh;
    MeshCollisionBytes += size;
}

static void LoadMeshCollisions(const uint8 *pBuffer, uint32 size)
{
    uint32 posn = 0;

    if (MeshModelsByKey.empty())
        FindMeshModels();
    while (size - posn > sizeof(ColTag))
    {
        if (pBuffer[posn] == 0)  // between the records, or after them
        {
            posn++;
            continue;
        }
        const uint8 *pRecord = pBuffer + posn;
        const uint32 tag = ReadAs<uint32>(pRecord);
        const uint32 dataSize = ReadAs<uint32>(pRecord + sizeof(uint32));
        if ((tag != CLS_FILE_TAG_CLST && tag != CLS_FILE_TAG_CLSF && tag != COL_FILE_TAG_COL3 &&
             tag != COL_FILE_TAG_COLL) ||
            dataSize < CLS_NAME_LENGTH || dataSize > size - posn - sizeof(ColTag))
        {
            NumBadMeshRecords++;  // where the next one is isn't known
            return;
        }
        const uint32 recordSize = dataSize + sizeof(ColTag);

        char name[CLS_NAME_LENGTH + 1];
        memcpy(name, pRecord + sizeof(ColTag), CLS_NAME_LENGTH);
        name[CLS_NAME_LENGTH] = '\0';
        const int32 markPosn = CLS_NAME_LENGTH - (int32)strlen(CLS_NAME_MARK);
        if (!strcmp(name + markPosn, CLS_NAME_MARK))
            name[markPosn] = '\0';
        // a name the archives pad with spaces rather than zeros wouldn't match its model, and the model would have no
        // collision. Real names unknown: the ports trim them
        for (int32 i = (int32)strlen(name) - 1; i >= 0 && name[i] == ' '; i--)
            name[i] = '\0';

        NumMeshRecords++;
        CColModel test;
        if (!ReadMeshCollision(pRecord, recordSize, test))
        {
            NumBadMeshRecords++;
        }
        else
        {
            const uint32 key = CKeyGen::GetUppercaseKey(name);
            std::multimap<uint32, int32>::iterator it = MeshModelsByKey.lower_bound(key);
            const std::multimap<uint32, int32>::iterator end = MeshModelsByKey.upper_bound(key);
            NumEmptyMeshRecords += !test.m_hasCollisionVolumes;
            NumMeshNoModel += it == end;
            for (; it != end; ++it)
                AddMeshCollision(pRecord, recordSize, it->second);
        }
        posn += recordSize;
    }
}

bool CFileLoader::LoadMeshCollisionFile(uint8 *pBuffer, uint32 size, uint16 level)
{
    static std::set<uint16> levelsRead;  // once each: what they have stays

    if (levelsRead.insert(level).second)
        LoadMeshCollisions(pBuffer, size);
    return true;
}

void CFileLoader::EndMeshCollisionsFirstTime()
{
    if (NumMeshRecords || NumBadMeshRecords)
        printf("bpc: %d collisions (%d empty, %d damaged, %d of no model here) for %d models and %d vehicles, %d KB\n",
               NumMeshRecords, NumEmptyMeshRecords, NumBadMeshRecords, NumMeshNoModel, NumMeshModels, NumMeshVehicles,
               MeshCollisionBytes / 1024);
    for (uint32 i = 0; i < IsMeshCollision.size(); i++)
    {
        CBaseModelInfo *pModel = IsMeshCollision[i] ? CModelInfo::GetModelInfo(i) : NULL;
        if (pModel && pModel->GetModelType() == MI_TYPE_ATOMIC && pModel->GetColModel().GetCollisionData())
            CPlantMgr::SetPlantFriendlyFlagInAtomicMI((CAtomicModelInfo *)pModel);
    }
    MeshModelsByKey.clear();
}

void CFileLoader::LoadBoundingBox(uint8 *p, CBoundingBox &boundingBox)
{
    boundingBox.GetBoundSphere().m_fRadius = *(float *)p;
    p += sizeof(float);
    boundingBox.GetBoundSphere().m_vecCentre = *(CVector *)p;
    p += sizeof(CVector);
    boundingBox.GetBoundBox().m_vecMin = *(CVector *)p;
    p += sizeof(CVector);
    boundingBox.GetBoundBox().m_vecMax = *(CVector *)p;
}

// Android's static free function: as a static nothing takes the address of, cl passes cCol in ecx, as the original
// does. Android's early `return 0;` and `+ 1` on the return differ; the if around the loop matches
static uint32 GetNumOfShadTriangleVerts(const CCollisionData &cCol)
{
    uint32 nCompressedEntries = 0;

    if (cCol.m_nNoOfShadTriangles != 0)
    {
        for (int32 i = 0; i < cCol.m_nNoOfShadTriangles; i++)
        {
            if (cCol.m_pShadTriangleArray[i].m_nIndex1 > nCompressedEntries)
                nCompressedEntries = cCol.m_pShadTriangleArray[i].m_nIndex1;
            if (cCol.m_pShadTriangleArray[i].m_nIndex2 > nCompressedEntries)
                nCompressedEntries = cCol.m_pShadTriangleArray[i].m_nIndex2;
            if (cCol.m_pShadTriangleArray[i].m_nIndex3 > nCompressedEntries)
                nCompressedEntries = cCol.m_pShadTriangleArray[i].m_nIndex3;
        }
        nCompressedEntries++;
    }

    return nCompressedEntries;
}

// a pointer in a col file's model structure (CColModelFile): PC's 32-bit offset from the record's start. The ports
// (#4421) read it as the 32-bit value it is, as Android's arm64 build does
#define COLFILE_PTR(T) UInt32

// The vertices of a col file's model, 16 bits a coordinate, as the game's floats. pData is what's after the model's
// structure, where the file's offset base is. PC used the file's own. Real names unknown
class CColFileVertices
{
    const uint8 *m_pData;
    uint32 m_size;
    uint32 m_base;

public:
    CColFileVertices(const uint8 *pData, uint32 size, uint32 modelSize)
        : m_pData(pData),
          m_size(size),
          m_base(modelSize + 28)
    {
    }

    // the most that an array of triangles needs, as the file doesn't say
    uint32 Count(uint32 trianglePtr, int32 numTriangles) const
    {
        uint32 num = 0;
        if (trianglePtr < m_base || trianglePtr - m_base > m_size)
            return 0;
        const uint32 posn = trianglePtr - m_base;
        for (int32 i = 0; i < numTriangles && (i + 1) * sizeof(CColTriangle) <= m_size - posn; i++)
        {
            CColTriangle triangle;
            memcpy(&triangle, m_pData + posn + i * sizeof(CColTriangle), sizeof(CColTriangle));
            num = MAX(num, MAX(MAX(triangle.m_nIndex1, triangle.m_nIndex2), triangle.m_nIndex3) + 1u);
        }
        return num;
    }

    void Read(uint32 vertexPtr, uint32 num, CollisionVector *pVertices) const
    {
        for (uint32 i = 0; i < num; i++)
        {
            FileCollisionVector vertex = {0, 0, 0};
            const uint32 posn = vertexPtr - m_base + i * sizeof(FileCollisionVector);
            if (posn < m_size && m_size - posn >= sizeof(FileCollisionVector))
                memcpy(&vertex, m_pData + posn, sizeof(FileCollisionVector));
            DecompressFileCollisionVector(pVertices[i], vertex);
        }
    }
};

void CFileLoader::LoadCollisionModelVer4(uint8 *pData, uint32 size, CColModel &colModel, const char *pColModelName)
{
    struct CColModelFile
    {
        CBoundingBox m_box;
        int16 m_nNoOfSpheres;
        int16 m_nNoOfBoxes;
        int16 m_nNoOfTriangles;
        int8 m_nNoOfLines;
        uint8 m_level;
        uint8 m_useDisksNotLines : 1;
        uint8 m_hasCollisionVolumes : 1;
        uint8 m_useSingleAlloc : 1;
        uint8 m_useColModelSections : 1;
        uint8 m_hasShadowTris : 1;
        COLFILE_PTR(CColSphere) m_pSphereArray;
        COLFILE_PTR(CColBox) m_pBoxArray;
        COLFILE_PTR(CColLine) m_pLineArray;
        COLFILE_PTR(FileCollisionVector) m_pTriCompressedVectorArray;
        COLFILE_PTR(CColTriangle) m_pTriangleArray;
        COLFILE_PTR(CColTrianglePlane) m_pTrianglePlaneArray;
        int32 m_nNoOfShadTriangles;
        COLFILE_PTR(FileCollisionVector) m_pTriCompressedShadVectorArray;
        COLFILE_PTR(CColTriangle) m_pShadTriangleArray;
        COLFILE_PTR(uint16) m_pShadEdges;
        CColModelFile() {}
    };

    static_assert(sizeof(CColModelFile) == 92, "PC's col files have 92-byte models");
    CColModelFile colModelFile;
    u_native ptrOffset;

    memcpy(&colModelFile, pData, sizeof(CColModelFile));

    pData += sizeof(CColModelFile);
    size -= sizeof(CColModelFile);

    colModel.GetBoundSphere() = colModelFile.m_box.GetBoundSphere();
    colModel.GetBoundBox() = colModelFile.m_box.GetBoundBox();
    colModel.m_hasCollisionVolumes = colModelFile.m_hasCollisionVolumes;

    if (size == 0)
        return;

    // the vertices are put after what the file has
    const CColFileVertices file(pData, size, sizeof(CColModelFile));
    const uint32 numVertices = file.Count(colModelFile.m_pTriangleArray, colModelFile.m_nNoOfTriangles);
    const uint32 numShadVertices = colModelFile.m_pShadTriangleArray && colModelFile.m_pTriCompressedShadVectorArray
                                       ? file.Count(colModelFile.m_pShadTriangleArray,
                                                  colModelFile.m_nNoOfShadTriangles)
                                       : 0;
    const uint32 vertices = align4bytes(sizeof(CCollisionData) + size);
    uint8 *pAllocedData = (uint8 *)CMemoryMgr::Malloc(
        vertices + (numVertices + numShadVertices) * sizeof(CollisionVector), 0);
    colModel.m_pColData = (CCollisionData *)pAllocedData;
    // the file's pointers are offsets from the record's size field, 28 bytes before CColModelFile: the size, the
    // model's name and its index
    ptrOffset = (u_native)pAllocedData + sizeof(CCollisionData) - sizeof(CColModelFile) - 28;

    memcpy(pAllocedData + sizeof(CCollisionData), pData, size);

    colModel.m_pColData->m_nNoOfSpheres = colModelFile.m_nNoOfSpheres;
    colModel.m_pColData->m_nNoOfBoxes = colModelFile.m_nNoOfBoxes;
    colModel.m_pColData->m_nNoOfLines = colModelFile.m_nNoOfLines;
    colModel.m_pColData->m_nNoOfTriangles = colModelFile.m_nNoOfTriangles;
    colModel.m_pColData->m_useDisksNotLines = false;
    colModel.m_pColData->m_useColModelSections = colModelFile.m_useColModelSections;
    colModel.m_pColData->m_nNoOfShadTriangles = colModelFile.m_nNoOfShadTriangles;

    if (colModelFile.m_pSphereArray)
        colModel.m_pColData->m_pSphereArray = (CColSphere *)((u_native)colModelFile.m_pSphereArray + ptrOffset);
    else
        colModel.m_pColData->m_pSphereArray = NULL;

    if (colModelFile.m_pBoxArray)
        colModel.m_pColData->m_pBoxArray = (CColBox *)((u_native)colModelFile.m_pBoxArray + ptrOffset);
    else
        colModel.m_pColData->m_pBoxArray = NULL;

    if (colModelFile.m_pLineArray)
        colModel.m_pColData->m_pLineArray = (CColLine *)((u_native)colModelFile.m_pLineArray + ptrOffset);
    else
        colModel.m_pColData->m_pLineArray = NULL;

    if (colModelFile.m_pTriCompressedVectorArray)
    {
        colModel.m_pColData->m_pTriCompressedVectorArray = (CollisionVector *)(pAllocedData + vertices);
        file.Read(colModelFile.m_pTriCompressedVectorArray, numVertices,
                  colModel.m_pColData->m_pTriCompressedVectorArray);
    }
    else
        colModel.m_pColData->m_pTriCompressedVectorArray = NULL;

    if (colModelFile.m_pTriangleArray)
        colModel.m_pColData->m_pTriangleArray = (CColTriangle *)((u_native)colModelFile.m_pTriangleArray + ptrOffset);
    else
        colModel.m_pColData->m_pTriangleArray = NULL;

    if (colModelFile.m_pTriCompressedShadVectorArray)
    {
        colModel.m_pColData->m_pTriCompressedShadVectorArray =
            (CollisionVector *)(pAllocedData + vertices) + numVertices;
        file.Read(colModelFile.m_pTriCompressedShadVectorArray, numShadVertices,
                  colModel.m_pColData->m_pTriCompressedShadVectorArray);
    }
    else
        colModel.m_pColData->m_pTriCompressedShadVectorArray = NULL;

    if (colModelFile.m_pShadTriangleArray)
        colModel.m_pColData->m_pShadTriangleArray =
            (CColTriangle *)((u_native)colModelFile.m_pShadTriangleArray + ptrOffset);
    else
        colModel.m_pColData->m_pShadTriangleArray = NULL;

    if (colModelFile.m_pShadTriangleArray && colModelFile.m_pTriCompressedShadVectorArray &&
        colModelFile.m_nNoOfShadTriangles > 0)
        colModel.m_pColData->m_hasShadowTris = true;
    else
        colModel.m_pColData->m_hasShadowTris = false;

    if (colModel.m_pColData->m_hasShadowTris)
        colModel.m_pColData->m_nNoOfShadTriangleVerts = GetNumOfShadTriangleVerts(*colModel.m_pColData);
    else
        colModel.m_pColData->m_nNoOfShadTriangleVerts = 0;

    colModel.m_pColData->m_pTrianglePlaneArray = NULL;

    colModel.m_useSingleAlloc = true;
}

void CFileLoader::LoadCollisionModelVer3(uint8 *pData, uint32 size, CColModel &colModel, const char *pColModelName)
{
    struct CColModelFile
    {
        CBoundingBox m_box;
        int16 m_nNoOfSpheres;
        int16 m_nNoOfBoxes;
        int16 m_nNoOfTriangles;
        int8 m_nNoOfLines;
        uint8 m_level;
        uint8 m_useDisksNotLines : 1;
        uint8 m_hasCollisionVolumes : 1;
        uint8 m_useSingleAlloc : 1;
        uint8 m_useColModelSections : 1;
        uint8 m_hasShadowTris : 1;
        COLFILE_PTR(CColSphere) m_pSphereArray;
        COLFILE_PTR(CColBox) m_pBoxArray;
        COLFILE_PTR(CColLine) m_pLineArray;
        COLFILE_PTR(FileCollisionVector) m_pTriCompressedVectorArray;
        COLFILE_PTR(CColTriangle) m_pTriangleArray;
        COLFILE_PTR(CColTrianglePlane) m_pTrianglePlaneArray;
        int32 m_nNoOfShadTriangles;
        COLFILE_PTR(FileCollisionVector) m_pTriCompressedShadVectorArray;
        COLFILE_PTR(CColTriangle) m_pShadTriangleArray;
        CColModelFile() {}
    };

    static_assert(sizeof(CColModelFile) == 88, "PC's col files have 88-byte models");
    CColModelFile colModelFile;
    u_native ptrOffset;

    memcpy(&colModelFile, pData, sizeof(CColModelFile));

    pData += sizeof(CColModelFile);
    size -= sizeof(CColModelFile);

    colModel.GetBoundSphere() = colModelFile.m_box.GetBoundSphere();
    colModel.GetBoundBox() = colModelFile.m_box.GetBoundBox();
    colModel.m_hasCollisionVolumes = colModelFile.m_hasCollisionVolumes;

    if (size == 0)
        return;

    // the vertices are put after what the file has
    const CColFileVertices file(pData, size, sizeof(CColModelFile));
    const uint32 numVertices = file.Count(colModelFile.m_pTriangleArray, colModelFile.m_nNoOfTriangles);
    const uint32 numShadVertices = colModelFile.m_pShadTriangleArray && colModelFile.m_pTriCompressedShadVectorArray
                                       ? file.Count(colModelFile.m_pShadTriangleArray,
                                                  colModelFile.m_nNoOfShadTriangles)
                                       : 0;
    const uint32 vertices = align4bytes(sizeof(CCollisionData) + size);
    uint8 *pAllocedData = (uint8 *)CMemoryMgr::Malloc(
        vertices + (numVertices + numShadVertices) * sizeof(CollisionVector), 0);
    colModel.m_pColData = (CCollisionData *)pAllocedData;
    ptrOffset = (u_native)pAllocedData + sizeof(CCollisionData) - sizeof(CColModelFile) - 28;

    memcpy(pAllocedData + sizeof(CCollisionData), pData, size);

    colModel.m_pColData->m_nNoOfSpheres = colModelFile.m_nNoOfSpheres;
    colModel.m_pColData->m_nNoOfBoxes = colModelFile.m_nNoOfBoxes;
    colModel.m_pColData->m_nNoOfLines = colModelFile.m_nNoOfLines;
    colModel.m_pColData->m_nNoOfTriangles = colModelFile.m_nNoOfTriangles;
    colModel.m_pColData->m_useDisksNotLines = false;
    colModel.m_pColData->m_useColModelSections = colModelFile.m_useColModelSections;
    colModel.m_pColData->m_nNoOfShadTriangles = colModelFile.m_nNoOfShadTriangles;

    if (colModelFile.m_pSphereArray)
        colModel.m_pColData->m_pSphereArray = (CColSphere *)((u_native)colModelFile.m_pSphereArray + ptrOffset);
    else
        colModel.m_pColData->m_pSphereArray = NULL;

    if (colModelFile.m_pBoxArray)
        colModel.m_pColData->m_pBoxArray = (CColBox *)((u_native)colModelFile.m_pBoxArray + ptrOffset);
    else
        colModel.m_pColData->m_pBoxArray = NULL;

    if (colModelFile.m_pLineArray)
        colModel.m_pColData->m_pLineArray = (CColLine *)((u_native)colModelFile.m_pLineArray + ptrOffset);
    else
        colModel.m_pColData->m_pLineArray = NULL;

    if (colModelFile.m_pTriCompressedVectorArray)
    {
        colModel.m_pColData->m_pTriCompressedVectorArray = (CollisionVector *)(pAllocedData + vertices);
        file.Read(colModelFile.m_pTriCompressedVectorArray, numVertices,
                  colModel.m_pColData->m_pTriCompressedVectorArray);
    }
    else
        colModel.m_pColData->m_pTriCompressedVectorArray = NULL;

    if (colModelFile.m_pTriangleArray)
        colModel.m_pColData->m_pTriangleArray = (CColTriangle *)((u_native)colModelFile.m_pTriangleArray + ptrOffset);
    else
        colModel.m_pColData->m_pTriangleArray = NULL;

    if (colModelFile.m_pTriCompressedShadVectorArray)
    {
        colModel.m_pColData->m_pTriCompressedShadVectorArray =
            (CollisionVector *)(pAllocedData + vertices) + numVertices;
        file.Read(colModelFile.m_pTriCompressedShadVectorArray, numShadVertices,
                  colModel.m_pColData->m_pTriCompressedShadVectorArray);
    }
    else
        colModel.m_pColData->m_pTriCompressedShadVectorArray = NULL;

    if (colModelFile.m_pShadTriangleArray)
        colModel.m_pColData->m_pShadTriangleArray =
            (CColTriangle *)((u_native)colModelFile.m_pShadTriangleArray + ptrOffset);
    else
        colModel.m_pColData->m_pShadTriangleArray = NULL;

    if (colModelFile.m_pShadTriangleArray && colModelFile.m_pTriCompressedShadVectorArray &&
        colModelFile.m_nNoOfShadTriangles > 0)
        colModel.m_pColData->m_hasShadowTris = true;
    else
        colModel.m_pColData->m_hasShadowTris = false;

    if (colModel.m_pColData->m_hasShadowTris)
        colModel.m_pColData->m_nNoOfShadTriangleVerts = GetNumOfShadTriangleVerts(*colModel.m_pColData);
    else
        colModel.m_pColData->m_nNoOfShadTriangleVerts = 0;

    colModel.m_pColData->m_pTrianglePlaneArray = NULL;

    colModel.m_useSingleAlloc = true;
}

void CFileLoader::LoadCollisionModelVer2(uint8 *pData, uint32 size, CColModel &colModel, const char *pColModelName)
{
    struct CColModelFile
    {
        CBoundingBox m_box;
        int16 m_nNoOfSpheres;
        int16 m_nNoOfBoxes;
        int16 m_nNoOfTriangles;
        int8 m_nNoOfLines;
        uint8 m_level;
        uint8 m_useDisksNotLines : 1;
        uint8 m_hasCollisionVolumes : 1;
        uint8 m_useSingleAlloc : 1;
        uint8 m_useColModelSections : 1;
        COLFILE_PTR(CColSphere) m_pSphereArray;
        COLFILE_PTR(CColBox) m_pBoxArray;
        COLFILE_PTR(CColLine) m_pLineArray;
        COLFILE_PTR(FileCollisionVector) m_pTriCompressedVectorArray;
        COLFILE_PTR(CColTriangle) m_pTriangleArray;
        COLFILE_PTR(CColTrianglePlane) m_pTrianglePlaneArray;
        CColModelFile() {}
    };

    static_assert(sizeof(CColModelFile) == 76, "PC's col files have 76-byte models");
    CColModelFile colModelFile;
    u_native ptrOffset;

    memcpy(&colModelFile, pData, sizeof(CColModelFile));

    pData += sizeof(CColModelFile);
    size -= sizeof(CColModelFile);

    colModel.GetBoundSphere() = colModelFile.m_box.GetBoundSphere();
    colModel.GetBoundBox() = colModelFile.m_box.GetBoundBox();
    colModel.m_hasCollisionVolumes = colModelFile.m_hasCollisionVolumes;

    if (size == 0)
        return;

    // the vertices are put after what the file has
    const CColFileVertices file(pData, size, sizeof(CColModelFile));
    const uint32 numVertices = file.Count(colModelFile.m_pTriangleArray, colModelFile.m_nNoOfTriangles);
    const uint32 vertices = align4bytes(sizeof(CCollisionData) + size);
    uint8 *pAllocedData = (uint8 *)CMemoryMgr::Malloc(
        vertices + numVertices * sizeof(CollisionVector), 0);
    colModel.m_pColData = (CCollisionData *)pAllocedData;
    ptrOffset = (u_native)pAllocedData + sizeof(CCollisionData) - sizeof(CColModelFile) - 28;

    memcpy(pAllocedData + sizeof(CCollisionData), pData, size);

    colModel.m_pColData->m_nNoOfSpheres = colModelFile.m_nNoOfSpheres;
    colModel.m_pColData->m_nNoOfBoxes = colModelFile.m_nNoOfBoxes;
    colModel.m_pColData->m_nNoOfLines = colModelFile.m_nNoOfLines;
    colModel.m_pColData->m_nNoOfTriangles = colModelFile.m_nNoOfTriangles;
    colModel.m_pColData->m_useDisksNotLines = false;
    colModel.m_pColData->m_hasShadowTris = false;
    colModel.m_pColData->m_useColModelSections = colModelFile.m_useColModelSections;

    if (colModelFile.m_pSphereArray)
        colModel.m_pColData->m_pSphereArray = (CColSphere *)((u_native)colModelFile.m_pSphereArray + ptrOffset);
    else
        colModel.m_pColData->m_pSphereArray = NULL;

    if (colModelFile.m_pBoxArray)
        colModel.m_pColData->m_pBoxArray = (CColBox *)((u_native)colModelFile.m_pBoxArray + ptrOffset);
    else
        colModel.m_pColData->m_pBoxArray = NULL;

    if (colModelFile.m_pLineArray)
        colModel.m_pColData->m_pLineArray = (CColLine *)((u_native)colModelFile.m_pLineArray + ptrOffset);
    else
        colModel.m_pColData->m_pLineArray = NULL;

    if (colModelFile.m_pTriCompressedVectorArray)
    {
        colModel.m_pColData->m_pTriCompressedVectorArray = (CollisionVector *)(pAllocedData + vertices);
        file.Read(colModelFile.m_pTriCompressedVectorArray, numVertices,
                  colModel.m_pColData->m_pTriCompressedVectorArray);
    }
    else
        colModel.m_pColData->m_pTriCompressedVectorArray = NULL;

    if (colModelFile.m_pTriangleArray)
        colModel.m_pColData->m_pTriangleArray = (CColTriangle *)((u_native)colModelFile.m_pTriangleArray + ptrOffset);
    else
        colModel.m_pColData->m_pTriangleArray = NULL;

    colModel.m_pColData->m_pTrianglePlaneArray = NULL;

    colModel.m_pColData->m_hasShadowTris = false;
    colModel.m_pColData->m_pTriCompressedShadVectorArray = NULL;
    colModel.m_pColData->m_pShadTriangleArray = NULL;

    colModel.m_pColData->m_nNoOfShadTriangleVerts = 0;

    colModel.m_useSingleAlloc = true;
}

void CFileLoader::LoadCollisionModel(uint8 *p, CColModel &colModel, const char *pColModelName)
{
    // the file's sphere, box and triangle records, declared here as libGTASA's DWARF has them (FileLoader.cpp:1425-1451)
    typedef struct
    {
        float radius;
        CVector centre;
        uint8 surfaceType;
        uint8 pieceType;
        uint8 audioType;
        uint8 lighting;
    } FileColSphere;

    typedef struct
    {
        CVector min;
        CVector max;
        uint8 surfaceType;
        uint8 pieceType;
        uint8 audioType;
        uint8 lighting;
    } FileColBox;

    typedef struct
    {
        int32 indices[3];
        uint8 surfaceType;
        uint8 pieceType;
        uint8 audioType;
        uint8 lighting;
    } FileColTriangle;

    int32 i;
    int32 index;
    int32 numDodgyTris = 0;  // numDodgyTris, numDodgyTris2 unused: libGTASA's DWARF (1455, 1456, const 0)
    int32 numDodgyTris2 = 0;

    // as in LoadBoundingBox
    colModel.GetBoundSphere().m_fRadius = *(float *)p;
    p += sizeof(float);
    colModel.GetBoundSphere().m_vecCentre = *(CVector *)p;
    p += sizeof(CVector);
    colModel.GetBoundBox().m_vecMin = *(CVector *)p;
    p += sizeof(CVector);
    colModel.GetBoundBox().m_vecMax = *(CVector *)p;
    p += sizeof(CVector);

    CCollisionData *pColData = new CCollisionData;
    colModel.m_pColData = pColData;

    pColData->m_nNoOfSpheres = *(int32 *)p;
    p += sizeof(int32);
    if (pColData->m_nNoOfSpheres > 0)
    {
        pColData->m_pSphereArray = (CColSphere *)CMemoryMgr::Malloc(pColData->m_nNoOfSpheres * sizeof(CColSphere), 0);

        for (i = 0; i < pColData->m_nNoOfSpheres; i++)
        {
            FileColSphere *pSphere = (FileColSphere *)p;
            pColData->m_pSphereArray[i].Set(pSphere->radius, pSphere->centre, pSphere->surfaceType, pSphere->pieceType,
                                            pSphere->lighting);
            p += sizeof(FileColSphere);
        }
    }
    else
    {
        pColData->m_pSphereArray = NULL;
    }

    pColData->m_nNoOfLines = *(int32 *)p;
    p += sizeof(int32);
    // the lines (two CVectors each) are skipped: the game keeps none
    if (pColData->m_nNoOfLines > 0)
    {
        for (i = 0; i < pColData->m_nNoOfLines; i++)
            p += 2 * sizeof(CVector);
    }
    else
    {
        pColData->m_pLineArray = NULL;
    }
    pColData->m_nNoOfLines = 0;
    pColData->m_pLineArray = NULL;

    pColData->m_nNoOfBoxes = *(int32 *)p;
    p += sizeof(int32);
    if (pColData->m_nNoOfBoxes > 0)
    {
        pColData->m_pBoxArray = (CColBox *)CMemoryMgr::Malloc(pColData->m_nNoOfBoxes * sizeof(CColBox), 0);

        for (i = 0; i < pColData->m_nNoOfBoxes; i++)
        {
            FileColBox *pBox = (FileColBox *)p;
            pColData->m_pBoxArray[i].Set(pBox->min, pBox->max, pBox->surfaceType, pBox->pieceType, pBox->lighting);
            p += sizeof(FileColBox);
        }
    }
    else
    {
        pColData->m_pBoxArray = NULL;
    }

    int32 nNoOfTriangleVectors = *(int32 *)p;
    p += sizeof(int32);
    if (nNoOfTriangleVectors > 0)
    {
        pColData->m_pTriCompressedVectorArray =
            (CollisionVector *)CMemoryMgr::Malloc(nNoOfTriangleVectors * sizeof(CollisionVector), 0);

        for (i = 0; i < nNoOfTriangleVectors; i++)
        {
            CompressTranslationVector(pColData->m_pTriCompressedVectorArray[i], *(CVector *)p);
            p += sizeof(CVector);
        }
    }
    else
    {
        pColData->m_pTriCompressedVectorArray = NULL;
    }

    pColData->m_nNoOfTriangles = *(int32 *)p;
    p += sizeof(int32);
    if (pColData->m_nNoOfTriangles > 0)
    {
        pColData->m_pTriangleArray =
            (CColTriangle *)CMemoryMgr::Malloc(pColData->m_nNoOfTriangles * sizeof(CColTriangle), 0);

        index = 0;
        for (i = 0; i < pColData->m_nNoOfTriangles; i++)
        {
            FileColTriangle *pTri = (FileColTriangle *)p;
            pColData->m_pTriangleArray[index].Set(pTri->indices[0], pTri->indices[1], pTri->indices[2],
                                                  pTri->surfaceType, pTri->lighting);
            index++;
            p += sizeof(FileColTriangle);
        }
        pColData->m_nNoOfTriangles = index;
    }
    else
    {
        pColData->m_pTriangleArray = NULL;
    }

    pColData->m_hasShadowTris = false;
    pColData->m_pShadTriangleArray = NULL;
    pColData->m_pTriCompressedShadVectorArray = NULL;
    colModel.m_pColData->m_nNoOfShadTriangleVerts = 0;

    if (pColData->m_nNoOfSpheres != 0 || pColData->m_nNoOfBoxes != 0 || pColData->m_nNoOfTriangles != 0)
        colModel.m_hasCollisionVolumes = true;
}

CEntity *CFileLoader::LoadObjectInstance(const char *pLine)
{
    char name[64];  // 21 on PC (FileLoader_overlay.cpp's IDE_NAME_LENGTH)
    CFileObjectInstance objectInstance;
    memset(&objectInstance, 0, sizeof(objectInstance));  // a line that ends early: not PC's, which left them unset
    objectInstance.instanceIndex = -1;
    objectInstance.lodIndex = -1;

    sscanf(pLine, "%d %63s %d %f %f %f %f %f %f %f %d", &objectInstance.instanceIndex, name,
           &objectInstance.areaCodeAndFlags, &objectInstance.posx, &objectInstance.posy, &objectInstance.posz,
           &objectInstance.quatx, &objectInstance.quaty, &objectInstance.quatz, &objectInstance.quatw,
           &objectInstance.lodIndex);

    return LoadObjectInstance(&objectInstance, name);
}

// Not PC's: common.bpc's instances have a size for each axis after the rotation, or SA's LOD index, which doesn't count
// there. A line with fewer numbers is no instance
CEntity *CFileLoader::LoadCommonObjectInstance(const char *pLine)
{
    char name[64];
    CFileObjectInstance objectInstance;
    CVector scale;
    memset(&objectInstance, 0, sizeof(objectInstance));

    const int32 num =
        sscanf(pLine, "%d %63s %d %f %f %f %f %f %f %f %f %f %f", &objectInstance.instanceIndex, name,
               &objectInstance.areaCodeAndFlags, &objectInstance.posx, &objectInstance.posy, &objectInstance.posz,
               &objectInstance.quatx, &objectInstance.quaty, &objectInstance.quatz, &objectInstance.quatw, &scale.x,
               &scale.y, &scale.z);
    if (num < 10)
        return NULL;

    objectInstance.lodIndex = -1;
    const bool bScaled = num == 13 && (scale.x != 1.0f || scale.y != 1.0f || scale.z != 1.0f);
    return LoadObjectInstance(&objectInstance, name, bScaled ? &scale : NULL, true);
}

void CFileLoader::LoadCarGenerator(CFileCarGenerator *pFileCarGen, int32 level)
{
    int32 modelIndex = -1;  // none given: a car of the zone's
    if (pFileCarGen->m_modelID != -1)
    {
        modelIndex = CModelInfo::GetIndexFromId(pFileCarGen->m_modelID);
        if (modelIndex == -1)
            return;
    }

    Int32 indexNew = CTheCarGenerators::CreateCarGenerator(
        pFileCarGen->m_x, pFileCarGen->m_y, pFileCarGen->m_z, RADTODEG(pFileCarGen->m_r), modelIndex,
        pFileCarGen->m_col1, pFileCarGen->m_col2, pFileCarGen->m_flagVal & 1, pFileCarGen->m_alarmChance,
        pFileCarGen->m_lockedChance, pFileCarGen->m_minDelay, pFileCarGen->m_maxDelay, level,
        pFileCarGen->m_flagVal & 2);

    if (indexNew >= 0)
    {
        CCarGenerator *p_cargen = CTheCarGenerators::GetCarGenerator(indexNew);
        p_cargen->SwitchOn();
    }
}

// Not PC's: an instance that's left out, on stderr: the first INSTANCE_LOG_MAX of them
#define INSTANCE_LOG_MAX 20  // real name unknown
static void LogInstanceLeftOut(const CFileObjectInstance *pObject, const char *pName, const char *pWhy)
{
    static int32 numLogged = 0;

    if (numLogged >= INSTANCE_LOG_MAX)
        return;
    numLogged++;
    fprintf(stderr, "IPL: instance of model %d%s%s at %.0f %.0f %.0f left out: %s%s\n", pObject->instanceIndex,
            pName ? " " : "", pName ? pName : "", pObject->posx, pObject->posy, pObject->posz, pWhy,
            numLogged == INSTANCE_LOG_MAX ? "; no more of these are said" : "");
}

// NULL for an instance whose model no IDE has, or with no room left for it. PC returned NULL for the first alone, which
// its callers didn't test, and crashed with a full pool
CEntity *CFileLoader::LoadObjectInstance(CFileObjectInstance *pObject, const char *pName, const CVector *pScale,
                                         bool bCommon)
{
    pObject->instanceIndex = bCommon ? CModelInfo::GetCommonIndexFromId(pObject->instanceIndex)
                                     : CModelInfo::GetIndexFromId(pObject->instanceIndex);
    CBaseModelInfo *pModel = pObject->instanceIndex == -1 ? NULL : CModelInfo::GetModelInfo(pObject->instanceIndex);

    if (pModel == NULL)
    {
        LogInstanceLeftOut(pObject, pName, "no IDE has its model");
        return NULL;
    }
    if (pModel->IsDynamic() ? !CPools::GetDummyPool().HasRoom() : !CPools::GetBuildingPool().HasRoom())
    {
        LogInstanceLeftOut(pObject, pName, pModel->IsDynamic() ? "the dummy pool is full" : "the building pool is full");
        return NULL;
    }

    CEntity *pEntity;

    if (pModel->IsDynamic())
    {
        pEntity = new CDummyObject;
        pEntity->SetModelIndexNoCreate(pObject->instanceIndex);
        if (CGlass::IsObjectGlass(pEntity) && !CGlass::GlassObjectKeepsOwnModel(pEntity))
            pEntity->m_nFlags.bIsVisible = false;
    }
    else
    {
        if (pModel->GetModelType() == MI_TYPE_CLUMP && ((CClumpModelInfo *)pModel)->GetIsAnimated())
            pEntity = new CAnimatedBuilding;
        else
            pEntity = new CBuilding;

        pEntity->SetModelIndexNoCreate(pObject->instanceIndex);

        if (pModel->GetDontCastShadowsOn())
            pEntity->m_nFlags.bDontCastShadowsOn = true;
        if (pModel->GetLodDistanceUnscaled() < 2.0f)
            pEntity->m_nFlags.bIsVisible = false;
    }

    if (pScale || CMaths::Abs(pObject->quatx) > 0.05f || CMaths::Abs(pObject->quaty) > 0.05f ||
        ((pObject->aaf.flags & CFileObjectInstance::FLAG_FULLMATRIX) && pObject->quatx != 0.0f &&
         pObject->quaty != 0.0f))
    {
        pObject->quatx = -pObject->quatx;
        pObject->quaty = -pObject->quaty;
        pObject->quatz = -pObject->quatz;
        pEntity->AllocateStaticMatrix();
        pEntity->GetMatrix().SetRotate(CQuaternion(pObject->quatx, pObject->quaty, pObject->quatz, pObject->quatw));
        if (pScale)
        {
            pEntity->GetMatrix().GetRight() *= pScale->x;
            pEntity->GetMatrix().GetForward() *= pScale->y;
            pEntity->GetMatrix().GetUp() *= pScale->z;
        }
    }
    else
    {
        if (pObject->quatz < 0.0f)
            pEntity->SetHeading(2.0f * CMaths::ACos(pObject->quatw));
        else
            pEntity->SetHeading(-2.0f * CMaths::ACos(pObject->quatw));
    }

    pEntity->SetPosition(pObject->posx, pObject->posy, pObject->posz);

    if (pObject->aaf.flags & CFileObjectInstance::FLAG_UNDERWATER)
        pEntity->m_nFlags.bUnderwater = true;
    if (pObject->aaf.flags & CFileObjectInstance::FLAG_TUNNEL)
        pEntity->m_nFlags.bTunnel = true;
    if (pObject->aaf.flags & CFileObjectInstance::FLAG_TUNNELTRANSITION)
        pEntity->m_nFlags.bTunnelTransition = true;
    if (pObject->aaf.flags & CFileObjectInstance::FLAG_LOWPRIORITY)
        pEntity->SetIsUnimportantStream(true);

    pEntity->SetAreaCode(pObject->aaf.areacode);
    pEntity->SetLodIndex(pObject->lodIndex);

    if (pObject->instanceIndex == MI_TRAINCROSSING)
    {
        pEntity->GetMatrix();
        pEntity->AllocateStaticMatrix();
        CObject::SetMatrixForTrainCrossing(&pEntity->GetMatrix(), PI * 0.43f);
    }

    if (CModelInfo::GetModelInfo(pEntity->GetModelIndex())->HasColModel())
    {
        CColModel &colModel = CModelInfo::GetModelInfo(pEntity->GetModelIndex())->GetColModel();
        if (pScale)
        {
            // the bounding box turns into the entity's place with its size, but the sphere's radius is the model's
            const float maxScale = MAX(MAX(fabsf(pScale->x), fabsf(pScale->y)), fabsf(pScale->z));
            const float radius = maxScale * GetRadiusOfBox(colModel.GetBoundBox(), colModel.GetBoundOffset());
            if (maxScale > 1.0f)
                colModel.SetBoundRadius(MAX(colModel.GetBoundRadius(), radius));
        }
        if (!colModel.m_hasCollisionVolumes)
            pEntity->SetUsesCollision(false);
        else if (colModel.GetLevel() != 0)
            CColStore::GetBoundingBox(colModel.GetLevel()) += pEntity->GetBoundRect();

        // not with made-up bounds (CEntity::Add), whose 50 m down put anything lower than that under the water
        if (!HasMadeUpBounds(pModel) &&
            pEntity->GetPosition().z + pModel->GetBoundingBox().GetBoundBoxMin().z < 0.0f)
            pEntity->m_nFlags.bUnderwater = true;
    }

    return pEntity;
}
