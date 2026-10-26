// PORT: test tools (stage T): see port/tools.h.
#include "port/tools.h"
#include "port/port_log.h"
#include "port/boot.h"
#include "globals.h"
#include "combat/CombatStruct.h"
#include "combat/CombatEntity.h"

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
