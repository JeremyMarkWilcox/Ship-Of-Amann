// PORT (stage U34, Q37): HUNT. See include/port/hunt.h.
#include "port/hunt.h"
#include "port/port_log.h"
#include "port/rom_offsets.h"
#include "port/rom_records.h"
#include "globals.h"
#include "engine/romcopy.h"
#include "world/world.h"
#include "world/ZoneEngine.h"
#include "game/eventFlag.h"
#include "game/Flagindecies.h"
#include "gameclasses/party.h"
#include "borg/borg9/b9voxel.h"
#include "ui/widgets/Calendar.h"
#include "ui/widgets/WidgetClipText.h"
#include "ui/widgets/WidgetBorg8.h"
#include "port/mods.h"
#include "borg/Borgindecies.h"
#include "ui/widgets/textPopup.h"
#include "ui/widgets/handler.h"
#include <cstring>
#include <vector>
#include <cstdio>
#include "gameclasses/entity.h"
#include "gameclasses/CharStats.h"
#include "port/battle_info.h"   // (U106) STAMINA COSTS

extern f32 camp_float_array[];                          // src/gameclasses/Party.cpp: each terrain's camp risk
void Emergency_skeleton_func(monsterparty_dat* party);  // src/game/Globals.cpp

namespace {

BaseWidget* sLabel = NULL;   // the HUNT label of the calendar page last made
bool sChosen = false;        // HUNT picked: the next camp is a hunt
bool sInBattle = false;      // a hunt's battle is on
bool sWon = false;           // ... and was won: the rest is due
bool sRest = false;          // the camp state is set for that rest
char sOpening[96];           // (U106) the hunt battle's first line, until shown

// (U106) The best Ranger who can pay 5 - Ranger Stamina (at least 1) rolls Intelligence x 3 + Ranger x 10 against 1d100
// (Party::AmbushDamage's member and check); on success they pay and the party starts unseen. Writes the line to show.
bool HuntRangerRoll() {
    sOpening[0] = 0;
    if (!PARTY) return false;
    u8 best = 0xFF;
    u8 bestSkill = 0;
    for (u8 i = 0; i < MAXPARTY; i++) {
        CharSheet* m = PARTY->Members[i];
        if (!m || Entity::isDead(m)) continue;
        u8 skill = m->Skills->getModdedSkill(SKILL_Ranger);
        s32 cost = 5 - skill;
        if (cost <= 0) cost = 1;
        if (bestSkill < skill && CharStats::getModded(m->Stats, STAT_STAM) >= cost) {
            bestSkill = skill;
            best = i;
        }
    }
    if (best == 0xFF) {
        Port_Log("hunt: no Ranger who can pay: face to face");
        return false;
    }
    CharSheet* ranger = PARTY->Members[best];
    s32 target = CharStats::getModded(ranger->Stats, STAT_INT) * 3 + bestSkill * 10;
    s32 roll = RollD(1, 100);
    if (roll >= target) {
        Port_Log("hunt: %s's Ranger roll %d against %d: face to face", ranger->name, roll, target);
        return false;
    }
    s32 cost = 5 - bestSkill;
    if (cost <= 0) cost = 1;
    Entity::DecreaseHP(ranger, cost);
    snprintf(sOpening, sizeof sOpening, "%s leads the party in unseen.", ranger->name);
    if (Port_StaminaCostsOn()) {
        gPortStaminaPaid = cost;
        Port_StaminaPaidText(sOpening, sizeof sOpening);
    }
    Port_Log("hunt: %s's Ranger roll %d against %d: unseen (%d Stamina)", ranger->name, roll, target, cost);
    return true;
}

} // namespace

u32 Port_CampTableRow(u32 terrain) {
    return terrain < 27 ? terrain : 3;
}

int Port_HuntTier(u32 level, bool twin) {
    int tier = level > 20 ? 4 : level > 15 ? 3 : level > 10 ? 2 : level > 5 ? 1 : 0;   // (load_camp_ambush's bands)
    return twin ? tier + 5 : tier;
}

void Port_HuntAddLabel(WidgetCalendar* page, BaseWidget* campLabel, BaseWidget* journalLabel) {
    static const char kText[] = "HUNT";
    // a mod's HUNT title (a picture only a mod has: port/mods.h) matches CAMP and JOURNAL; without one, the text
    bool picture = Port_ModHasPicture(PORT_PICTURE_HUNT);
    if (picture) sLabel = WidgetB8(PORT_PICTURE_HUNT);
    else sLabel = new WidgetClipText(kText, sizeof kText);
    // under CAMP, its right edge on CAMP's (as CAMP and JOURNAL line up); JOURNAL a line lower (Jeremy, 2026-11-06:
    // beside CAMP the scroll's rolled edge covered it)
    s16 step = journalLabel->posY - campLabel->posY;   // (the shipped 19)
    s16 x = campLabel->posX + (s16)campLabel->GetWidth() - (s16)sLabel->GetWidth();
    s16 y = campLabel->posY + step - 2 + ((s16)campLabel->GetHeight() - (s16)sLabel->GetHeight()) / 2;
    s16 journalX = journalLabel->posX;
    if (picture) {   // (the mod's three titles, each centred in its picture: all three centred on CAMP's middle; Jeremy,
                     // 2026-12-12)
        s16 mid = campLabel->posX + (s16)campLabel->GetWidth() / 2;
        x = mid - (s16)sLabel->GetWidth() / 2;
        journalX = mid - (s16)journalLabel->GetWidth() / 2;
    }
    sLabel->SetCoords(x, y);
    journalLabel->SetCoords(journalX, journalLabel->posY + step - 4);
    sLabel->SetColor(COLOR_RED1);
    page->Link(sLabel);
}

BaseWidget* Port_HuntLabel() { return sLabel; }

bool Port_HuntChoose() {
    if (!(camp_float_array[World::getTerrain(TerrainPointer)] > 0.0f)) {
        Port_Log("hunt: refused: the party cannot camp here (terrain %u)", World::getTerrain(TerrainPointer));
        ErrPopup("The party cannot hunt here.");   // (Jeremy, 2026-12-13: was "camp", the camp's own line)
        return false;
    }
    if (!getEventFlag(FLAG_Gwernia2MembersNoBrenna)) {   // (the game's camp ambushes begin with it too)
        Port_Log("hunt: refused: the camp ambushes haven't begun (flag 5004)");
        ErrPopup("Too few to hunt yet.");
        return false;
    }
    sChosen = true;
    Port_Log("hunt: chosen (terrain %u, party level %u)", World::getTerrain(TerrainPointer), PARTY ? PARTY->GetAvgLevel() : 0);
    return true;
}

void Port_HuntChooseCamp() { sChosen = false; }

bool Port_HuntStart() {
    if (!sChosen) return false;
    sChosen = false;
    // load_camp_ambush's steps, with the tier's twin at random and a normal meeting (not an ambush)
    EncounterDat* encounter = &gGlobals.encounterDat;
    get_battle_terrain(encounter);
    // (met face to face, as a party on the map that wasn't crept up on; U106: or crept up on, the enemies facing away,
    // when the best Ranger's roll works)
    encounter->collisionByte = HuntRangerRoll() ? 0 : 1;
    encounter->globalLoot = 0;
    encounter->aniByte = 0;
    encounter->EncounterID = 0;
    encounter->canFlee = true;
    gGlobals.combatBytes[2] = true;
    u32 terrain = World::getTerrain(TerrainPointer);
    bool twin = RollD(1, 2) == 2;
    int tier = Port_HuntTier(PARTY->GetAvgLevel(), twin);
    monsterpartyEntry fromRom[2];
    uintptr_t romAddr = (uintptr_t)ROM_PTR(u8, campAmbushTable_OFFSET) + Port_CampTableRow(terrain) * 80 + tier * sizeof(fromRom);   // (a ROM offset)
    RomCopy::Copy(fromRom, (void*)romAddr, sizeof(fromRom), 1, __FILE__, __LINE__);
    for (int i = 0; i < 2; i++) fromRom[i].enemyID = Port_Swap16(fromRom[i].enemyID);
    monsterparty_dat party;
    memset(&party, 0, sizeof party);
    party.minsize = fromRom[0].min + fromRom[1].min;
    party.maxsize = fromRom[0].max + fromRom[1].max;
    for (int i = 0; i < 2; i++) {
        party.enemyEntries[i].enemyID = fromRom[i].enemyID;
        party.enemyEntries[i].min = fromRom[i].min;
        party.enemyEntries[i].max = fromRom[i].max;
    }
    Emergency_skeleton_func(&party);
    Port_Log("hunt: terrain %u, tier %d%s: %04X %u-%u and %04X %u-%u", terrain, tier, twin ? " (the second set)" : "",
             fromRom[0].enemyID, fromRom[0].min, fromRom[0].max, fromRom[1].enemyID, fromRom[1].min, fromRom[1].max);
    sInBattle = true;
    sWon = false;
    gGlobals.playerCharStruct.gameStateB = GameStateB_2;   // to combat
    return true;
}

void Port_HuntOpeningText(char* text, size_t size) {
    if (!sOpening[0] || !sInBattle) return;
    char rest[160];
    snprintf(rest, sizeof rest, "%s", text);
    snprintf(text, size, "%s %s", sOpening, rest);
    sOpening[0] = 0;
}

void Port_HuntVictory() {
    if (sInBattle) sWon = true;
}

void Port_HuntBattleEnded() {
    if (!sInBattle) return;
    sInBattle = false;
    Port_Log("hunt: the battle %s", sWon ? "won: the camp's rest follows" : "not won (fled or lost): no rest");
}

bool Port_HuntRestDue() {
    if (!sWon || gGlobals.screenFadeMode != ScreenFade_None || WHANDLE->GetTail()) return false;
    sWon = false;
    sRest = true;
    gGlobals.playerCharStruct.gameStateB = GameStateB_17;   // (checking_camping_safety next frame)
    return true;
}

bool Port_HuntTakeRest() {
    if (!sRest) return false;
    sRest = false;
    // as Party::CampAmbushCheck without an ambush, then checking_camping_safety's camp scene
    PARTY->CampHeal(true);
    gGlobals.playerCharStruct.gameStateB = GameStateB_3;
    Port_Log("hunt: the rest after the hunt");
    dialoug_ref_obj_func();
    return true;
}
