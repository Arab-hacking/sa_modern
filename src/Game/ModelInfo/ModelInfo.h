// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Templates/Store.h"
#include "BaseModelInfo.h"  // GetColModel's and GetBoundingBox's bodies in the class need CBaseModelInfo

class C2dEffect;
class CAtomicModelInfo;
class CBaseModelInfo;
class CClumpModelInfo;
class CBoundingBox;
class CColModel;
class CDamageAtomicModelInfo;
class CLodAtomicModelInfo;
class CLodTimeModelInfo;
class CPedModelInfo;
class CTimeModelInfo;
class CVehicleModelInfo;
class CWeaponModelInfo;

// The models CModelInfo::Initialise adds itself. Android's names, not the original's (unconfirmed)
#define MODELID_CAR_DOOR 374
#define MODELID_CAR_BUMPER 375
#define MODELID_CAR_PANEL 376
#define MODELID_CAR_BONNET 377
#define MODELID_CAR_BOOT 378
#define MODELID_CAR_WHEEL 379
#define MODELID_BODYPART_1 380
#define MODELID_BODYPART_2 381

// PC has 20000. An id the data files give (IDE, IPL) up to MAX_DIRECT_MODEL_ID is the model's index, as on PC. A larger
// one gets one of the indices from there up (CModelInfo::GetIndexFromId), so any id works, but no more than
// NUM_MODEL_INFOS - MAX_DIRECT_MODEL_ID of those. Real names unknown
#define NUM_MODEL_INFOS 200000
#define MAX_DIRECT_MODEL_ID 170000  // real name unknown

// the model info stores' first blocks (ModelInfo.cpp), PC's sizes: a store grows when it's full (Store.h). Real names unknown: Android has the literals
#define NUM_ATOMIC_MODEL_INFOS 14000  // real name unknown
#define NUM_DAMAGE_ATOMIC_MODEL_INFOS 70  // real name unknown
#define NUM_LOD_ATOMIC_MODEL_INFOS 1  // real name unknown
#define NUM_TIME_MODEL_INFOS 169  // real name unknown
#define NUM_LOD_TIME_MODEL_INFOS 1  // real name unknown
#define NUM_WEAPON_MODEL_INFOS 51  // real name unknown
#define NUM_CLUMP_MODEL_INFOS 92  // real name unknown
#define NUM_VEHICLE_MODEL_INFOS 2000  // real name unknown; 212 on PC
#define NUM_PED_MODEL_INFOS 278  // real name unknown
#define NUM_2DEFFECTS 100  // real name unknown: the 2d effects the models' own effects come from (ms_2dEffectStore)

// Initialise's LOD distance for the car parts and body parts above. Real name unknown: Android has the literal
#define CAR_PART_LOD_DISTANCE 80.0f  // real name unknown

class CModelInfo
{
    static CBaseModelInfo *ms_modelInfoPtrs[NUM_MODEL_INFOS];
    static int32 ms_lastPositionSearched;

public:
    static void Initialise();
    static CBaseModelInfo *GetModelInfo(int32 nModelIndex);  // defined after the class
    static void ResetModelInfoSearch() { ms_lastPositionSearched = 0; }
    // an Int32 index here, a UInt16 on PC. Unlike GetModelInfo's, *pIndex is 0 when there's no such model
    static CBaseModelInfo *GetModelInfoUInt16(const char *pName, Int32 *pIndex);
    static CBaseModelInfo *GetModelInfo(const char *pName, int32 *pIndex);
    static CBaseModelInfo *GetModelInfo(const char *pName, int32 start, int32 end);
    static CBaseModelInfo *GetModelInfoFromHashKey(uint32 key, int32 *pIndex);
    static CStore<C2dEffect, NUM_2DEFFECTS> &Get2dEffectStore();
    static CAtomicModelInfo *AddAtomicModel(int32 index);
    static CDamageAtomicModelInfo *AddDamageAtomicModel(int32 index);
    static CLodAtomicModelInfo *AddLodAtomicModel(int32 index);
    static CTimeModelInfo *AddTimeModel(int32 index);
    static CLodTimeModelInfo *AddLodTimeModel(int32 index);
    static CWeaponModelInfo *AddWeaponModel(int32 index);
    static CClumpModelInfo *AddClumpModel(int32 index);
    static CVehicleModelInfo *AddVehicleModel(int32 index);
    static CPedModelInfo *AddPedModel(int32 index);
    // libGTASA's DWARF declares this (ModelInfo.h:75); no libGTASA unit defines it
    static void ConstructMloClumps();
    static void SetModelInfo(int32 index, CBaseModelInfo *pModelInfo)
    {
        ms_modelInfoPtrs[index] = pModelInfo;
        CBaseModelInfo::ms_bModelsChanged = true;
    }
    // not PC's: a data file's model id as the model's index, or -1 for one that can't be used: negative, or a large one
    // with no index left for it
    static int32 GetIndexFromId(int32 id);
    // not PC's, for common.bpc's models, whose ids many of the game's other models have. KeepGameModels, before its
    // IDEs are read, takes down the game's models and their names: a name the game has is always its own model's from
    // then on, for the scripts, the code (MatchAllModelStrings) and the game's own files. GetCommonIndexFromLine is
    // the index for the model of an IDE line, of ModelInfoType `type`: a car, a ped or a weapon goes over the game's
    // of its id, any other over one of the same name only. If the id is another model's of the game's, it gets an
    // index of its own, which GetCommonIndexFromId gives for that id in an IPL. All of them give -1 as GetIndexFromId.
    // Real names unknown
    static void KeepGameModels();
    static bool IsGameModel(int32 index);
    static bool IsCommonModel(int32 index);  // one of common.bpc's that isn't in place of the game's
    static int32 GetCommonIndexFromLine(int32 id, const char *pName, int32 type);
    static int32 GetCommonIndexFromId(int32 id);
    static int32 GetIdFromIndex(int32 index);  // the .ide's id, for messages: it goes through all of them
    // not PC's: the model with the key at the first index from `from` up, or else the last one below it, or -1: what
    // PC's loops over every model found
    static int32 FindKey(uint32 key, int32 from);
    // libGTASA's DWARF declares this (ModelInfo.h:103 private); no libGTASA unit defines it
private:
    static void RemoveModelInfo(int32);
public:
    static Bool8 IsCarModel(int32 index);
    static Bool8 IsHeliModel(int32 index);
    static Bool8 IsPlaneModel(int32 index);
    static Bool8 IsBoatModel(int32 index);
    static Bool8 IsTrainModel(int32 index);
    static Bool8 IsBikeModel(int32 index);
    static Bool8 IsFakePlaneModel(int32 index);
    static Bool8 IsMonsterTruckModel(int32 index);
    static Bool8 IsQuadBikeModel(int32 index);
    static Bool8 IsBmxModel(int32 index);
    static Bool8 IsTrailerModel(int32 index);
    static int32 IsVehicleModelType(int32 index);
    static void ReInit2dEffects();
    static void ShutDown();
    static CColModel &GetColModel(int32 i) { return GetModelInfo(i)->GetColModel(); }
    static CBoundingBox &GetBoundingBox(int32 i) { return GetModelInfo(i)->GetBoundingBox(); }
};

// after the class, where libGTASA's DWARF has it (ModelInfo.h:110), so GetColModel(int) and GetBoundingBox(int) in the
// class (82 and 83) call it before its body: cl 13 compiles them, and every caller, at the end of the unit (#3750)
inline CBaseModelInfo *CModelInfo::GetModelInfo(int32 nModelIndex)
{
    return ms_modelInfoPtrs[nModelIndex];
}
