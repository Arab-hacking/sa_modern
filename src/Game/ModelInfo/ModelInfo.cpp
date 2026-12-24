// handy.h first: the original's layout places it. Its DESTROYATOMIC (4c54e0) is the original's first copy, ahead of
// BaseModelInfo.h's ~CBaseModelInfo; without this line it comes in later, through 2DEffect.h
#include "../RwStuff/handy.h"
#include "BaseModelInfo.h"
#include "ModelInfo.h"
#include "TimeModelInfo.h"
#include "WeaponModelInfo.h"
#include "PedModelInfo.h"
#include "../Collision/TempColModels.h"
#include "../Core/KeyGen.h"
#include "../Renderer/2DEffect.h"
#include "VehicleModelInfo.h"
#include <map>
#include <stdio.h>
#include <vector>

static CStore<CAtomicModelInfo, NUM_ATOMIC_MODEL_INFOS> ms_atomicModelStore;
static CStore<CDamageAtomicModelInfo, NUM_DAMAGE_ATOMIC_MODEL_INFOS> ms_damageAtomicModelStore;
static CStore<CLodAtomicModelInfo, NUM_LOD_ATOMIC_MODEL_INFOS> ms_lodModelStore;
static CStore<CTimeModelInfo, NUM_TIME_MODEL_INFOS> ms_timeModelStore;
static CStore<CLodTimeModelInfo, NUM_LOD_TIME_MODEL_INFOS> ms_lodTimeModelStore;
static CStore<CWeaponModelInfo, NUM_WEAPON_MODEL_INFOS> ms_weaponModelStore;
static CStore<CClumpModelInfo, NUM_CLUMP_MODEL_INFOS> ms_clumpModelStore;
static CStore<CVehicleModelInfo, NUM_VEHICLE_MODEL_INFOS> ms_vehicleModelStore;
static CStore<CPedModelInfo, NUM_PED_MODEL_INFOS> ms_pedModelStore;

// libGTASA DWARF: ModelInfo.cpp:58, a file static there (was d2fxModels, the label's name)
CStore<C2dEffect, NUM_2DEFFECTS> ms_2dEffectStore;

CBaseModelInfo *CModelInfo::ms_modelInfoPtrs[NUM_MODEL_INFOS];
// Accepted as the original's: class K, maintainer 2026-11-20 on #3296, a zero initialiser the original's .bss layout
// requires (was FAKEMATCH #3382). Android defines it with no initialiser. ModelInfo.h's GetModelInfo and ResetModelInfoSearch touch
// ms_modelInfoPtrs and then this first, which under the empty precompiled header puts this ahead of it; the original
// has it after (aae948, a9b0c8), as a static set to 0 comes after the plain globals
int32 CModelInfo::ms_lastPositionSearched = 0;

// Android's
void CModelInfo::Initialise()
{
    int32 i;

    for (i = 0; i < NUM_MODEL_INFOS; i++)
        ms_modelInfoPtrs[i] = NULL;

    ms_atomicModelStore.Init();
    ms_damageAtomicModelStore.Init();
    ms_lodModelStore.Init();
    ms_timeModelStore.Init();
    ms_lodTimeModelStore.Init();
    ms_weaponModelStore.Init();
    ms_clumpModelStore.Init();
    ms_vehicleModelStore.Init();
    ms_pedModelStore.Init();
    ms_2dEffectStore.Init();

    CAtomicModelInfo *pModelInfo1 = AddAtomicModel(MODELID_CAR_DOOR);
    pModelInfo1->SetColModel(&CTempColModels::ms_colModelDoor1, false);
    pModelInfo1->SetTexDictionary("generic");
    pModelInfo1->SetLodDistance(CAR_PART_LOD_DISTANCE);

    CAtomicModelInfo *pModelInfo2 = AddAtomicModel(MODELID_CAR_BUMPER);
    pModelInfo2->SetColModel(&CTempColModels::ms_colModelBumper1, false);
    pModelInfo2->SetTexDictionary("generic");
    pModelInfo2->SetLodDistance(CAR_PART_LOD_DISTANCE);

    CAtomicModelInfo *pModelInfo3 = AddAtomicModel(MODELID_CAR_PANEL);
    pModelInfo3->SetColModel(&CTempColModels::ms_colModelPanel1, false);
    pModelInfo3->SetTexDictionary("generic");
    pModelInfo3->SetLodDistance(CAR_PART_LOD_DISTANCE);

    CAtomicModelInfo *pModelInfo4 = AddAtomicModel(MODELID_CAR_BONNET);
    pModelInfo4->SetColModel(&CTempColModels::ms_colModelBonnet1, false);
    pModelInfo4->SetTexDictionary("generic");
    pModelInfo4->SetLodDistance(CAR_PART_LOD_DISTANCE);

    CAtomicModelInfo *pModelInfo5 = AddAtomicModel(MODELID_CAR_BOOT);
    pModelInfo5->SetColModel(&CTempColModels::ms_colModelBoot1, false);
    pModelInfo5->SetTexDictionary("generic");
    pModelInfo5->SetLodDistance(CAR_PART_LOD_DISTANCE);

    CAtomicModelInfo *pModelInfo6 = AddAtomicModel(MODELID_CAR_WHEEL);
    pModelInfo6->SetColModel(&CTempColModels::ms_colModelWheel1, false);
    pModelInfo6->SetTexDictionary("generic");
    pModelInfo6->SetLodDistance(CAR_PART_LOD_DISTANCE);

    CAtomicModelInfo *pModelInfo7 = AddAtomicModel(MODELID_BODYPART_1);
    pModelInfo7->SetColModel(&CTempColModels::ms_colModelBodyPart1, false);
    pModelInfo7->SetTexDictionary("generic");
    pModelInfo7->SetLodDistance(CAR_PART_LOD_DISTANCE);

    CAtomicModelInfo *pModelInfo8 = AddAtomicModel(MODELID_BODYPART_2);
    pModelInfo8->SetColModel(&CTempColModels::ms_colModelBodyPart2, false);
    pModelInfo8->SetTexDictionary("generic");
    pModelInfo8->SetLodDistance(CAR_PART_LOD_DISTANCE);
}

void CModelInfo::ReInit2dEffects()
{
    ms_2dEffectStore.Init();

    for (int32 i = 0; i < NUM_MODEL_INFOS; i++)
    {
        if (ms_modelInfoPtrs[i])
            ms_modelInfoPtrs[i]->Init2dEffects();
    }
}

void CModelInfo::ShutDown()
{
    ms_atomicModelStore.ForAllItemsUsed(&CAtomicModelInfo::Shutdown);
    ms_damageAtomicModelStore.ForAllItemsUsed(&CDamageAtomicModelInfo::Shutdown);
    ms_lodModelStore.ForAllItemsUsed(&CLodAtomicModelInfo::Shutdown);
    ms_timeModelStore.ForAllItemsUsed(&CTimeModelInfo::Shutdown);
    ms_lodTimeModelStore.ForAllItemsUsed(&CLodTimeModelInfo::Shutdown);
    ms_weaponModelStore.ForAllItemsUsed(&CWeaponModelInfo::Shutdown);
    ms_clumpModelStore.ForAllItemsUsed(&CClumpModelInfo::Shutdown);
    ms_vehicleModelStore.ForAllItemsUsed(&CVehicleModelInfo::Shutdown);
    ms_pedModelStore.ForAllItemsUsed(&CPedModelInfo::Shutdown);
    ms_2dEffectStore.ForAllItemsUsed(&C2dEffect::Shutdown);

    ms_atomicModelStore.SetItemsUsed(0);
    ms_damageAtomicModelStore.SetItemsUsed(0);
    ms_lodModelStore.SetItemsUsed(0);
    ms_timeModelStore.SetItemsUsed(0);
    ms_lodTimeModelStore.SetItemsUsed(0);
    ms_weaponModelStore.SetItemsUsed(0);
    ms_clumpModelStore.SetItemsUsed(0);
    ms_vehicleModelStore.SetItemsUsed(0);
    ms_pedModelStore.SetItemsUsed(0);
    ms_2dEffectStore.SetItemsUsed(0);
}

// The models by their names' keys, not PC's: PC went through all its 20000 model infos for each name, which takes many
// seconds of loading with the map mods' tens of thousands of models and files. ModelsByKey has the first model of each
// bucket and NextWithBucket the next, by index. It's made again when a model has been added or named since. The models
// read before the table are few (a time model looks for its other one), so that's rare
#define NUM_MODEL_BUCKETS 65536  // real name unknown; a power of 2
bool CBaseModelInfo::ms_bModelsChanged = true;
static int32 ModelsByKey[NUM_MODEL_BUCKETS];
static int32 NextWithBucket[NUM_MODEL_INFOS];

int32 CModelInfo::FindKey(uint32 key, int32 from)
{
    if (CBaseModelInfo::ms_bModelsChanged)
    {
        CBaseModelInfo::ms_bModelsChanged = false;
        for (int32 i = 0; i < NUM_MODEL_BUCKETS; i++)
            ModelsByKey[i] = -1;
        for (int32 i = NUM_MODEL_INFOS - 1; i >= 0; i--)
        {
            if (ms_modelInfoPtrs[i] == NULL)
                continue;
            int32 &first = ModelsByKey[ms_modelInfoPtrs[i]->GetHashKey() & (NUM_MODEL_BUCKETS - 1)];
            NextWithBucket[i] = first;
            first = i;
        }
    }

    int32 below = -1;
    for (int32 i = ModelsByKey[key & (NUM_MODEL_BUCKETS - 1)]; i != -1; i = NextWithBucket[i])
    {
        if (ms_modelInfoPtrs[i]->GetHashKey() != key)
            continue;
        if (i >= from)
            return i;
        below = i;
    }
    return below;
}

#define SKIPPED_MODEL_INDEX 0x30000  // real name unknown
static_assert(NUM_MODEL_INFOS <= 0x40000 && MAX_DIRECT_MODEL_ID < SKIPPED_MODEL_INDEX, "SKIPPED_MODEL_INDEX's place");

// one of the indices from MAX_DIRECT_MODEL_ID up, or -1 with none left. Real name unknown
static int32 GetNewModelIndex()
{
    static int32 numGiven = 0;
    static bool bSaidFull = false;

    if (numGiven >= NUM_MODEL_INFOS - MAX_DIRECT_MODEL_ID - 1)
    {
        if (!bSaidFull)
            fprintf(stderr, "models: more than %d with an id over %d or of another model, the rest are left out\n",
                    NUM_MODEL_INFOS - MAX_DIRECT_MODEL_ID - 1, MAX_DIRECT_MODEL_ID - 1);
        bSaidFull = true;
        return -1;
    }
    int32 index = MAX_DIRECT_MODEL_ID + numGiven++;
    // the index whose low 16 bits are 0 isn't given either, and the ones after it go one further
    if (index >= SKIPPED_MODEL_INDEX)
        index++;
    return index;
}

static std::map<int32, int32> LargeIds;  // GetIndexFromId's, for the ids that aren't an index themselves

int32 CModelInfo::GetIndexFromId(int32 id)
{
    if (id < 0)
        return -1;
    // the two whose low 16 bits are 0, which is a garage's no car (CStoredCar), get another index, as the large ids do
    if (id < MAX_DIRECT_MODEL_ID && (id == 0 || (id & 0xffff) != 0))
        return id;

    std::map<int32, int32>::iterator it = LargeIds.find(id);
    if (it != LargeIds.end())
        return it->second;
    int32 index = GetNewModelIndex();
    if (index != -1)
        LargeIds[id] = index;
    return index;
}

// common.bpc's models beside the game's (ModelInfo.h). Empty without it. Real names unknown
static std::vector<bool> IsGameModelIndex;
static std::map<uint32, int32> GameModelsByKey;
static std::map<int32, int32> CommonIds;  // the ids whose model has an index of its own

void CModelInfo::KeepGameModels()
{
    IsGameModelIndex.assign(NUM_MODEL_INFOS, false);
    GameModelsByKey.clear();
    CommonIds.clear();
    for (int32 i = NUM_MODEL_INFOS - 1; i >= 0; i--)  // the first of a name last, as it's the one that stays
    {
        if (ms_modelInfoPtrs[i] == NULL)
            continue;
        IsGameModelIndex[i] = true;
        GameModelsByKey[ms_modelInfoPtrs[i]->GetHashKey()] = i;
    }
}

bool CModelInfo::IsGameModel(int32 index)
{
    return !IsGameModelIndex.empty() && IsGameModelIndex[index];
}

bool CModelInfo::IsCommonModel(int32 index)
{
    return !IsGameModelIndex.empty() && !IsGameModelIndex[index] && ms_modelInfoPtrs[index] != NULL;
}

int32 CModelInfo::GetCommonIndexFromLine(int32 id, const char *pName, int32 type)
{
    int32 index = GetCommonIndexFromId(id);
    if (index == -1 || !IsGameModel(index))
        return index;

    // the code takes the type of these three from the id
    const int32 gameType = ms_modelInfoPtrs[index]->GetModelType();
    if (type == MI_TYPE_VEHICLE || type == MI_TYPE_PED || type == MI_TYPE_WEAPON || gameType == MI_TYPE_VEHICLE ||
        gameType == MI_TYPE_PED || gameType == MI_TYPE_WEAPON)
    {
        if (gameType == type)
            return index;
    }
    else if (ms_modelInfoPtrs[index]->GetHashKey() == CKeyGen::GetUppercaseKey(pName))
        return index;

    index = GetNewModelIndex();
    if (index != -1)
        CommonIds[id] = index;
    return index;
}

int32 CModelInfo::GetCommonIndexFromId(int32 id)
{
    std::map<int32, int32>::iterator it = CommonIds.find(id);
    return it != CommonIds.end() ? it->second : GetIndexFromId(id);
}

int32 CModelInfo::GetIdFromIndex(int32 index)
{
    const std::map<int32, int32> *const ids[] = {&CommonIds, &LargeIds};
    for (int32 i = 0; i < 2; i++)
        for (std::map<int32, int32>::const_iterator it = ids[i]->begin(); it != ids[i]->end(); ++it)
            if (it->second == index)
                return it->first;
    return index;
}

CBaseModelInfo *CModelInfo::GetModelInfo(const char *pName, int32 *pIndex)
{
    uint32 hashKey = CKeyGen::GetUppercaseKey(pName);

    std::map<uint32, int32>::iterator it = GameModelsByKey.find(hashKey);
    int32 i = it != GameModelsByKey.end() ? it->second : FindKey(hashKey, ms_lastPositionSearched);
    if (i == -1)
        return NULL;

    if (pIndex)
        *pIndex = i;

    ms_lastPositionSearched = i;
    return ms_modelInfoPtrs[i];
}

CBaseModelInfo *CModelInfo::GetModelInfoFromHashKey(uint32 key, int32 *pIndex)
{
    std::map<uint32, int32>::iterator it = GameModelsByKey.find(key);
    int32 i = it != GameModelsByKey.end() ? it->second : FindKey(key, 0);
    if (i == -1)
        return NULL;

    if (pIndex)
        *pIndex = i;

    return ms_modelInfoPtrs[i];
}

CBaseModelInfo *CModelInfo::GetModelInfoUInt16(const char *pName, Int32 *pIndex)
{
    int32 val = 0;
    CBaseModelInfo *pData = GetModelInfo(pName, &val);

    if (pIndex)
        *pIndex = val;

    return pData;
}

CBaseModelInfo *CModelInfo::GetModelInfo(const char *pName, int32 start, int32 end)
{
    int32 i = FindKey(CKeyGen::GetUppercaseKey(pName), start);

    return i >= start && i <= end ? ms_modelInfoPtrs[i] : NULL;
}

CStore<C2dEffect, NUM_2DEFFECTS> &CModelInfo::Get2dEffectStore()
{
    return ms_2dEffectStore;
}

Bool8 CModelInfo::IsBoatModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_BOAT)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsCarModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_CAR)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsTrainModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_TRAIN)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsHeliModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_HELI)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsPlaneModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_PLANE)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsBikeModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_BIKE)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsFakePlaneModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_FAKE_PLANE)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsMonsterTruckModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_MONSTERTRUCK)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsQuadBikeModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_QUADBIKE)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsBmxModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_BMX)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsTrailerModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_TRAILER)
            return true;
    }

    return false;
}

int32 CModelInfo::IsVehicleModelType(int32 index)
{
    if (index >= NUM_MODEL_INFOS)
        return -1;

    CVehicleModelInfo *pVehicleInfo; // unused: libGTASA's DWARF has it with no location
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return -1;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
        return ((CVehicleModelInfo *)pBaseInfo)->GetVehicleClass();

    return -1;
}

CAtomicModelInfo *CModelInfo::AddAtomicModel(int32 index)
{
    CAtomicModelInfo *pModel = ms_atomicModelStore.GetNextItem();

    pModel->Init();
    SetModelInfo(index, pModel);

    return pModel;
}

CDamageAtomicModelInfo *CModelInfo::AddDamageAtomicModel(int32 index)
{
    CDamageAtomicModelInfo *pModel = ms_damageAtomicModelStore.GetNextItem();

    pModel->Init();
    SetModelInfo(index, pModel);

    return pModel;
}

CLodAtomicModelInfo *CModelInfo::AddLodAtomicModel(int32 index)
{
    CLodAtomicModelInfo *pModel = ms_lodModelStore.GetNextItem();

    pModel->Init();
    SetModelInfo(index, pModel);

    return pModel;
}

CTimeModelInfo *CModelInfo::AddTimeModel(int32 index)
{
    CTimeModelInfo *pModel = ms_timeModelStore.GetNextItem();

    pModel->Init();
    SetModelInfo(index, pModel);

    return pModel;
}

CLodTimeModelInfo *CModelInfo::AddLodTimeModel(int32 index)
{
    CLodTimeModelInfo *pModel = ms_lodTimeModelStore.GetNextItem();

    pModel->Init();
    SetModelInfo(index, pModel);

    return pModel;
}

CWeaponModelInfo *CModelInfo::AddWeaponModel(int32 index)
{
    CWeaponModelInfo *pModel = ms_weaponModelStore.GetNextItem();

    pModel->Init();
    SetModelInfo(index, pModel);

    return pModel;
}

CClumpModelInfo *CModelInfo::AddClumpModel(int32 index)
{
    CClumpModelInfo *pModel = ms_clumpModelStore.GetNextItem();

    pModel->Init();
    SetModelInfo(index, pModel);

    return pModel;
}

CVehicleModelInfo *CModelInfo::AddVehicleModel(int32 index)
{
    CVehicleModelInfo *pModel = ms_vehicleModelStore.GetNextItem();

    pModel->Init();
    SetModelInfo(index, pModel);

    return pModel;
}

CPedModelInfo *CModelInfo::AddPedModel(int32 index)
{
    CPedModelInfo *pModel = ms_pedModelStore.GetNextItem();

    pModel->Init();
    SetModelInfo(index, pModel);

    return pModel;
}
