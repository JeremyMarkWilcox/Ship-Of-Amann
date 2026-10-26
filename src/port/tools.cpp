// PORT: test tools (stage T): see port/tools.h.
#include "port/tools.h"
#include "port/port_log.h"
#include "port/boot.h"
#include "globals.h"
#include "combat/CombatStruct.h"
#include "combat/CombatEntity.h"
#include "lib/CRC.h"
#include "save/QuestData.h"
#include "save/savefiles.h"
#include "world/Sky.h"
#include "world/ZoneEngine.h"
#include "world/borgMaps.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>
#include <filesystem>
#include <fstream>

namespace {
int sTurbo = 1;
bool sSkip = false;
int sSkipRead = 0;
int sBattle = 0;        // 0 nothing, 1 win asked, 2 lose asked
int sBattleEndTurn = 0; // reads left to press Z after the deaths
} // namespace

void Port_ToolsSetTurbo(int retracesPerFrame) {
    int n = retracesPerFrame < 1 ? 1 : retracesPerFrame > 16 ? 16 : retracesPerFrame;
    if (n == sTurbo) return;
    sTurbo = n;
    Port_Log("tools: turbo x%d", n);
}
int Port_ToolsTurbo() {
    return sTurbo;
}

void Port_ToolsSetSkip(bool on) {
    if (on == sSkip) return;
    sSkip = on;
    sSkipRead = 0;
    Port_Log("tools: skip %s", on ? "on" : "off");
}
bool Port_ToolsSkip() {
    return sSkip;
}
void Port_ToolsSkipPad(u16* buttons) {
    if (!sSkip || !Port_GameBooted()) return;
    // a press one read in eight (the game sees a press on the change, and holding would repeat nothing)
    int read = sSkipRead++;
    if (read % 8 != 0) return;
    Port_GameStatus st;
    Port_GetGameStatus(&st);
    if (st.appState != 1) return;
    switch (st.gameState) {
        case 14: *buttons |= 0x1000; break;   // a cinematic: Start skips it
        case 12: *buttons |= 0x8000; break;    // a dialogue: A through the lines
        case 6: *buttons |= (read / 8) % 2 ? 0x8000 : 0x4000; break;   // after a battle: B leaves the results pages, A takes the loot
        default: break;
    }
}

void Port_ToolsRequestBattle(bool win) {
    sBattle = win ? 1 : 2;
}
void Port_ToolsBattleTick(u16* buttons) {
    if (sBattleEndTurn > 0) {   // Z every half second until the battle ends (the turn must end for the game to count)
        if (gGlobals.gameStateA != GameStateA_Combat) sBattleEndTurn = 0;
        else if (--sBattleEndTurn % 30 == 0) *buttons |= 0x2000;
        return;
    }
    if (!sBattle) return;
    bool win = sBattle == 1;
    sBattle = 0;
    if (!Port_GameBooted() || gGlobals.gameStateA != GameStateA_Combat || !gCombatP) {
        Port_Log("tools: %s the battle: not in a battle", win ? "win" : "lose");
        return;
    }
    int died = 0;
    for (u32 i = 0; i < gCombatP->EntCount; i++) {
        CombatEntity* ent = gCombatP->combatEnts[i];
        if (!ent || !ent->charSheetP || ent->Flag6() || Entity::isDead(ent->charSheetP)) continue;
        bool enemy = ent->Flag4() != 0;
        if (enemy != win) continue;   // win: the enemies die; lose: the party does
        Entity::DoubleTap(ent->charSheetP);   // (the game's finishing blow: level, endurance and stamina to 0)
        ent->Death();
        died++;
    }
    if (win) gCombatP->enemy_index = 12;   // (no reinforcements: they are given up)
    sBattleEndTurn = 30 * 40;   // (up to twenty seconds of Z)
    Port_Log("tools: %s the battle: %d fighter(s) died", win ? "win" : "lose", died);
}

// T5 the save library
namespace {
std::string sSaveFolder;
std::string sSaveRequest, sLoadRequest;
std::vector<std::string> sSaveNames;
std::string SavePath(const std::string& name) {
    return (std::filesystem::path(sSaveFolder) / (name + ".sav")).string();
}
const char kSaveMagic[8] = { 'A', 'M', 'A', 'N', 'N', 'S', 'V', '1' };
} // namespace

void Port_ToolsSetSaveFolder(const char* folder) {
    sSaveFolder = folder;
}
void Port_ToolsRequestSave(const char* name) {
    sSaveRequest = name && *name ? name : "quick";
}
void Port_ToolsRequestLoad(const char* name) {
    sLoadRequest = name && *name ? name : "quick";
}
void Port_ToolsSaveTick() {
    if (sSaveRequest.empty() && sLoadRequest.empty()) return;
    if (!Port_GameBooted() || gGlobals.appstate != 1 || gGlobals.gameStateA != GameStateA_1 || !PARTY || !gPlayer ||
        !TerrainPointer) {
        Port_Log("tools: %s '%s': only while walking on a map", sSaveRequest.empty() ? "load" : "save",
                 sSaveRequest.empty() ? sLoadRequest.c_str() : sSaveRequest.c_str());
        sSaveRequest.clear();
        sLoadRequest.clear();
        return;
    }
    if (!sSaveRequest.empty()) {
        std::string name = sSaveRequest;
        sSaveRequest.clear();
        static SaveDatStruct save;
        CRCTable::Init();   // as the save menu does
        QuestData::InitSaveFile(&save);
        std::error_code ec;
        std::filesystem::create_directories(sSaveFolder, ec);
        std::ofstream out(SavePath(name), std::ios::binary);
        if (!out) {
            Port_Log("tools: save '%s': couldn't write %s", name.c_str(), SavePath(name).c_str());
            return;
        }
        out.write(kSaveMagic, sizeof(kSaveMagic));
        out.write((const char*)&save, sizeof(save));
        Port_Log("tools: saved '%s' (%s, play time %d, at (%.1f, %.1f))", name.c_str(), save.headerDat.name,
                 save.headerDat.time, gPlayer->collision.pos.x, gPlayer->collision.pos.z);
        return;
    }
    std::string name = sLoadRequest;
    sLoadRequest.clear();
    static SaveDatStruct save;
    std::ifstream in(SavePath(name), std::ios::binary);
    char magic[8];
    if (!in || !in.read(magic, sizeof(magic)) || memcmp(magic, kSaveMagic, sizeof(magic)) != 0 ||
        !in.read((char*)&save, sizeof(save))) {
        Port_Log("tools: load '%s': no such save (%s)", name.c_str(), SavePath(name).c_str());
        return;
    }
    if (!QuestData::VerifyChecksum(&save)) {
        Port_Log("tools: load '%s': the save's checksum is bad", name.c_str());
        return;
    }
    // as the pause menu's Load Game: the record read in, then the trek reloads the map at the saved place
    QuestData::LoadFromMemPak(&save, 0);
    Sky::ResetColors();
    gGlobals.playerCharStruct.gameStateB = GameStateB_4;
    Port_Log("tools: loaded '%s' (%s, play time %d)", name.c_str(), save.headerDat.name, save.headerDat.time);
}
int Port_ToolsSaveCount() {
    sSaveNames.clear();
    std::error_code ec;
    for (auto& e : std::filesystem::directory_iterator(sSaveFolder, ec)) {
        if (e.path().extension() == ".sav") sSaveNames.push_back(e.path().stem().string());
    }
    std::sort(sSaveNames.begin(), sSaveNames.end());
    return (int)sSaveNames.size();
}
const char* Port_ToolsSaveName(int i) {
    return i >= 0 && i < (int)sSaveNames.size() ? sSaveNames[i].c_str() : "";
}

// T4 the warp
namespace {
bool sWarp = false;
int sWarpMap, sWarpCellX, sWarpCellY;
float sWarpX, sWarpZ;
} // namespace
void Port_ToolsRequestWarp(int map, int cellX, int cellY, float x, float z) {
    sWarp = true;
    sWarpMap = map;
    sWarpCellX = cellX;
    sWarpCellY = cellY;
    sWarpX = x;
    sWarpZ = z;
}
void Port_ToolsWarpTick() {
    if (!sWarp) return;
    sWarp = false;
    if (!Port_GameBooted() || gGlobals.appstate != 1 || gGlobals.gameStateA != GameStateA_1 || !gPlayer) {
        Port_Log("tools: warp: only while walking on a map");
        return;
    }
    if (gGlobals.gameVars.teleVox) {
        Port_Log("tools: warp: a teleport is already on its way");
        return;
    }
    if (sWarpMap == gGlobals.gameVars.mapDatA && !Port_ToolsCellExists(sWarpCellX, sWarpCellY)) {
        Port_Log("tools: warp: map %d has no cell (%d, %d)", sWarpMap, sWarpCellX, sWarpCellY);
        return;
    }
    vec3f pos;
    pos.x = sWarpX < 0.0f ? gGlobals.gameVars.mapCellSize.x * 0.5f : sWarpX;
    pos.z = sWarpZ < 0.0f ? gGlobals.gameVars.mapCellSize.y * 0.5f : sWarpZ;
    pos.y = gPlayer->collision.pos.y;   // (the teleport snaps him to the ground from there, or from 0)
    set_teleport_obj_loadgame((s16)sWarpMap, (s16)sWarpCellX, (s16)sWarpCellY, &pos);
    Port_Log("tools: warp to map %d, cell (%d, %d), at (%.1f, %.1f)", sWarpMap, sWarpCellX, sWarpCellY, pos.x, pos.z);
}
bool Port_ToolsCellExists(int cellX, int cellY) {
    if (!Port_GameBooted() || !gPlayer) return false;
    if ((unsigned)(cellX - 1) >= 21 || (unsigned)(cellY - 1) >= 29) return false;
    return gLoadedMapIndecies[cellX][cellY][0] != 0 && gLoadedMapIndecies[cellX][cellY][1] != 0;
}
