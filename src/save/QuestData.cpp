// =============================================================================
// Save: the save game ("quest data")
//
// Puts a whole game into a save file and takes it out again: the party
// (through saveParty), inventory, weather, sound volumes and screen mode
// (Save/Load), the event flags, the map position, the minimap, the voxel
// chart, the play time and a small picture of the screen (the snapshot)
// shown in the load menu. A CRC checks the file.
// (The original file name was ./src/questdata.cpp.)
//
// Used by: the save and load menus (Controller Pak), the memory maker.
//
// ROM: 0x1A310-0x1B030 (Rev 1); yaml name "questData"
// BUILD: questData 1a310
//
// All 19 functions match in C++.
// =============================================================================

#define FILENAME "./src/questdata.cpp"

#include "include_rom.h"
#include "globals.h"
#include "save/QuestData.h"
#include "save/SaveEntity.h"
#include "world/voxelChart.h"
#include "lib/CRC.h"
#include "port/save_order.h"   // PORT: the save's byte order (A4 M7)
#include "port/save_layout.h"  // PORT: the save's layout version (K1, B01)
#include "port/enhance.h"      // PORT (N10): the settings in the save
#include "port/save_extra.h"   // PORT (U29): the wind, the spell orders
#include "port/map_guard.h"    // PORT: map cell checks (K11a, B23)
#include "gameclasses/PlayerData.h" // PORT (K11b): the safe spots
#include "port/port_log.h"
#include "game/eventFlag.h"
#include "world/MiniMap.h"
#include "world/ZoneEngine.h"
#include "gameclasses/party.h"
#include "engine/graphics.h"
#include "port/save_picture.h"   // PORT (U58): the save's picture, sharp, beside the save
extern gfxManager gGfxManager;   // PORT (U58): its frame-buffer choice (engine/Gfx.cpp)

void selectResMode(u8 hiRes);   // switches between the low and high screen resolution

// Write the party, inventory, weather and options into `data`.
void QuestData::Save(u8* data) {
    u8 i;
    SaveFile sav;
    STACK_PAD(sav);
    WeatherTemp weather;
    STACK_PAD(weather);
    Party* party = PARTY;
    SaveParty::Init(&sav, data);
    SaveEntity::BenchParty(PARTY);
    SaveParty::SaveInGameTime(&sav);
    SaveParty::SaveGold(&sav);
    SaveParty::SaveTimer(&sav, party->TimeRunning);
    SaveParty::SaveTimer(&sav, party->timeWalking);
    SaveParty::SaveTimer(&sav, party->timeSneaking);
    // PORT (U29, SV-02): each member's sheet from the copy BenchParty just made, its spell and potion effects from the
    // member himself: the copy has none (SaveEntity::Copy copies no effects), so the ROM saved empty effect slots and a
    // potion drunk on the map was lost by any save
    Port_SaveSheetEffects(&sav, SaveEntity::GetMember(0), party->Members[0]);
    SaveParty::SaveAlaron(&sav, SaveEntity::GetMember(0));
    for (i = 1; i < MAXPARTY; i++) Port_SaveSheetEffects(&sav, SaveEntity::GetMember(i), party->Members[i]);
    for (; i < 9; i++) SaveParty::SaveCharSheet(&sav, SaveEntity::GetMember(i));   // the benched members
    party->Inventory->Save(&sav);
    memcpy(&weather, &gWeatherTemp, 16);
    weather.PrecipScale *= 1000.0f;   // floats are saved as thousandths
    weather.FogFloat *= 1000.0f;
    weather.ThunderFloat *= 1000.0f;
    SaveParty::SaveBits(&sav, (u32)weather.PrecipScale, SaveBits_Float);
    SaveParty::SaveBits(&sav, (u32)weather.FogFloat, SaveBits_Float);
    SaveParty::SaveBits(&sav, (u32)weather.ThunderFloat, SaveBits_Float);
    SaveParty::SaveBits(&sav, weather.precip, SaveBits_Byte);
    float sfx = gGlobals.VolSFX;   // (also saved as thousandths)
    float bgm = gGlobals.VolBGM;
    sfx *= 1000.0f;
    bgm *= 1000.0f;
    // PORT: to the nearest thousandth (cut off, 0.72 was saved as 0.719, and each save and load took another thousandth)
    SaveParty::SaveBits(&sav, (u32)(sfx + 0.5f), SaveBits_Float);
    SaveParty::SaveBits(&sav, (u32)(bgm + 0.5f), SaveBits_Float);
    SaveParty::SaveBits(&sav, gGlobals.scene.ResolutionSelect, SaveBits_Bool);
    Port_EnhanceSaveBits(&sav);   // PORT (N10, Q20): this game's enhancement settings (layout version 2)
    Port_SaveExtraBits(&sav);     // PORT (U29, SV-01 / SV-03): the wind, the spell orders (layout version 3)
}

// Read the party, inventory, weather and options from `data`.
void QuestData::Load(u8* data) {
    u8 i;
    SaveFile sav;
    STACK_PAD(sav);
    WeatherTemp weather;
    STACK_PAD(weather);
    Party* party = PARTY;
    SaveParty::Init(&sav, data);
    SaveParty::LoadInGameTime(&sav);
    party->Free();
    party->Init();
    party->Gold = SaveParty::LoadGold(&sav);
    party->TimeRunning = SaveParty::LoadTimer(&sav);
    party->timeWalking = SaveParty::LoadTimer(&sav);
    party->timeSneaking = SaveParty::LoadTimer(&sav);
    party->Members[0] = SaveParty::LoadCharSheetEffects(&sav);
    SaveParty::LoadAlaron(&sav, party->Members[0]);
    // PORT (U41, B93; the story run's M42, 2026-11-24): the Shadow merge adds 5 to Alaron's protection
    // (ShadowMergeBoost), a value the save doesn't keep: a load builds it again from his entity row and his gear, and the
    // merge's 5 was lost for the rest of the game. Given back while the merge's flag is set (the flags are loaded first).
    if (party->Members[0] && getEventFlag(FLAG_ShadowMerge)) party->Members[0]->EXP->protection += 5;
    party->PartySize++;
    for (i = 1; i < MAXPARTY; i++) {
        party->Members[i] = SaveParty::LoadCharSheetEffects(&sav);
        if (party->Members[i]) party->PartySize++;
    }
    for (; i < 9; i++) SaveEntity::LoadMember(SaveParty::LoadCharSheet(&sav), i);   // the benched members
    party->Inventory->Load(&sav);
    weather.PrecipScale = (float)SaveParty::LoadBits(&sav, SaveBits_Float);
    weather.FogFloat = (float)SaveParty::LoadBits(&sav, SaveBits_Float);
    weather.ThunderFloat = (float)SaveParty::LoadBits(&sav, SaveBits_Float);
    weather.precip = SaveParty::LoadBits(&sav, SaveBits_Byte);
    weather.PrecipScale *= (1.0f / 1000);
    weather.FogFloat *= (1.0f / 1000);
    weather.ThunderFloat *= (1.0f / 1000);
    World::SetWithWeatherTemp(TerrainPointer, &weather);
    memcpy(&gWeatherTemp, &weather, 16);   // (memcpy, as in Save: a struct copy keeps an extra register)
    LoadedGameSaveFlag = 1;
    float sfx = (float)SaveParty::LoadBits(&sav, SaveBits_Float);
    float bgm = (float)SaveParty::LoadBits(&sav, SaveBits_Float);
    sfx *= (1.0f / 1000);
    bgm *= (1.0f / 1000);
    gGlobals.VolSFX = sfx;
    gGlobals.VolBGM = bgm;
    selectResMode((u8)SaveParty::LoadBits(&sav, SaveBits_Bool));
    // PORT (N10, Q20): the game's own settings come back with it; an older save takes the title's new-game choices
    if (gPortSaveLayout >= PORT_SAVE_LAYOUT_N10) Port_EnhanceLoadBits(&sav);
    else Port_EnhanceLoadDefaults();
    // PORT (U29, SV-01 / SV-03): the wind and the spell orders; an older save: the wind from its weather
    if (gPortSaveLayout >= PORT_SAVE_LAYOUT_U29) Port_LoadExtraBits(&sav);
    else Port_SaveExtraDefaults();
}

// Write the voxel chart (which map objects have been used) into `out`.
void QuestData::SaveVoxelChart(u8* out) {
    u8* chart = (u8*)voxelChart;
    *out = voxelChartIndex;
    out++;
    u16 i;
    for (i = 0; i < sizeof(voxelChartIndecies); i++, out++) *out = voxelChartIndecies[i];
    for (i = 0; i < sizeof(voxelChart); i++, out++) *out = *chart++;
}

// Read the voxel chart from `in`.
void QuestData::LoadVoxelChart(u8* in) {
    u8* chart = (u8*)voxelChart;
    voxelChartIndex = *in;
    in++;
    u16 i;
    for (i = 0; i < sizeof(voxelChartIndecies); i++) voxelChartIndecies[i] = *in++;
    for (i = 0; i < sizeof(voxelChart); i++) *chart++ = *in++;
}

// Is the save file's checksum right?
u8 QuestData::VerifyChecksum(SaveDatStruct* save) {
    return Port_SaveVerifyChecksum(save);   // PORT: over the save's N64 form (port/save_order.h)
}

// Copy the screen snapshot (if there is one) to `out`.
void QuestData::CopySnapshot(void* out) {
    if (gQuestdataSnapshot) memcpy(out, gQuestdataSnapshot, SNAPSHOT_SIZE);
}

// Copy an item ID if there is one.
void QuestData::SaveItemID(ItemID* to, ItemID* from) {
    if (from) *to = *from;
}

// Fill in the save file's header: Alaron's name, the play time and the party.
void QuestData::SavePartyPlaytime(SavePartyHeader* header) {
    Party* party = PARTY;
    CharSheet* alaron = party->GetMemberById(gEntityDB->entities[EntInd_Alaron].ID);
    header->time = TerrainPointer->PlayTime;
    N64strcpy(header->name, alaron->name);
    for (u8 i = 0; i < MAXPARTY; i++) SaveItemID(&header->party[i], &party->Members[i]->ID);
}

// Copy the player's map position into `out` (if `copy`).
void QuestData::CopyEngineZone(mapFloatDat* out, u32 copy) {
    if (copy) {
        SaveEngineZone(gPlayer, &gGlobals.gameVars.MapFloatDatEntry);
        COPY(out, &gGlobals.gameVars.MapFloatDatEntry);
        // PORT (K11b, B13/B23): saved while not on the ground (falling, or past the world's edge): the save keeps his
        // last safe spot and its cell instead, so it can't hold a spot in the air or a void. (On the save's copy
        // only: the zone's own entry, which a battle returns him to, stays the game's.)
        if (gPlayer && gPlayer->isAlaron) {
            vec3f* pos = &gPlayer->collision.pos;
            vec2f* cell = &gGlobals.gameVars.mapCellSize;
            bool outside = pos->x < 0.0f || pos->z < 0.0f || pos->x > cell->x || pos->z > cell->y;
            bool falling = gPlayer->collision.vel.y < -0.05f;
            if (outside || (falling && !gPlayer->collision.hits)) {
                Port_Log("save: not on the ground at (%.1f, %.1f, %.1f): the last safe spot (%.1f, %.1f, %.1f) of cell (%d, %d)",
                         pos->x, pos->y, pos->z, player_coords[0].x, player_coords[0].y, player_coords[0].z,
                         map_shorts[0][0], map_shorts[0][1]);
                out->playerVec3 = player_coords[0];
                out->MapShort1 = map_shorts[0][0];
                out->MapShort2 = map_shorts[0][1];
            }
        }
    }
}

// Write everything into the parts of a save file.
void QuestData::SaveToFile(SaveDatPointers* p, u32 copy) {
    Port_SaveLayoutBegin(p->datStart);   // PORT (K1): the version byte, and the newest widths
    Port_SaveStampWrite(p->datStart);    // PORT (S10): when it was made, for the title's Continue
    SavePartyPlaytime(p->savePartyHead);
    CopyEngineZone(p->mapdata, copy);
    SaveGameState(gameStates, p->EventFlags);
    MiniMap_Save(p->minimap);
    Save(p->gamestate);
    SaveVoxelChart(p->voxelChart);
}

// Make a complete save file in `save` (with snapshot and checksum).
u8 QuestData::InitSaveFile(SaveDatStruct* save) {
    SaveDatPointers p;
    STACK_PAD(p);
    SetPointers(save, &p);
    CLEAR(save);
    SaveToFile(&p, true);
    CopySnapshot(p.screenshot);
    if (gQuestdataSnapshot) Port_SavePictureStore(p.screenshot, SNAPSHOT_SIZE);   // PORT (U58): its sharp picture beside it
    Port_SaveSetChecksum(save);   // PORT: over the save's N64 form (port/save_order.h)
    return true;
}

// The ROM computes every part's address in the same register, one after the other:
// the original went through one reused variable (`part`).
// PORT: decltype (was GCC's __typeof__, which MSVC lacks)
#define SET_PART(field, value) part = (u8*)(value); p->field = (std::remove_reference_t<decltype(p->field)>)part

// Point `p` at the parts of save file `save`.
void QuestData::SetPointers(SaveDatStruct* save, SaveDatPointers* p) {
    u8* part;
    SET_PART(mapdata, &save->mapDat);
    SET_PART(EventFlags, save->flags);
    SET_PART(screenshot, save->screenshot);
    SET_PART(minimap, save->minimap);
    SET_PART(gamestate, save->gameState);
    SET_PART(datStart, save);
    SET_PART(savePartyHead, &save->headerDat);
    SET_PART(voxelChart, save->voxelChart);
}

// Point `p` at the parts of a memory maker record (Jumper Pak saves).
void QuestData::SetPointers(MemoryMakerStruct* mm, SaveDatPointers* p) {
    u8* part;
    SET_PART(mapdata, &mm->mapData);
    SET_PART(EventFlags, mm->flags);
    SET_PART(minimap, mm->minimapDat);
    SET_PART(gamestate, mm->gameState);
    SET_PART(datStart, mm);
    SET_PART(savePartyHead, &mm->header);
    SET_PART(voxelChart, mm->voxelChart);
}

// Read everything from the parts of a save file (and go to the saved place
// if `teleport`).
void QuestData::LoadFile(SaveDatPointers* p, u32 teleport) {
    memset_voxelChart();
    LoadGameState(gameStates, p->EventFlags);
    setEventFlag(FLAG_NewJournalEntry, false);
    Teleport(p->mapdata, teleport);
    MiniMap_Load(p->minimap);
    Port_SaveLayoutRead(p->datStart);   // PORT (K1): the bit stream's widths follow the save's version
    Load(p->gamestate);
    Port_SaveLayoutEnd();
    LoadVoxelChart(p->voxelChart);
    TerrainPointer->PlayTime = p->savePartyHead->time;
    if (teleport) {
        Port_FirmPlacesForget();   // PORT FIX: (PlayerData.h)
        engineZone_flag = 0;
        gGlobals.playerCharStruct.mapLoadBool = 1;
        p->mapdata->mapDatB = -1;
        gGlobals.gameVars.mapDatB = -1;
        gGlobals.gameVars.MapFloatDatEntry.mapDatB = -1;
    }
}

// Load a save file read from the Controller Pak.
u8 QuestData::LoadFromMemPak(SaveDatStruct* save, s32 unused) {
    SaveDatPointers p;
    STACK_PAD(p);
    SetPointers(save, &p);
    LoadFile(&p, true);
    return true;
}

// Take a small picture of the screen for the save file (once).
void QuestData::TakeSnapshot(void) {
    if (!gQuestdataSnapshot) {
        ALLOCS(gQuestdataSnapshot, SNAPSHOT_SIZE, 648);
        // The middle of a 320x240 screen, scaled to the real resolution below.
        u16 left = 80, top = 60, right = 240, bottom = 180;
        u16 h = Graphics::GetHRes();
        u16 v = Graphics::GetVRes();
        float hScale = h / 320.0f;
        float vScale = v / 240.0f;
        left = (u16)(left * hScale);
        top = (u16)(top * vScale);
        right = (u16)(right * hScale);
        bottom = (u16)(bottom * vScale);
        Graphics::getGfxLastFrame(gQuestdataSnapshot, SNAPSHOT_H, SNAPSHOT_V, 0x10, left, top, right, bottom);
        Port_SavePictureCapture(gGfxManager.bufferChoice);   // PORT (U58): the whole screen, sharp, from the same frame
        CLEAR(&gWeatherTemp);
        World::GetWeatherTemp(TerrainPointer, &gWeatherTemp);
    }
}

// Free the screen picture again.
void QuestData::FreeSnapshot(void) {
    FREEPTR(gQuestdataSnapshot, 689);
    Port_SavePictureClear();   // PORT (U58)
}

// Move the player to the saved map position (if `teleport`).
void QuestData::Teleport(mapFloatDat* pos, u32 teleport) {
    mapFloatDat* entry = &gGlobals.gameVars.MapFloatDatEntry;
    // PORT (K11a, B23): a saved cell that isn't in its region, or a position that isn't a number, would CRASH the
    // load, and so would a position past the cell's edge where no cell lies beyond (a save made there crashed on every
    // load): the cell's middle, from above (the ground is found as for any warp; a missing cell: the region's first).
    if (teleport) {
        vec3f* v = &pos->playerVec3;
        // (a cell's positions run from 0 to its size, 100 or 150: a negative one is past an edge; past the far edge
        // shows as more than 150)
        bool bad = v->x != v->x || v->y != v->y || v->z != v->z || v->y > 1e6f || v->y < -1e6f || v->x > 1e6f ||
                   v->x < -1e6f || v->z > 1e6f || v->z < -1e6f;
        // past a near edge: one unit inside it, at the saved height (the player stood on the ground there)
        if (!bad && (v->x < 0.0f || v->z < 0.0f)) {
            Port_Log("save: the saved position (%.1f, %.1f, %.1f) is past the cell's edge: one unit inside it", v->x, v->y, v->z);
            if (v->x < 0.0f) v->x = 1.0f;
            if (v->z < 0.0f) v->z = 1.0f;
        }
        if (!Port_MapCellExists(pos->mapDatA, pos->MapShort1, pos->MapShort2)) {
            int x, y;
            if (!Port_MapFirstCell(pos->mapDatA, &x, &y)) {
                pos->mapDatA = 0;
                Port_MapFirstCell(0, &x, &y);
            }
            Port_Log("save: cell (%d, %d) isn't in region %d: the region's first cell (%d, %d) instead", pos->MapShort1,
                     pos->MapShort2, pos->mapDatA, x, y);
            pos->MapShort1 = (s16)x;
            pos->MapShort2 = (s16)y;
            bad = true;
        }
        if (bad) {
            Port_Log("save: the saved position (%.1f, %.1f, %.1f) isn't usable: the cell's middle", v->x, v->y, v->z);
            v->x = 50.0f;
            v->y = 50.0f;
            v->z = 50.0f;
        }
    }
    if (teleport) {
        COPY(entry, pos);
        gGlobals.playerCharStruct.mapLoadBool = 1;
        if (gPlayer) set_teleport_obj_loadgame(pos->mapDatA, pos->MapShort1, pos->MapShort2, &pos->playerVec3);
    }
}

// After loading a game, set the saved weather again (once).
void QuestData::SetWeather(void) {
    if (LoadedGameSaveFlag) {
        LoadedGameSaveFlag = false;
        World::SetWithWeatherTemp(TerrainPointer, &gWeatherTemp);
        Port_SaveExtraWeatherAgain();   // PORT (U29, SV-01): the wind with it
    }
}
