// QuestData: saving and loading the game's quest state.
// Code: src/save/QuestData.cpp

#pragma once

#include "save/savefiles.h"
#include "globals.h"
#include "world/world.h"
#include "engine/memaker.h"

#define SNAPSHOT_H 0x40
#define SNAPSHOT_V 0x20
//size of 16-bit snapshot.
#define SNAPSHOT_SIZE (SNAPSHOT_H*SNAPSHOT_V*2)

//used for thumbnail of save file
extern void* gQuestdataSnapshot;
extern u32 LoadedGameSaveFlag;
extern WeatherTemp gWeatherTemp;

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct QuestData {
    static void Save(u8 *data);
    static void Load(u8 *data);
    static void SaveVoxelChart(u8 *out);
    static void LoadVoxelChart(u8 *in);
    static u8 VerifyChecksum(SaveDatStruct *p);
    static void CopySnapshot(void *out);
    static void SaveItemID(ItemID *to, ItemID *from);
    static void SavePartyPlaytime(SavePartyHeader *header);
    static void CopyEngineZone(mapFloatDat *out, u32 copy);  // u32 (also SaveToFile): not masked in the ROM
    static void SaveToFile(SaveDatPointers *p, u32 copy);
    static u8 InitSaveFile(SaveDatStruct *save);
    static void SetPointers(SaveDatStruct *save, SaveDatPointers *p);
    static void SetPointers(MemoryMakerStruct *mm, SaveDatPointers *p);
    static void LoadFile(SaveDatPointers *p, u32 teleport);
    static u8 LoadFromMemPak(SaveDatStruct *save, s32 unused = 0); // (one caller passes a 0 that is not used)
    static void TakeSnapshot(void);
    static void FreeSnapshot(void);
    static void Teleport(mapFloatDat *pos,u32 teleport);
    static void SetWeather(void);  
};