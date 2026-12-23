#pragma once

#include "dma.h"

// a name's index before the game looks it up (MatchAllModelStrings): no model's and no entity's (theirs is -1 without a
// model). PC's are UInt16, whose -1 was 65535, a model index like any other with the larger table here. Real name unknown
#define MODEL_INDEX_UNSET 0x7fffffff  // real name unknown

extern Int32 MI_HARVESTERBODYPART1;
extern Int32 MI_HARVESTERBODYPART2;
extern Int32 MI_HARVESTERBODYPART3;
extern Int32 MI_HARVESTERBODYPART4;
extern Int32 MI_GRASSHOUSE;
extern Int32 MI_GRASSPLANT;
extern Int32 MI_MONEY;
extern Int32 MI_NITRO_BOTTLE_SMALL;
extern Int32 MI_NITRO_BOTTLE_LARGE;
extern Int32 MI_NITRO_BOTTLE_DOUBLE;
extern Int32 MI_HYDRAULICS;
extern Int32 MI_STEREO_UPGRADE;
extern Int32 MI_OFFROAD_WHEEL;
extern Int32 MI_PICKUP_ADRENALINE;
extern Int32 MI_PICKUP_BODYARMOUR;
extern Int32 MI_PICKUP_HEALTH;
extern Int32 MI_PICKUP_PROPERTY;
extern Int32 MI_PICKUP_PROPERTY_FORSALE;
extern Int32 MI_PICKUP_KILLFRENZY;
extern Int32 MI_PICKUP_2P_KILLFRENZY;
extern Int32 MI_PICKUP_BONUS;
extern Int32 MI_PICKUP_CLOTHES;
extern Int32 MI_OYSTER;
extern Int32 MI_HORSESHOE;
extern Int32 MI_PICKUP_INFO;
extern Int32 MI_PICKUP_BRIBE;
extern Int32 MI_PICKUP_CAMERA;
extern Int32 MI_PICKUP_REVENUE;
extern Int32 MI_PICKUP_SAVEGAME;
extern Int32 MI_JELLYFISH;
extern Int32 MI_JELLYFISH01;
extern Int32 MI_COLLECTABLE1;
extern Int32 MI_CARMINE;
extern Int32 MI_NAUTICALMINE;
extern Int32 MI_BRIEFCASE;
extern Int32 MI_BEACHBALL;
extern Int32 MI_BUOY;
extern Int32 MI_ROADWORKBARRIER1;
extern Int32 MI_ROADBLOCKFUCKEDCAR1;
extern Int32 MI_ROADBLOCKFUCKEDCAR2;
extern Int32 MI_BEACHBALL;
extern Int32 MI_BEACHTOWEL01;
extern Int32 MI_BEACHTOWEL04;
extern Int32 MI_SAMSITE;
extern Int32 MI_SAMSITE2;
extern Int32 MI_TRAINCROSSING;
// Android calls these MI_FIRE_HYDRANT, MI_MLAMPPOST, MI_SINGLESTREETLIGHTS1 to 3, MI_DOUBLESTREETLIGHTS, MI_TRAINCROSSING1, MI_MAGNOCRANE,
// MI_CRANETROLLEY and MI_QUARRYCRANE_ARM: these are the binary's names for them
extern Int32 miFireHydrant;
extern Int32 MI_PARKINGMETER;
extern Int32 miParkingmeterG;
extern Int32 miMagnocrane5SFS;
extern Int32 miBonyrdwindsock;
extern Int32 miMlamppost;
extern Int32 miLamppost1;
extern Int32 miLamppost2;
extern Int32 miLamppost3;
extern Int32 miDoublestreetlight1;
extern Int32 miTraincross1;
extern Int32 miMagnoCrane03;
extern Int32 miTwrCraneM02;
extern Int32 miQuarryCranearm;
// Android's MI_RCBOMB
extern Int32 miRcbomb;
// Android's MI_IMY_SHASH_WALL
extern Int32 miImySmashWall;
extern Int32 MI_GRASSHOUSE;
// Android's MI_GANG_SMOKE
extern Int32 miCjCiggy;
// Android's name for it, which PedGroup.cpp and TaskGangs.cpp read
#define MI_GANG_SMOKE miCjCiggy
// Android's (ModelIndices.h:158, after MI_GANG_SMOKE); ModelIndices.cpp defines it
extern Int32 MI_RHYMESBOOK;
extern Int32 MI_TRAFFICLIGHTS;
extern Int32 MI_ESCALATORSTEP;
extern Int32 MI_ESCALATORSTEP8;
extern Int32 MI_TRAFFICLIGHTS_VERTICAL;
extern Int32 MI_TRAFFICLIGHTS_MIAMI;
extern Int32 MI_TRAFFICLIGHTS_VEGAS;
extern Int32 MI_TRAFFICLIGHTS_TWOVERTICAL;
extern Int32 MI_TRAFFICLIGHTS_3;
extern Int32 MI_TRAFFICLIGHTS_4;
extern Int32 MI_TRAFFICLIGHTS_5;
extern Int32 MI_TRAFFICLIGHTS_GAY;
extern Int32 MI_PHONEBOOTH1;
extern Int32 MI_FLARE;
extern Int32 MI_OBJECTFORMAGNOCRANE1;
extern Int32 MI_OBJECTFORMAGNOCRANE2;
extern Int32 MI_OBJECTFORMAGNOCRANE3;
extern Int32 MI_OBJECTFORMAGNOCRANE4;
extern Int32 MI_OBJECTFORMAGNOCRANE5;
extern Int32 MI_OBJECTFORBUILDINGSITECRANE1;
extern Int32 MI_CRANE_HARNESS;
extern Int32 MI_CRANE_MAGNET;
extern Int32 MI_QUARY_ROCK1;
extern Int32 MI_QUARY_ROCK2;
extern Int32 MI_QUARY_ROCK3;
extern Int32 MI_DEAD_TIED_COP;
extern Int32 MI_WRECKING_BALL;
extern Int32 MI_WONG_DISH;
extern Int32 MI_KMB_ROCK;
extern Int32 MI_KMB_PLANK;
extern Int32 MI_KMB_BOMB;
extern Int32 MI_MINI_MAGNET;
extern Int32 MI_PARKBENCH;
extern Int32 miWastebin;
extern Int32 miBin1;
extern Int32 miPostbox1;
extern Int32 miNewsstand1;
extern Int32 miTrafficcone;
extern Int32 miDump1;
extern Int32 miBussign1;
extern Int32 miNoparkingsign;
extern Int32 miPhonesign;
extern Int32 miBollardlight;
extern Int32 miParktable1;
extern Int32 miTelgrphpole02;
extern Int32 miRoadworkbarrier;
extern Int32 miStreetlamp1;
extern Int32 miStreetlamp2;
// Android's MI_GANG_DRINK
extern Int32 miCjBearBottle;
// Android's name for it, which PedGroup.cpp and TaskGangs.cpp read
#define MI_GANG_DRINK miCjBearBottle
extern Int32 MI_POOL_CUE_BALL;

void TestModelIndices();
// Android's MI_LOUNGE_WOOD_UP, MI_LOUNGE_TOWEL_UP, MI_LOUNGE_WOOD_DN, MI_LOTION, MI_BEACHTOWEL02 and MI_BEACHTOWEL03
extern Int32 miLoungeWoodUp;
extern Int32 miLoungeTowelUp;
extern Int32 miLoungeWoodDn;
extern Int32 miLotion;
extern Int32 miBeachtowel02;
extern Int32 miBeachtowel03;

// InitModelIndices's other indices. The mi* ones are the binary's names; Android's are in the comments
extern Int32 miDocCraneCab0;  // Android's MODELID_CRANE_1
extern Int32 miDocCraneCab01;  // Android's MODELID_CRANE_2
extern Int32 miDocCraneCab02;  // Android's MODELID_CRANE_3
extern Int32 miDocCraneCab03;  // Android's MODELID_CRANE_4
extern Int32 miBoatcraneleg0;  // Android's MODELID_CRANE_5
extern Int32 miLODnetopa0;  // Android's MODELID_CRANE_6
extern Int32 miMallFans;  // Android's MI_MALLFAN
extern Int32 miHtlFanRotateNt;  // Android's MI_HOTELFAN_NIGHT
extern Int32 miHtlFanRotateDy;  // Android's MI_HOTELFAN_DAY
extern Int32 miHotroomfan;  // Android's MI_HOTROOMFAN
extern Int32 MI_TELLY;
extern Int32 MI_GLASS1;
extern Int32 MI_GLASS8;
extern Int32 MI_EXPLODINGBARREL;
extern Int32 MI_PICKUP_INFO;
extern Int32 MI_PICKUP_BONUS;
extern Int32 MI_PICKUP_BRIBE;
extern Int32 MI_PICKUP_KILLFRENZY;
extern Int32 MI_PICKUP_CAMERA;
extern Int32 miGunPara;  // Android's MI_PICKUP_PARACHUTE
extern Int32 MI_PICKUP_REVENUE;
extern Int32 MI_PICKUP_SAVEGAME;
extern Int32 MI_PICKUP_CLOTHES;
extern Int32 mi2player;  // Android's MI_PICKUP_2P_COOP
extern Int32 miParaPack;  // Android's MI_PARACHUTE_BACKPACK
extern Int32 MI_OYSTER;
extern Int32 MI_HORSESHOE;
extern Int32 miLamppost1_1;  // Android's MI_LAMPPOST1
extern Int32 miLittlehaPolice;  // Android's MI_LITTLEHA_POLICE
extern Int32 miTrafficlight1_0;  // Android's MI_TRAFFICLIGHT01
extern Int32 miOdLightbeam;  // Android's MI_LIGHTBEAM
extern Int32 miApRadar101;  // Android's MI_AIRPORTRADAR
extern Int32 miSandcastle1;  // Android's MI_SANDCASTLE1
extern Int32 miSandcastle2;  // Android's MI_SANDCASTLE2
extern Int32 miFish1single;  // Android's MI_FISH1SINGLE
extern Int32 miFish1s;  // Android's MI_FISH1S
extern Int32 miFish2single;  // Android's MI_FISH2SINGLE
extern Int32 miFish2s;  // Android's MI_FISH2S
extern Int32 miFish3single;  // Android's MI_FISH3SINGLE
extern Int32 miFish3s;  // Android's MI_FISH3S
extern Int32 miTurtle;  // Android's MI_TURTLE
extern Int32 miDolphin;  // Android's MI_DOLPHIN
extern Int32 miShark;  // Android's MI_SHARK
extern Int32 miSubmarine;  // Android's MI_SUBMARINE
extern Int32 miBlimpNight;  // Android's MI_BLIMP_NIGHT
extern Int32 miBlimpDay;  // Android's MI_BLIMP_DAY
extern Int32 miYtMainBody;  // Android's MI_YT_MAIN_BODY
extern Int32 miYtMainBody2;  // Android's MI_YT_MAIN_BODY2
extern Int32 miBballCol;  // Android's MI_BASKETBALL
extern Int32 miPunchbagnu;  // Android's MI_PUNCHBAG
extern Int32 miImyBbox;  // Android's MI_IMY_GRAY_CRATE
extern Int32 miBarBarrier10;  // Android's MI_FENCE
extern Int32 miBarBarrier12;  // Android's MI_FENCE2
extern Int32 miBomb;  // Android's MI_FREEFALL_BOMB
extern Int32 miAbCarcass;  // Android's MI_HANGING_CARCASS
extern Int32 miKmbAtm3;  // Android's MI_ATM

// inline in Android's (modelindices.h lines 981-984 in its DWARF); PC's out-of-line copy is 59f050, among HandObject.cpp's
inline bool IsMIMagnet(UInt32 MI)
{
    return MI == MI_CRANE_MAGNET || MI == MI_CRANE_HARNESS || MI == MI_MINI_MAGNET || MI == MI_WRECKING_BALL ? true : false;
}
