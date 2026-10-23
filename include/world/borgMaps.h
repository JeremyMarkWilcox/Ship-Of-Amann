// The list of maps and their Borg files.
// Code: src/world/BorgMaps.cpp

#pragma once
#include "typedefs.h"


//data for each map "chunk".
// A plain struct: GCC 2.95 can't reach the fields of an anonymous struct in a
// union (it used to be a union with u16 arr[6]; use (u16 *)entry + n for that).
struct mapDataList {
    u16 mapShortA;
    u16 MapShortB;
    u16 borg5;
    u16 borg5_2;
    u16 borg9;
    u16 terrian;
};

extern mapDataList mapDataList_Overworld[];
extern mapDataList mapDataList_GoblinCamp[];
extern mapDataList mapDataList_PortSaiid[];
extern mapDataList mapDataList_Lighthouse[];
extern mapDataList mapDataList_GwerniaCastle[];
extern mapDataList mapDataList_GwerniaInteriors[];
extern mapDataList mapDataList_MiscInteriors[];
extern mapDataList mapDataList_Erromon[];
extern mapDataList mapDataList_Terminor[];
extern mapDataList mapDataList_Barrow[];
extern mapDataList mapDataList_RoogsCave[];
extern mapDataList mapDataList_JundarInteriors[];
extern mapDataList mapDataList_EhudTower[];
extern mapDataList mapDataList_Ugarit[];
extern mapDataList mapDataList_Ugarit2[];
extern mapDataList mapDataList_ChaosIsle[];
extern mapDataList mapDataList_Battlefeild[];


extern u16 gLoadedMapIndecies[22][30][3];
extern mapDataList* MapDataList_pointer;

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct BorgMaps {
    static void GetMapTerrain(s16 a, s16 b);
    static void ClearMapIndecies();
    static void WriteMapIndecies(mapDataList *list);
    static u16 GetMapData(mapDataList *m,u16 shortA,u16 shortB,u16 offset,u16 map);
    static u16 GetMapList(s16 map,s16 a,s16 b);
    static void SetBGM(u16* zones, u16 borg9, u16 withExpPak, u16 noExpPak);
    static u16 LoadMap(s16 map,s16 portal,s16 unused,bool keepState);
};