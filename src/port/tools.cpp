// PORT: test tools (stage T): see port/tools.h.
#include "port/story.h"   // (M16, from Eternal Chaos: Port_ToolsSavePath)
#include "port/record_steps.h"   // (M20, from Eternal Chaos)
#include "port/tools.h"
#include "port/state_dump.h"   // U28
#include "port/port_log.h"
#include "port/boot.h"
#include "engine/heapN64.h"
#include "port/map_guard.h"
#include "port/rom_offsets.h"   // (the battle tour: the camp ambush table)
#include "port/rom_records.h"
#include "engine/romcopy.h"
#include "globals.h"
#include "combat/CombatStruct.h"
#include "combat/CombatEntity.h"
#include "combat/substructA.h"   // (the spell tour: the grid's edges)
#include "ui/widgets/CombatScrollMenu.h"   // (the spell tour: the skills menu's healing entries)
#include "gameclasses/potion.h"   // (the spell tour: the potions' names)
#include "ui/widgets/WidgetCombatTextbox.h"   // N5
#include "port/battle_text.h"   // (U43: the battle text as it reads)
#include "lib/CRC.h"
#include "save/QuestData.h"
#include "save/savefiles.h"
#include "world/sky.h"
#include "world/voxelChart.h"   // (E05: doors)
#include "world/ZoneEngine.h"
#include "world/borgMaps.h"
#include "game/eventFlag.h"
#include "gameclasses/party.h"
#include "gameclasses/CharStats.h"
#include "gameclasses/spells.h"   // N5
#include "gameclasses/itemIDList.h"
#include "game/game.h"
#include "game/cheats.h"
#include "ui/widgets/PauseWidget.h"   // (the shop tour)
#include "ui/widgets/DollMenu.h"
#include "ui/widgets/Calendar.h"   // (U46d)
#include "ui/widgets/WidgetBarter.h"
#include "ui/widgets/WidgetChoiceDia.h"
#include "ui/widgets/handler.h"
#include "ui/widgets/Utilities.h"
#include "gameclasses/PlayerData.h"
#include "world/world.h"
#include "world/vobjects.h"
#include "world/wander.h"
#include "dialogue/dialoug.h"
#include "ui/widgets/WidgetScrollMenu.h"   // (the dialogue tour: the answer list)
#include "ui/widgets/PauseWidget.h"
#include <map>
#include <cstdio>
#include <cstring>
#include <cctype>
#include <string>
#include <vector>
#include <algorithm>
#include <filesystem>
#include <fstream>

namespace {
#ifdef NDEBUG
bool sDevKeys = false;
#else
bool sDevKeys = true;
#endif
int sTurbo = 1;
bool sSkip = false;
int sSkipRead = 0;
int sBattle = 0;        // 0 nothing, 1 win asked, 2 lose asked
int sBattleEndTurn = 0; // reads left to press Z after the deaths
int sFall = -1;         // Q21: the member asked to fall, -1 none
// the battle tour's `turns <n>`: rounds left, the party turns ended in this round, the fighter Z was pressed for
int sTurns = 0;
const void* sTurnsFor = nullptr;
int sTurnsWait = 0;
int sDialogueLine = -1;   // the battle tour's `dialogue <n> <line>`: the line to move to once the conversation runs
static bool sDialogueAt = false;   // (the shop tour) the move waits for a map talk, not the conversation state
int sAnswer = -1;         // the dialogue tour's `answer <k>`: the option to pick at the next answer node (-1 none)
int sAnswerStep = 0;      // D-pad downs pressed so far, then A
int sAnswerWait = 0;
int sAnswerResult = 0;    // 1 picked, -1 failed
int sDialogueWait = 0;
u32 sTurnsOdd = 0;   // the battle's turn.oddRound when last seen: it flips at each round's end
int sTurnsExtra = 0; // rounds past the last one without a party turn to stop on
} // namespace

void Port_ToolsSetDevKeys(bool on) {
    sDevKeys = on;
}
bool Port_ToolsDevKeys() {
    return sDevKeys;
}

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
        case 6: *buttons |= (read / 8) % 3 == 2 ? 0x8000 : 0x4000; break;   // after a battle: B, B leave the results pages, A takes the loot
        default: break;
    }
}

// Each player-controlled turn (combat state 1, choosing; not the enemies, not Sholeh's AI) gets Z, again every half
// second until the turn moves on; a round is counted when the battle's own round flag (turn.oddRound) flips, so a
// fighter who loses turns (webbed, asleep) doesn't hold the count.
static void TurnsTick(u16* buttons) {
    if (!Port_GameBooted() || gGlobals.gameStateA != GameStateA_Combat || !gCombatP) {
        Port_Log("tools: turns: the battle ended with %d round(s) left", sTurns < 0 ? 0 : sTurns);
        sTurns = 0;
        return;
    }
    if (gCombatP->turn.oddRound != sTurnsOdd) {   // a round of the battle ended: everyone who could act has acted
        sTurnsOdd = gCombatP->turn.oddRound;
        if (sTurns > 0) sTurns--;
        else sTurnsExtra++;
        sTurnsFor = nullptr;
        Port_Log("tools: turns: a round ended, %d left (party %u of %u standing, enemies %u of %u)", sTurns,
                 gCombatP->partyAlive, gCombatP->partyCount, gCombatP->EnemiesAlive, gCombatP->enemyCount);
        if (sTurns == 0) {   // done, once nobody is in the middle of an action (below)
            sTurns = -1;
            sTurnsExtra = 0;
        }
    }
    if (sTurns < 0) {   // (a win in the middle of an attack or a walk left the battle waiting on a dead fighter)
        u8 state = gGlobals.combatBytes[0];
        // a party member choosing; an enemy deciding only when the party has had no turn for three more rounds
        if (state == 1 || (state == 8 && sTurnsExtra >= 3)) {
            sTurns = 0;
            Port_Log("tools: turns: done (combat state %u)", state);
        }
        return;
    }
    CombatEntity* cur = gCombatP->current_Ent;
    bool choosing = gGlobals.combatBytes[0] == 1 && cur && cur->charSheetP && !cur->Flag4() && !cur->aiP;
    if (!choosing) {
        sTurnsFor = nullptr;
        return;
    }
    if (sTurnsFor == cur) {   // Z again every half second until the turn moves on
        if (++sTurnsWait % 30 == 0) *buttons |= 0x2000;
        return;
    }
    *buttons |= 0x2000;
    sTurnsFor = cur;
    sTurnsWait = 0;
    Port_Log("tools: turns: Z for %s's turn", cur->charSheetP->name);
}
bool Port_ToolsRequestTurns(int rounds) {
    if (!Port_GameBooted() || gGlobals.gameStateA != GameStateA_Combat || !gCombatP) {
        Port_Log("tools: turns %d: not in a battle", rounds);
        return false;
    }
    sTurns = rounds < 0 ? 0 : rounds;
    sTurnsFor = nullptr;
    sTurnsOdd = gCombatP->turn.oddRound;
    Port_Log("tools: turns: %d round(s) of Z for the party", sTurns);
    return true;
}
int Port_ToolsTurnsLeft() {
    return sTurns < 0 ? 1 : sTurns;
}
static ItemInstance* WornItem(int member, u16 id, int* gearIndex);

// The spell and item tour (sweep 7): `cast <spell> [<target>]` and `use <item> [<target>]` on a party member's turn, the
// way the C-down / C-up menus start the action (the spell book's or the item's spell chosen, StartCasting; a potion
// taken in hand, the attack's target choice), then the target choice confirmed one read later as A would, so the game's
// own cast runs (its rolls, effect, visuals and text). The request waits for the next player-controlled turn; the
// action ends when the turn moves on (`wait-until action 0`).
namespace {
struct ToolAction {
    int kind = 0;          // 0 none, 1 cast, 2 use, 3 walk
    int what = -1;         // cast: the SpellInd; use: the item id, -2 Lay On Hands, -3 Heal With Herbs
    int target = -1;       // a fighter's number (combatEnts), -1 the game's own choice, -2 the caster
    bool atPoint = false;  // an area spell: the marker put at (px, pz)
    float px = 0, pz = 0;
    int stage = 0;         // 0 waiting for the turn, 1 aimed (the target choice at the next read), 2 acting
    int waited = 0;
    float lastDist = 1e9f; // walk: the distance left when it last shrank
    int stuck = 0;         // walk: reads without progress
    const CombatEntity* who = nullptr;
    int result = 0;        // 0 none yet, 1 done, -1 failed
    std::string words;     // for the log
};
ToolAction sAction;
}

static CombatEntity* PlayerFighterChoosing() {
    if (!Port_GameBooted() || gGlobals.gameStateA != GameStateA_Combat || !gCombatP) return nullptr;
    CombatEntity* cur = gCombatP->current_Ent;
    if (gGlobals.combatBytes[0] != 1 || !cur || !cur->charSheetP || cur->Flag4() || cur->aiP || Entity::isDead(cur->charSheetP)) return nullptr;
    return cur;
}
static int PartySlotOf(CharSheet* sheet) {
    if (!PARTY) return -1;
    for (int i = 0; i < MAXPARTY; i++)
        if (PARTY->Members[i] == sheet) return i;
    return -1;
}
static void ActionFail(const char* why) {
    Port_Log("tools: %s FAILED: %s", sAction.words.c_str(), why);
    if (Port_GameBooted() && gGlobals.gameStateA == GameStateA_Combat && gCombatP && gGlobals.combatBytes[0] != 1 &&
        gCombatP->current_Ent == sAction.who)
        CancelAction();   // back to choosing, as B would
    sAction.kind = 0;
    sAction.result = -1;
}
static const char* FighterName(int i) {
    CombatEntity* e = i >= 0 && i < (int)gCombatP->EntCount ? gCombatP->combatEnts[i] : nullptr;
    return e && e->charSheetP ? e->charSheetP->name : "?";
}
// Could this member do the action at all (the spell in its book, the charged item worn)? Potions and flasks: anyone.
static bool ActionMemberFits(CharSheet* chara) {
    if (sAction.kind == 1) {
        u8 at;
        return chara->spellbook && chara->spellbook->HaveSpell((ItemID)((DB_SPELL << 8) | SpellList[sAction.what]), &at);
    }
    if (sAction.kind == 2 && sAction.what >= 0 && ITEMIDTYPE(sAction.what) != DB_POTION) {
        int gearIndex = 0, member = PartySlotOf(chara);
        return member >= 0 && WornItem(member, (u16)sAction.what, &gearIndex) != nullptr;
    }
    return true;
}
// The request's first step on the fighter's turn: the menu's choice. Returns false when it was refused.
static bool ActionStart(CombatEntity* cur) {
    CharSheet* chara = cur->charSheetP;
    char buf[160];
    if (sAction.kind == 1) {   // cast: the spell book's spell, as the skills menu's A
        if (!chara->spellbook) { ActionFail("no spell book"); return false; }
        ItemID id = (ItemID)((DB_SPELL << 8) | SpellList[sAction.what]);
        u8 at = 0;
        if (!chara->spellbook->HaveSpell(id, &at) || !chara->spellbook->spells[at]) { ActionFail("the spell isn't in the spell book (`spell` teaches it)"); return false; }
        u8 usable[64];
        can_use_spell(usable);
        if (!usable[at]) { ActionFail("the spell can't be cast now (its ingredient isn't in the pack, or Photosynthesis at night)"); return false; }
        CancelAction();
        chara->spellSwitch = 1;
        chara->currSpell = at;
        StartCasting();
        SpellInstance* sp = chara->spellbook->spells[at];
        snprintf(buf, sizeof buf, "%s casts %s (spell %d, level %u, cast level %u, range %u)", chara->name, sp->base.name, sAction.what, sp->level,
                 (unsigned)Entity::CheckSpellWizard(chara, sp), (unsigned)(sp->range * Entity::CheckSpellWizard(chara, sp)));
        sAction.words = buf;
    } else if (sAction.what == -2 || sAction.what == -3) {   // use hands|herbs: the skills menu's healing entries
        s32 troub = 0, hands = 0, herbs = 0;
        can_perform_or_heal(&troub, &hands, &herbs);
        if (sAction.what == -2 && !hands) { ActionFail("Lay On Hands isn't available (the Healer skill, someone hurt)"); return false; }
        if (sAction.what == -3 && !herbs) { ActionFail("Heal With Herbs isn't available (the Healer skill, herbs in the pack, someone hurt)"); return false; }
        CancelAction();
        if (sAction.what == -2) combat_layOnHands(nullptr, nullptr);
        else combat_healWithHerbs(nullptr, nullptr);
        snprintf(buf, sizeof buf, "%s uses %s", chara->name, sAction.what == -2 ? "Lay On Hands" : "Heal With Herbs");
        sAction.words = buf;
    } else if (ITEMIDTYPE(sAction.what) == DB_POTION && GETINDEX(sAction.what) >= POTION_HEALING) {   // a potion drunk, as the items menu's A
        s32 list[17];
        hasUsablePotions(list);
        u32 index = GETINDEX(sAction.what);
        if (index >= MAXPOTIONS || list[index] < 0) { ActionFail("the potion isn't in the pack, or can't be used now (full HP, nothing to cure)"); return false; }
        CancelAction();
        cur->TakePotion((ItemID)sAction.what, (u8)list[index]);
        gGlobals.combatBytes[0] = CombatState_9;
        Targets_MenuWeaponMarker(gCombatP->substruct2, cur);
        snprintf(buf, sizeof buf, "%s drinks %s (item %04X, pack slot %d)", chara->name, potion_names[index], sAction.what, list[index]);
        sAction.words = buf;
    } else if (ITEMIDTYPE(sAction.what) == DB_POTION) {   // a flask: taken in hand (the pause menu's way) and thrown now (the A press)
        PartyInventory* inv = PARTY->Inventory;
        if (!inv->HasItem((ItemID)sAction.what)) { ActionFail("the flask isn't in the pack"); return false; }
        if (chara->ID == (ItemID)(entityList[EntInd_Niesen] + (DB_ENTITY << 8))) { ActionFail("Niesen can't use items"); return false; }
        CancelAction();
        cur->TakePotion((ItemID)sAction.what, inv->GetItemIndex((ItemID)sAction.what));
        cur->ThrowingEquipped();
        Targets_Start(gCombatP->substruct2, cur);
        if (gCombatP->substruct2[0].targetCount == 0) { ActionFail("nobody in the flask's reach"); return false; }
        gGlobals.combatBytes[0] = CombatState_18;
        Targets_MenuWeaponMarker(gCombatP->substruct2, cur);
        snprintf(buf, sizeof buf, "%s throws %s (item %04X)", chara->name, potion_names[GETINDEX(sAction.what)], sAction.what);
        sAction.words = buf;
    } else {   // a worn item's spell charge, as the items menu's A
        int member = PartySlotOf(chara), gearIndex = 0;
        ItemInstance* worn = member >= 0 ? WornItem(member, (u16)sAction.what, &gearIndex) : nullptr;
        if (!worn) { ActionFail("the item isn't worn by this member (`equip` it)"); return false; }
        s32 w = 0, a = 0, s = 0;
        u8 gear[12];
        gear_has_spell(&w, &a, &s, gear);
        bool has = gearIndex == -1 ? w : gearIndex == -2 ? a : gearIndex == -3 ? s : gear[gearIndex];
        if (!has) { ActionFail("the item has no spell charges left (`charges` gives some)"); return false; }
        CancelAction();
        chara->spellSwitch = gearIndex == -1 ? 4 : gearIndex == -2 ? 2 : gearIndex == -3 ? 3 : 5;
        chara->currSpell = gearIndex < 0 ? 0 : (u8)gearIndex;
        StartCasting();
        SpellInstance* sp = Entity::GetSpell(chara);
        snprintf(buf, sizeof buf, "%s uses item %04X: %s (level %u, %u charge(s) left, range %u)", chara->name, sAction.what, sp ? sp->base.name : "?",
                 sp ? sp->level : 0, (unsigned)Entity::GetSpellCharges(chara), sp ? (unsigned)(sp->range * Entity::CheckSpellWizard(chara, sp)) : 0);
        sAction.words = buf;
    }
    playerData* actor = gGlobals.combatActors[cur->index];
    if (actor) actor->ani_type = 0;   // (the menus do)
    u8 state = gGlobals.combatBytes[0];
    if (state != 9 && state != 10 && state != 11 && state != 18) { ActionFail("the game didn't open the target choice"); return false; }
    Port_Log("tools: %s: aiming (combat state %u, %u possible target(s))", sAction.words.c_str(), state,
             (state == 10 || state == 11) ? gCombatP->substruct2[1].targetCount : gCombatP->substruct2[0].targetCount);
    return true;
}
// The second step, one read later: the target chosen and confirmed as A would.
static void ActionAim(CombatEntity* cur) {
    u8 state = gGlobals.combatBytes[0];
    char buf[120];
    if (state == 11) {   // an area spell: the marker, within the spell's range (as the stick moves it)
        SpellInstance* sp = Entity::GetSpell(cur->charSheetP);
        float range = sp ? (float)(u8)(sp->range * Entity::CheckSpellWizard(cur->charSheetP, sp)) : 0.0f;
        playerData* actor = gGlobals.combatActors[cur->index];
        float wantX = gCombatP->SpellMarkerPos.x, wantZ = gCombatP->SpellMarkerPos.y;
        if (sAction.atPoint) { wantX = sAction.px; wantZ = sAction.pz; }
        else if (sAction.target >= 0) {
            CombatEntity* t = sAction.target < (int)gCombatP->EntCount ? gCombatP->combatEnts[sAction.target] : nullptr;
            playerData* ta = t ? gGlobals.combatActors[t->index] : nullptr;
            if (!ta) { ActionFail("no such fighter for the marker"); return; }
            wantX = ta->collision.pos.x;
            wantZ = ta->collision.pos.z;
        }
        if (actor) {
            float dx = wantX - actor->collision.pos.x, dz = wantZ - actor->collision.pos.z;
            float len = _sqrtf(dx * dx + dz * dz);
            if (len > range && len > 0.0f) {
                Port_Log("tools: %s: the marker's spot (%.1f, %.1f) is %.1f away, past the range %.0f: moved to the edge", sAction.words.c_str(), wantX, wantZ, len, range);
                wantX = actor->collision.pos.x + dx / len * range;
                wantZ = actor->collision.pos.z + dz / len * range;
            }
        }
        float maxX = (float)get_byte_A_min1(&gCombatP->substruct), maxZ = (float)get_combatSubstruct_byte_B_min1(&gCombatP->substruct);   // (as MoveSpellMarker)
        wantX = wantX < 0 ? 0 : wantX > maxX ? maxX : wantX;
        wantZ = wantZ < 0 ? 0 : wantZ > maxZ ? maxZ : wantZ;
        gCombatP->SpellMarkerPos.x = wantX;
        gCombatP->SpellMarkerPos.y = wantZ;
        Targets_Start(gCombatP->substruct2 + 1, cur);
        ConfirmAreaSpell();
        if (gGlobals.combatBytes[0] == 1) { ActionFail("the area spell couldn't be confirmed there (nobody in the area, or Teleportation's spot taken)"); return; }
        snprintf(buf, sizeof buf, "at (%.1f, %.1f), %u fighter(s) in the area", wantX, wantZ, gCombatP->substruct2[1].chosenCount);
    } else {   // a fighter: the cursor moved to it as the D-pad does, then A
        CombatSubstructB* sub = gCombatP->substruct2 + (state == 10 ? 1 : 0);
        int want = sAction.target == -2 ? (int)cur->index : sAction.target;
        if (sAction.atPoint) { ActionFail("this action takes a fighter, not a spot"); return; }
        if (want >= 0) {
            if (want >= (int)gCombatP->EntCount || !Targets_SetCursor(sub, want)) {
                snprintf(buf, sizeof buf, "fighter %d %s can't be its target (%u possible)", want, FighterName(want), sub->targetCount);
                ActionFail(buf);
                return;
            }
            if (state == 9 || state == 18) Targets_MarkActor(sub, sub->cursor);
        }
        std::string chosen;
        for (u32 i = 0; i < gCombatP->EntCount; i++)
            if (sub->chosen[i]) chosen += (chosen.empty() ? "" : ", ") + std::to_string(i) + " " + FighterName((int)i);
        if (state == 10) ConfirmSpellTarget();
        else ConfirmAttackTarget();
        if (gGlobals.combatBytes[0] == 1 || gGlobals.combatBytes[0] == state) { ActionFail("no target chosen"); return; }
        snprintf(buf, sizeof buf, "on fighter%s %s", sub->chosenCount > 1 ? "s" : "", chosen.c_str());
    }
    sAction.stage = 2;
    sAction.waited = 0;
    Port_Log("tools: %s %s: confirmed (combat state %u)", sAction.words.c_str(), buf, gGlobals.combatBytes[0]);
}
static void ActionTick(u16* buttons) {
    if (!Port_GameBooted() || gGlobals.gameStateA != GameStateA_Combat || !gCombatP) {
        if (sAction.stage == 2) { Port_Log("tools: %s: done (the battle ended)", sAction.words.c_str()); sAction.kind = 0; sAction.result = 1; }
        else ActionFail("the battle ended first");
        return;
    }
    CombatEntity* cur = gCombatP->current_Ent;
    u8 state = gGlobals.combatBytes[0];
    if (sAction.stage == 2) {   // acting: until the turn moves on
        if (cur != sAction.who || state == 8 || state == 1) {
            Port_Log("tools: %s: done (turn of %s, combat state %u)", sAction.words.c_str(), cur && cur->charSheetP ? cur->charSheetP->name : "nobody", state);
            sAction.kind = 0;
            sAction.result = 1;
        } else if (++sAction.waited > 3600) ActionFail("the action never ended (60 s)");
        return;
    }
    if (sAction.stage == 1) {
        if (cur != sAction.who) { ActionFail("the turn moved on before the target choice"); return; }
        ActionAim(cur);
        return;
    }
    CombatEntity* ready = PlayerFighterChoosing();
    if (!ready) {   // (an enemy's or Sholeh's turn, an animation: the game moves on by itself)
        if (++sAction.waited > 1800) ActionFail("no party member's turn came (30 s)");
        return;
    }
    if (sAction.kind != 3 && !ActionMemberFits(ready->charSheetP)) {   // another member's spell or item: this turn is passed (Z)
        bool other = false;
        for (int i = 0; i < MAXPARTY && !other; i++)
            if (PARTY->Members[i] && PARTY->Members[i] != ready->charSheetP && ActionMemberFits(PARTY->Members[i])) other = true;
        if (other) {
            if (sAction.who != ready) { Port_Log("tools: %s: not %s's (Z passes the turn)", sAction.words.c_str(), ready->charSheetP->name); sAction.who = ready; sAction.stuck = 0; }
            if (++sAction.stuck % 30 == 1) *buttons |= 0x2000;
            return;
        }
    }
    sAction.who = ready;
    if (sAction.kind == 3) return;   // walk: the stick, below (Port_ToolsBattleStick)
    if (ActionStart(ready)) { sAction.stage = 1; sAction.waited = 0; }
}
// `walk <fighter>|<x> <z>`: the stick pushed toward the spot on the fighter's turn (as the player walks, inside the
// turn's circle of moveRange) until it is reached (next to the fighter: the radii, 0.5 of a spot) or the fighter
// stops getting closer (the circle's edge, a wall): then done (`action` 0) and the fighter still choosing.
void Port_ToolsBattleStick(s8* stickX, s8* stickY) {
    if (sAction.kind != 3 || !Port_GameBooted() || gGlobals.gameStateA != GameStateA_Combat || !gCombatP) return;
    CombatEntity* cur = gCombatP->current_Ent;
    if (gGlobals.combatBytes[0] != 1 || cur != sAction.who) return;
    playerData* actor = gGlobals.combatActors[cur->index];
    if (!actor) { ActionFail("the walker has no body"); return; }
    float wantX = sAction.px, wantZ = sAction.pz, near = 0.5f;
    if (!sAction.atPoint) {
        CombatEntity* t = sAction.target >= 0 && sAction.target < (int)gCombatP->EntCount ? gCombatP->combatEnts[sAction.target] : nullptr;
        playerData* ta = t ? gGlobals.combatActors[t->index] : nullptr;
        if (!ta) { ActionFail("no such fighter to walk to"); return; }
        wantX = ta->collision.pos.x;
        wantZ = ta->collision.pos.z;
        near = ta->scaleRad + actor->scaleRad + 0.05f;   // (collision keeps the bodies the radii apart)
    }
    float dx = wantX - actor->collision.pos.x, dz = wantZ - actor->collision.pos.z;
    float dist = _sqrtf(dx * dx + dz * dz);
    bool done = dist <= near;
    if (!done) {
        if (dist < sAction.lastDist - 0.01f) { sAction.lastDist = dist; sAction.stuck = 0; }
        else if (++sAction.stuck > 40) done = true;   // (the circle's edge, a wall)
    }
    if (done || ++sAction.waited > 1800) {
        cur->UpdateFromActor();
        Port_Log("tools: %s: %s at (%.1f, %.1f), %.1f from the spot (cell (%d, %d))", sAction.words.c_str(), dist <= near ? "arrived" : "stopped",
                 actor->collision.pos.x, actor->collision.pos.z, dist, cur->GetCoordXU8(), cur->GetCoordYU8());
        sAction.kind = 0;
        sAction.result = 1;
        return;
    }
    // the stick's push for a world direction: the inverse of adjust_camera_joystick (Controls.cpp)
    vec2f dir = {PHANDLE.camera->rotationXZ.x, PHANDLE.camera->rotationXZ.y};
    Vec2Normalize(&dir);
    float ox = dx / dist, oz = dz / dist;
    float jx = dir.y * ox - dir.x * oz, jy = dir.x * ox + dir.y * oz;
    float sx = -jx * 80.0f, sy = jy * 80.0f;
    *stickX = (s8)(sx > 80 ? 80 : sx < -80 ? -80 : sx);
    *stickY = (s8)(sy > 80 ? 80 : sy < -80 ? -80 : sy);
}
static bool ActionRequest(int kind, int what, int target, bool atPoint, float px, float pz, const char* words) {
    if (!Port_GameBooted() || gGlobals.gameStateA != GameStateA_Combat || !gCombatP) {
        Port_Log("tools: %s: not in a battle", words);
        return false;
    }
    if (sAction.kind) Port_Log("tools: %s: replaces the pending %s", words, sAction.words.c_str());
    sAction = ToolAction();
    sAction.kind = kind;
    sAction.what = what;
    sAction.target = target;
    sAction.atPoint = atPoint;
    sAction.px = px;
    sAction.pz = pz;
    sAction.words = words;
    Port_Log("tools: %s: waiting for a party member's turn", words);
    return true;
}
bool Port_ToolsRequestCast(int spell, int target, bool atPoint, float px, float pz) {
    if (spell < 0 || spell >= SpellInd_TOTAL) return false;
    char words[80];
    snprintf(words, sizeof words, "cast %d%s", spell, target == -2 ? " self" : "");
    if (target >= 0) snprintf(words + strlen(words), sizeof words - strlen(words), " %d", target);
    if (atPoint) snprintf(words + strlen(words), sizeof words - strlen(words), " at (%.1f, %.1f)", px, pz);
    return ActionRequest(1, spell, target, atPoint, px, pz, words);
}
bool Port_ToolsRequestUse(int item, int target, bool atPoint, float px, float pz) {
    char words[80];
    if (item == -2) snprintf(words, sizeof words, "use hands");
    else if (item == -3) snprintf(words, sizeof words, "use herbs");
    else snprintf(words, sizeof words, "use %04X", item);
    if (target == -2) strncat(words, " self", sizeof words - strlen(words) - 1);
    else if (target >= 0) snprintf(words + strlen(words), sizeof words - strlen(words), " %d", target);
    if (atPoint) snprintf(words + strlen(words), sizeof words - strlen(words), " at (%.1f, %.1f)", px, pz);
    return ActionRequest(2, item, target, atPoint, px, pz, words);
}
bool Port_ToolsRequestWalk(int target, bool atPoint, float px, float pz) {
    char words[80];
    if (atPoint) snprintf(words, sizeof words, "walk to (%.1f, %.1f)", px, pz);
    else snprintf(words, sizeof words, "walk to fighter %d", target);
    return ActionRequest(3, 0, target, atPoint, px, pz, words);
}
int Port_ToolsActionState() {
    if (sAction.kind) return sAction.stage == 2 ? 1 : 2;
    return sAction.result < 0 ? -1 : 0;
}

// The game's finishing blow (Entity::DoubleTap) takes away each stat's capped value (getModded: END 40, STAM 120, LV 40
// at most), so a fighter whose stored stats are above the caps (a Giant Golem: 10 left) stands up again; the blow is
// repeated until the fighter is down (the battle tour, BT-04: a tool's kill, not the game's).
static void ToolsFinish(CharSheet* sheet) {
    for (int i = 0; i < 8 && !Entity::isDead(sheet); i++) Entity::DoubleTap(sheet);
}

void Port_ToolsRequestBattle(bool win) {
    sBattle = win ? 1 : 2;
}
void Port_ToolsRequestFall(int member) {
    sFall = member;
}
// ---- (the shop and trainer tour) the real menus, driven by button presses ----
// `buy <k>` / `sell <k>` / `train spells|skills <k>` walk to the list and the line with the D-pad (a press every 12
// reads, watching the highlight, as `answer` does), press A, and read what the game opened: an error popup (a refusal),
// the sell confirm (Down, A) or the training question ("Yes": A). The log quotes the line, the gold and the XP before
// and after, so a script (and the step B/C runs) can check what a player would have got.
static int sJob = 0;          // 1 buy, 2 sell, 3 train a spell, 4 train a skill (0 none)
static int sJobLine = 0;
static int sJobStage = 0;
static int sJobWait = 0;
static int sJobSteps = 0;
static int sJobAux = 0;
static int sJobResult = 0;    // 0 done, -1 failed (`menujob`)
static int sJobBase = 0;      // widgets open when the job began
static u32 sJobGold0 = 0;
static u32 sJobExp0 = 0;
static int sJobRows0 = 0, sJobRows1 = 0;
static char sJobNote[160];
static u16 sJobBought = 0;    // the item the last `buy` bought (`sell bought`)

static int WidgetCountNow() {
    int n = 0;
    if (!WHANDLE) return 0;
    for (BaseWidget* w = WHANDLE->head; w && n < 200; w = w->siblingR) n++;
    return n;
}
static WidgetBarter* ShopScreen() {
    if (!Port_GameBooted() || gGlobals.gameStateA != GameStateA_7 || gGlobals.pause.pauseMenuState != PauseMenuState_Barter || !gGlobals.pause.BigAssMenu) return nullptr;
    pause_Substruct* p = PauseSub;
    return p && p->dollmenu ? p->dollmenu->barter_widget : nullptr;
}
static WidgetMenuSpells* TrainScreen() {
    if (!Port_GameBooted() || gGlobals.gameStateA != GameStateA_5 || gGlobals.pause.pauseMenuState != PauseMenuState_Train || !gGlobals.pause.BigAssMenu) return nullptr;
    pause_Substruct* p = PauseSub;
    return p && p->dollmenu ? p->dollmenu->spells_widget : nullptr;
}
static WidgetDollMenu* PartyPage() {   // (U46c) the pause menu's party page (not a shop's, a trainer's)
    if (!Port_GameBooted() || !gGlobals.pause.BigAssMenu ||
        (gGlobals.pause.pauseMenuState != PauseMenuState_DefaultOpen && gGlobals.pause.pauseMenuState != PauseMenuState_Combat))
        return nullptr;
    pause_Substruct* p = PauseSub;
    return p ? p->dollmenu : nullptr;
}
static WSMSub* ListSub(WidgetTrainShop* l) {
    return l && l->scrollMenu ? (WSMSub*)l->scrollMenu->substruct : nullptr;
}
static const char* TextOf(BaseWidget* w) {
    const char* s = w ? Utilities::GetWidgetText(w) : nullptr;
    return s ? s : "";
}
static const char* PopupText(BaseWidget* w, int depth = 0) {   // the first text among a widget's children (an error popup's message)
    for (BaseWidget* c = w ? w->child : nullptr; c && depth < 4; c = c->siblingR) {
        const char* t = Utilities::GetWidgetText(c);
        if (t) return t;
        if (const char* d = PopupText(c, depth + 1)) return d;
    }
    return nullptr;
}
static const char* JobName() {
    static const char* const n[] = {"", "buy", "sell", "train spells", "train skills"};
    return n[sJob >= 0 && sJob <= 4 ? sJob : 0];
}
static void JobFail(const char* why) {
    Port_Log("tools: %s line %d FAILED: %s", JobName(), sJobLine, why);
    sJob = 0;
    sJobResult = -1;
}
static u32 TrainerExp() {
    WidgetMenuSpells* t = TrainScreen();
    return t && PARTY && PARTY->Members[t->partyPicker] ? PARTY->Members[t->partyPicker]->EXP->spending : 0;
}
static void JobFinish(const char* note) {
    if (sJob <= 2) {
        WidgetBarter* b = ShopScreen();
        WSMSub* s0 = b ? ListSub(b->itemWidget) : nullptr;
        WSMSub* s1 = b ? ListSub(b->partyList) : nullptr;
        Port_Log("tools: %s line %d: %s; gold %u -> %u; shop lines %d -> %d; pack lines %d -> %d", JobName(), sJobLine, note, sJobGold0, PARTY ? PARTY->Gold : 0u,
                 sJobRows0, s0 ? s0->numChoices : -1, sJobRows1, s1 ? s1->numChoices : -1);
    } else {
        Port_Log("tools: %s line %d: %s; gold %u -> %u; XP %u -> %u", JobName(), sJobLine, note, sJobGold0, PARTY ? PARTY->Gold : 0u, sJobExp0, TrainerExp());
    }
    sJob = 0;
    sJobResult = 0;
}
static void ShopRowLog(const char* tag, WidgetInvShop* l, int i, bool selling) {
    WSMSub* s = ListSub(l);
    if (!s || i < 0 || i >= s->numChoices) return;
    BaseWidget* e = s->items[i];
    ItemInstance* item = (ItemInstance*)e->ZFunc();
    BaseWidget* owner = e->AFunc();
    u16 keep = s->highlight;
    s->highlight = i;   // the price is the highlighted line's
    u32 price = l->GetGoldPrice(0);
    s->highlight = keep;
    Port_Log("tools: %s: line %d item %04X \"%s\" count %s owner %d %s %u", tag, i, item ? (unsigned)item->id : 0u, item && item->name ? item->name : "?", TextOf(e->BFunc()),
             owner ? (int)owner->varU16 : -1, selling ? "sells for" : "costs", price);
}
static void JobTick(u16* buttons) {
    if (++sJobWait % 12 != 0) return;   // a press every 12 reads
    if (sJobSteps == 0) sJobBase = WidgetCountNow();
    if (++sJobSteps > 400) { JobFail("timed out"); return; }
    bool shop = sJob <= 2;
    WidgetBarter* b = shop ? ShopScreen() : nullptr;
    WidgetMenuSpells* t = shop ? nullptr : TrainScreen();
    if (shop ? !b : !t) {
        if (sJobStage == 0) { JobFail(shop ? "not in a shop" : "not at a trainer"); return; }
        JobFinish("the screen closed");
        return;
    }
    int now = WidgetCountNow();
    BaseWidget* top = WHANDLE ? WHANDLE->tail : nullptr;
    switch (sJobStage) {
    case 0: {   // the right list, then the line
        WidgetTrainShop* l;
        if (shop) {
            l = sJob == 1 ? (WidgetTrainShop*)b->itemWidget : (WidgetTrainShop*)b->partyList;
            if ((WidgetTrainShop*)b->description != l) { *buttons |= sJob == 1 ? CONT_LEFT : CONT_RIGHT; return; }
        } else {
            int want = sJob == 3 ? 0 : 1;
            if (t->isAnimating()) return;
            if (t->selected != want) { *buttons |= (sJobAux++ & 1) ? CONT_LEFT : CONT_RIGHT; return; }
            l = t->SpellSkills[want];
        }
        WSMSub* s = ListSub(l);
        if (sJobLine == -0x10000) {   // `sell bought`
            if (!sJobBought) { JobFail("nothing was bought"); return; }
            sJobLine = -(int)sJobBought;
        }
        if (sJobLine < 0 && s) {   // `sell item <id>`: the pack's line with that item, not equipped (owner 0xFF)
            int found = -1;
            for (int i = 0; i < s->numChoices && found < 0; i++) {
                BaseWidget* own = s->items[i]->AFunc();
                if (s->items[i]->varU16 == (u16)-sJobLine && (!own || own->varU16 == 0xFF)) found = i;
            }
            if (found < 0) { char m[64]; snprintf(m, sizeof m, "the pack has no item %04X unequipped", (unsigned)-sJobLine); JobFail(m); return; }
            sJobLine = found;
        }
        if (s && s->numChoices == 0) { JobFinish("the list is empty"); return; }   // (a trainer with no spells: nothing to try, not a failure)
        if (!s || sJobLine >= s->numChoices) {
            char m[64];
            snprintf(m, sizeof m, "the list has %d line(s)", s ? (int)s->numChoices : 0);
            JobFail(m);
            return;
        }
        if (s->highlight < sJobLine) { *buttons |= CONT_DOWN; return; }
        if (s->highlight > sJobLine) { *buttons |= CONT_UP; return; }
        sJobGold0 = PARTY ? PARTY->Gold : 0;
        if (shop) {
            WSMSub* s0 = ListSub(b->itemWidget);
            WSMSub* s1 = ListSub(b->partyList);
            sJobRows0 = s0 ? s0->numChoices : -1;
            sJobRows1 = s1 ? s1->numChoices : -1;
            ShopRowLog(sJob == 1 ? "buying" : "selling", (WidgetInvShop*)l, sJobLine, sJob == 2);
            if (sJob == 1) sJobBought = s->items[sJobLine]->varU16;
        } else {
            sJobExp0 = TrainerExp();
            BaseWidget* e = s->items[sJobLine];
            if (sJob == 4) {
                WidgetSkillInfo* si = (WidgetSkillInfo*)e;
                Port_Log("tools: training skill: line %d id %04X \"%s\" teacher level %d; exp price %d gold price %d", sJobLine, e->varU16, TextOf(si->skillText),
                         si->skillVal ? (int)si->skillVal->varU16 : -1, (int)l->GetExpPrice(e->varU16), (int)l->GetGoldPrice(e->varU16));
            } else {
                WidgetSpellEntry* se = (WidgetSpellEntry*)e;
                Port_Log("tools: training spell: line %d id %04X \"%s\" rank %d; exp price %d gold price %d", sJobLine, e->varU16, se->spell ? se->spell->base.name : "?",
                         se->spell ? (int)se->spell->level : -1, (int)l->GetExpPrice(e->varU16), (int)l->GetGoldPrice(e->varU16));
            }
        }
        *buttons |= CONT_A;
        sJobStage = 1;
        sJobAux = 0;
        return;
    }
    case 1: {   // what A did: the sell confirm or the training question (on to them), a buy (gold left), or a popup (a refusal, or the first potion's hint)
        if (now > sJobBase) {
            if (sJob == 2 && dynamic_cast<DollBarterConfirm*>(top)) { sJobStage = 2; sJobAux = 0; return; }
            if (sJob >= 3 && dynamic_cast<WidgetChoiceDia*>(top)) { sJobStage = 2; sJobAux = 0; return; }
            bool bought = sJob == 1 && PARTY && PARTY->Gold != sJobGold0;
            const char* text = PopupText(top);
            snprintf(sJobNote, sizeof sJobNote, "%s, popup \"%s\"", bought ? "bought" : "refused", text ? text : "(no text)");
            *buttons |= CONT_B;
            sJobStage = 4;
            sJobAux = 0;
            return;
        }
        if (++sJobAux >= 3) JobFinish(sJob == 1 && PARTY && PARTY->Gold != sJobGold0 ? "bought" : "nothing happened");
        return;
    }
    case 2: {   // the question: sell confirm (Down to the first sale, A) or training ("Yes" is the first: A)
        if (sJob == 2) {
            DollBarterConfirm* c = dynamic_cast<DollBarterConfirm*>(top);
            if (!c) { JobFail("the sell confirm went away"); return; }
            WSMSub* cs = c->scroll ? (WSMSub*)c->scroll->substruct : nullptr;
            if (cs && cs->highlight < 1 && cs->numChoices > 1) { *buttons |= CONT_DOWN; return; }
            snprintf(sJobNote, sizeof sJobNote, "sold");
        } else {
            WidgetChoiceDia* c = dynamic_cast<WidgetChoiceDia*>(top);
            if (!c) { JobFail("the question went away"); return; }
            WSMSub* cs = c->scrollMenu ? (WSMSub*)c->scrollMenu->substruct : nullptr;
            if (cs && cs->highlight > 0) { *buttons |= CONT_UP; return; }
            snprintf(sJobNote, sizeof sJobNote, "trained");
        }
        *buttons |= CONT_A;
        sJobStage = 4;
        sJobAux = 0;
        return;
    }
    case 4: {   // wait for the popups to close (B, then A, as a player would)
        if (now <= sJobBase) { JobFinish(sJobNote); return; }
        if (++sJobAux > 20) { JobFail("a popup would not close"); return; }
        *buttons |= (sJobAux & 1) ? CONT_B : CONT_A;
        return;
    }
    }
}
void Port_ToolsBattleTick(u16* buttons) {
    if (sJob) {   // (the shop tour) `buy` / `sell` / `train`
        JobTick(buttons);
        return;
    }
    if (sAnswer != -1) {   // (the dialogue tour) `answer <k>`: at the answer node, the box's list is driven to option k
        // (D-pad down or up a step at a time, a press every 12 reads, watching the highlight), then A. A node whose
        // options are the speaker's own lines shows its text first and the list only after A: that A is pressed too.
        int shown = Port_ToolsDialogueAnswers();
        WidgetScrollMenu* sm = nullptr;
        if (shown > 0 && gGlobals.scene.diaClass && gGlobals.scene.diaClass->menu && gGlobals.scene.diaClass->menuShown)
            sm = ((DiaMenuSub*)gGlobals.scene.diaClass->menu->substruct)->scrollMenu;
        WSMSub* ms = sm ? (WSMSub*)sm->substruct : nullptr;
        if (shown < 0) {
            Port_Log("tools: answer %d FAILED: no conversation", sAnswer);
            sAnswer = -1;
            sAnswerResult = -1;
        } else if (shown == 0) {
            if (++sAnswerWait > 1800) { Port_Log("tools: answer %d FAILED: no answer node came (30 s, at line %d)", sAnswer, Port_ToolsDialogueLine()); sAnswer = -1; sAnswerResult = -1; }
            else if (sAnswerWait % 12 == 0 && Port_ToolsDialogueBox() == 1) *buttons |= CONT_A;   // a text line before the node (a book's title): read on, as a player does
        } else if (sAnswer >= shown) {
            Port_Log("tools: answer %d FAILED: the node at line %d offers %d option(s)", sAnswer, Port_ToolsDialogueLine(), shown);
            sAnswer = -1;
            sAnswerResult = -1;
        } else if (sAnswer == -2 && ms && ms->numChoices > 0) {
            sAnswer = ms->numChoices - 1;   // `answer last`: the last option of the list on screen
        } else if (sAnswerWait++ % 12 == 0) {
            if (!ms || ms->numChoices == 0) {
                if (++sAnswerStep > 40) { Port_Log("tools: answer %d FAILED: the list of the node at line %d never showed", sAnswer, Port_ToolsDialogueLine()); sAnswer = -1; sAnswerResult = -1; }
                else *buttons |= CONT_A;   // the node's text first
            } else if (ms->highlight < sAnswer) *buttons |= CONT_DOWN;
            else if (ms->highlight > sAnswer) *buttons |= CONT_UP;
            else {
                *buttons |= CONT_A;
                BaseWidget* item = ms->items && sAnswer < ms->numChoices ? ms->items[sAnswer] : nullptr;
                Port_Log("tools: answer %d of %d picked at line %d: line %d", sAnswer, shown, Port_ToolsDialogueLine(), item ? item->varU16 : -1);
                sAnswer = -1;
                sAnswerResult = 0;
            }
        }
        return;
    }
    if (sDialogueLine >= 0) {   // (the battle tour) `dialogue <n> <line>`: the move once the conversation runs
        // (a map talk started with `at` keeps the map's state: the move comes once the talk runs, the shop tour)
        // (a map talk keeps the map's state, so after 20 reads with no scene the move is made; a scene starts over from
        // its first line when the game enters the conversation state, so for one the move waits for that state)
        ++sDialogueWait;
        if (dialougemode_pointer && dialougemode_pointer->borg13_dat &&
            ((gGlobals.gameStateA == GameStateA_Dialog && sDialogueWait > 10) || (sDialogueAt && isDialougeMode() && gGlobals.gameStateA == GameStateA_1 && sDialogueWait > 20))) {
            NextDialogStep(&dialougemode_pointer->inst, dialougemode_pointer->borg13_dat, (u8)sDialogueLine);
            Port_Log("tools: dialogue: moved to line %d", sDialogueLine);
            sDialogueLine = -1;
        } else if (!dialougemode_pointer) {
            Port_Log("tools: dialogue: ended before the move to line %d", sDialogueLine);
            sDialogueLine = -1;
        }
    }
    if (sFall >= 0) {   // (Q21)
        int m = sFall;
        sFall = -1;
        CharSheet* sheet = Port_GameBooted() && PARTY && m < MAXPARTY ? PARTY->Members[m] : nullptr;
        CombatEntity* ent = nullptr;
        if (sheet && gGlobals.gameStateA == GameStateA_Combat && gCombatP)
            for (u32 i = 0; i < gCombatP->EntCount; i++)
                if (gCombatP->combatEnts[i] && gCombatP->combatEnts[i]->charSheetP == sheet) ent = gCombatP->combatEnts[i];
        if (!ent || Entity::isDead(sheet)) {
            Port_Log("tools: fall %d: %s", m, !ent ? "not a fighter in a battle" : "already down");
            return;
        }
        bool theirTurn = gCombatP->current_Ent == ent;
        ToolsFinish(sheet);
        ent->Death();
        Combat_ActorDeath(gGlobals.combatActors[ent->index], ent->index, ent);
        sBattleEndTurn = 31;   // (one Z: the turn being taken ends, so the game goes on to the next and sees the fall)
        Port_Log("tools: %s falls%s; Z ends the turn", sheet->name, theirTurn ? " on their own turn" : "");
        return;
    }
    if (sBattleEndTurn > 0) {   // Z every half second until the battle ends (the turn must end for the game to count)
        if (gGlobals.gameStateA != GameStateA_Combat) sBattleEndTurn = 0;
        else if (--sBattleEndTurn % 30 == 0) *buttons |= 0x2000;
        return;
    }
    if (sAction.kind) {   // (the spell tour) `cast` / `use`: the action on the next player-controlled turn
        ActionTick(buttons);
        if (sAction.kind && sAction.stage < 2) return;   // (waiting or aiming: no Z from `turns` meanwhile)
    }
    if (!sBattle && sTurns != 0) {   // (the battle tour) `turns <n>`: Z for each player-controlled turn
        TurnsTick(buttons);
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
        ToolsFinish(ent->charSheetP);   // (the game's finishing blow: level, endurance and stamina to 0)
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
    // (M23) a load may name a file anywhere: a report folder's save.sav (--load-save <path>)
    if (name.size() > 4 && name.compare(name.size() - 4, 4, ".sav") == 0) return name;
    return (std::filesystem::path(sSaveFolder) / (name + ".sav")).string();
}
const char kSaveMagic[8] = { 'A', 'M', 'A', 'N', 'N', 'S', 'V', '1' };
} // namespace

void Port_ToolsSetSaveFolder(const char* folder) {
    sSaveFolder = folder;
    Port_StateSetFolder((std::filesystem::path(folder).parent_path() / "dumps").string());   // U28
}
std::string Port_ToolsSavePath(const char* file) {   // (M16)
    return (std::filesystem::path(sSaveFolder) / file).string();
}
static std::string sSaveCopyTo;   // (M23) the written save also copied there
void Port_ToolsRequestSave(const char* name) {
    sSaveRequest = name && *name ? name : "quick";
    sSaveCopyTo.clear();
}
bool Port_ToolsCanSave() {
    return Port_GameBooted() && gGlobals.appstate == 1 && gGlobals.gameStateA == GameStateA_1 && PARTY && gPlayer &&
           TerrainPointer && !dialougemode_pointer;
}
void Port_ToolsRequestSaveCopy(const char* name, const char* copyTo) {
    Port_ToolsRequestSave(name);
    sSaveCopyTo = copyTo ? copyTo : "";
}
std::string Port_ToolsSetFlagsText() {
    std::string out;
    if (!Port_GameBooted() || !gameStates) return out;
    std::map<int, const char*> names;
    for (int i = 0; i < Port_ToolsFlagCount(); i++) names[Port_ToolsFlagNumber(i)] = Port_ToolsFlagName(i);
    for (int f = 0; f < gameStates->flagTotal; f++) {
        if (!getEventFlag((u16)f)) continue;
        auto it = names.find(f);
        out += std::string(f < gameStates->bitFlags ? "flag " : "computed ") + std::to_string(f) +
               (it == names.end() ? "" : std::string(" ") + it->second) + "\n";
    }
    return out;
}
void Port_ToolsRequestLoad(const char* name) {
    sLoadRequest = name && *name ? name : "quick";
}
void Port_ToolsSaveTick() {
    if (sSaveRequest.empty() && sLoadRequest.empty()) return;
    if (!Port_GameBooted() || gGlobals.appstate != 1 || gGlobals.gameStateA != GameStateA_1 || !PARTY || !gPlayer ||
        !TerrainPointer || (!sSaveRequest.empty() && dialougemode_pointer)) {   // U28: nor mid-talk (as the game)
        Port_Log("tools: %s '%s': only while walking on a map (no conversation)", sSaveRequest.empty() ? "load" : "save",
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
        // U28 (the save tour): the weather is saved from the copy TakeSnapshot makes (the pause menu, a shop, the
        // autosave take one); without it this save wrote a stale copy (a new game's: clear) and its load brought it back
        bool snap = !gQuestdataSnapshot;
        if (snap) QuestData::TakeSnapshot();
        QuestData::InitSaveFile(&save);
        if (snap) QuestData::FreeSnapshot();
        std::error_code ec;
        std::filesystem::create_directories(sSaveFolder, ec);
        std::ofstream out(SavePath(name), std::ios::binary);
        if (!out) {
            Port_Log("tools: save '%s': couldn't write %s", name.c_str(), SavePath(name).c_str());
            return;
        }
        out.write(kSaveMagic, sizeof(kSaveMagic));
        out.write((const char*)&save, sizeof(save));
        out.close();
        Port_Log("tools: saved '%s' (%s, play time %d, at (%.1f, %.1f))", name.c_str(), save.headerDat.name,
                 save.headerDat.time, gPlayer->collision.pos.x, gPlayer->collision.pos.z);
        if (!sSaveCopyTo.empty()) {   // (M23: the report's own copy)
            std::filesystem::copy_file(SavePath(name), sSaveCopyTo, std::filesystem::copy_options::overwrite_existing, ec);
            if (ec) Port_Log("tools: save '%s': couldn't copy it to %s", name.c_str(), sSaveCopyTo.c_str());
            sSaveCopyTo.clear();
        }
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
    CRCTable::Init();   // as the load menu does (K1: a load with no save before it in the run crashed in CRC.cpp)
    if (!QuestData::VerifyChecksum(&save)) {
        Port_Log("tools: load '%s': the save's checksum is bad", name.c_str());
        return;
    }
    // as the pause menu's Load Game: the record read in, then the trek reloads the map at the saved place
    QuestData::LoadFromMemPak(&save, 0);
    Sky::ResetColors();
    clear_camera_voxel_pointer();   // (the door tour: see Port_ToolsWarpTick)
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
float sWarpX, sWarpZ, sWarpY;
} // namespace
void Port_ToolsRequestWarp(int map, int cellX, int cellY, float x, float z, float y) {
    if (cellX < 0 || cellY < 0) {   // K11c: -1 -1: the region's first cell
        int fx, fy;
        if (Port_MapFirstCell(map, &fx, &fy)) {
            cellX = fx;
            cellY = fy;
        }
    }
    Port_RecordWarp(map, cellX, cellY, x, z);   // (M20: a recording keeps the story's moves)
    sWarp = true;
    sWarpMap = map;
    sWarpCellX = cellX;
    sWarpCellY = cellY;
    sWarpX = x;
    sWarpZ = z;
    sWarpY = y;
}
bool Port_ToolsWarpPending() { return sWarp; }
void Port_ToolsWarpTick() {
    if (!sWarp) return;
    sWarp = false;
    if (!Port_GameBooted() || gGlobals.appstate != 1 || gGlobals.gameStateA != GameStateA_1 || !gPlayer) {
        Port_Log("tools: warp: only while walking on a map");
        return;
    }
    if (isDialougeMode()) {   // K11f: a talk on the map keeps the walking state; warping out of it crashed (its actor freed)
        Port_Log("tools: warp: not during a conversation");
        return;
    }
    if (int popup = Port_ToolsTrekPopup(); popup > 0) {   // U20 (also when it opened after the request)
        Port_Log("tools: warp: the game is paused by %s", Port_ToolsTrekPopupName(popup));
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
    const bool withY = sWarpY > kPortWarpNoY * 0.5f;
    if (withY) pos.y = sWarpY + 1.0f;   // (E5) a height given: the ground is looked for from just above it
    // (E5: with a height, the way a loaded game arrives, which places the player at the whole position; the teleport
    // inside the running trek keeps his own height, and a spot whose ground is far above or below it isn't found:
    // he fell, and the falling rescue took him back. Measured on Linux: Overworld (2, 9), ground at y 27.)
    if (sWarpMap != gGlobals.gameVars.mapDatA || withY) {
        // K11c: into another region as a loaded game goes there (QuestData::Teleport, then the trek restarted from
        // the zone's entry): a teleport inside the running trek loaded the new region with the old cell ("Center
        // scene not in Borg")
        mapFloatDat* entry = &gGlobals.gameVars.MapFloatDatEntry;
        SaveEngineZone(gPlayer, entry);
        entry->mapDatA = (s16)sWarpMap;
        entry->mapDatB = -1;
        entry->MapShort1 = (s16)sWarpCellX;
        entry->MapShort2 = (s16)sWarpCellY;
        entry->playerVec3 = pos;
        // (C-01, the cell tour: the camera starts where it was, moved with the player, so it arrives behind him;
        // started on him, where the camera can't pull back (a world-edge corner: Overworld (9, 16) at (0.17, 0.17))
        // it stayed on its aim and the game stopped: "Focus, and Camera at same Spot!")
        const vec3f& cam = gGlobals.gameVars.camera.pos;
        const vec3f& was = gPlayer->collision.pos;
        entry->cameraVec3.x = pos.x + (cam.x - was.x);
        entry->cameraVec3.y = pos.y + (cam.y - was.y);
        entry->cameraVec3.z = pos.z + (cam.z - was.z);
        gGlobals.playerCharStruct.mapLoadBool = 1;
        set_teleport_obj_loadgame((s16)sWarpMap, (s16)sWarpCellX, (s16)sWarpCellY, &pos);
        engineZone_flag = 0;   // (as QuestData::LoadFile: leaving the trek must not save the zone over this entry)
        // (the door tour: a camera trigger floor the player stands on keeps a 60-frame voxel camera pointing at its
        // map object and at the player's sphere; a door clears it (TeleportPlayer), and the pause menu's load gives it
        // time to run out, but this restarts the trek at once: its first frame followed the old region's freed map
        // into a crash (processVoxelCamera, after the Lighthouse's front door to Overworld (1, 15))
        clear_camera_voxel_pointer();
        gGlobals.playerCharStruct.gameStateB = GameStateB_4;
    } else
        set_teleport_obj_loadgame((s16)sWarpMap, (s16)sWarpCellX, (s16)sWarpCellY, &pos);
    Port_Log("tools: warp to map %d, cell (%d, %d), at (%.1f, %.1f)%s", sWarpMap, sWarpCellX, sWarpCellY, pos.x, pos.z,
             withY ? (", ground looked for from y " + std::to_string(pos.y)).c_str() : "");
}
bool Port_ToolsCellExists(int cellX, int cellY) {
    if (!Port_GameBooted() || !gPlayer) return false;
    if ((unsigned)(cellX - 1) >= 21 || (unsigned)(cellY - 1) >= 29) return false;
    return gLoadedMapIndecies[cellX][cellY][0] != 0 && gLoadedMapIndecies[cellX][cellY][1] != 0;
}

// T6 flags and party
namespace {
struct FlagName { int number; const char* name; };
const FlagName kFlagNames[] = {
#include "flag_names.inc"
};
const int kFlagNameCount = (int)(sizeof(kFlagNames) / sizeof(kFlagNames[0]));
struct Recruit { const char* name; int index; };
const Recruit kRecruits[] = {
    { "Alaron", EntInd_Alaron },   { "Abrecan", EntInd_Abrecan }, { "Arturo", EntInd_Arturo },   { "Baird", EntInd_Baird },
    { "Becan", EntInd_Becan },     { "Brenna", EntInd_Brenna },   { "Donovan", EntInd_Donovan }, { "Dougal", EntInd_Dougal },
    { "Farris", EntInd_Farris },   { "Godric", EntInd_Godric },   { "Keelin", EntInd_Keelin },   { "Niesen", EntInd_Niesen },
    { "Rheda", EntInd_Rheda },     { "Sholeh", EntInd_Sholeh },
};
const int kRecruitCount = (int)(sizeof(kRecruits) / sizeof(kRecruits[0]));
const char* const kStatNames[STATCOUNT] = { "INT", "WIL", "DEX", "END", "STR", "STAM", "LV" };
bool SameName(const char* a, const char* b) {
    for (;; a++, b++) {
        char x = *a >= 'A' && *a <= 'Z' ? *a + 32 : *a, y = *b >= 'A' && *b <= 'Z' ? *b + 32 : *b;
        if (x != y) return false;
        if (!x) return true;
    }
}
} // namespace

int Port_ToolsFlagCount() {
    return kFlagNameCount;
}
int Port_ToolsFlagNumber(int i) {
    return i >= 0 && i < kFlagNameCount ? kFlagNames[i].number : -1;
}
const char* Port_ToolsFlagName(int i) {
    return i >= 0 && i < kFlagNameCount ? kFlagNames[i].name : "";
}
int Port_ToolsFlagFind(const char* name) {
    if (!name || !*name) return -1;
    if (*name >= '0' && *name <= '9') return atoi(name);
    for (int i = 0; i < kFlagNameCount; i++)
        if (SameName(kFlagNames[i].name, name)) return kFlagNames[i].number;
    return -1;
}
bool Port_ToolsFlagGet(int flag) {
    if (!Port_GameBooted() || flag < 0 || flag >= FLAG_Total) return false;
    return getEventFlag((u16)flag) != 0;
}
// The dialogue tour: a computed flag (5001 and up: a rule on other flags) is "set" by setting the flags its rule
// reads, chosen so the rule gives `on`, down to the bit flags (recursively; the rules are not deep). `out` collects
// what was set. Returns false when no choice gives `on` (a rule with no inputs).
static bool FlagSolve(u16 flag, bool on, int depth, std::string& out) {
    if (!gameStates || flag >= gameStates->flagTotal || depth > 8) return false;
    Struct_State* st = &gameStates->States_pointer[flag];
    if (st->type >= FLAG_BIT) {
        if (flag <= FLAG_True) return (flag == FLAG_True) == on;
        setEventFlag(flag, on);
        char one[24]; snprintf(one, sizeof one, " %u %s", flag, on ? "on" : "off"); out += one;
        return true;
    }
    int n = st->length; if (n > 16) n = 16;
    u16 full = gamestateShortANDfeild[n];
    // the input bits (or count) the rule wants
    u16 want = 0; bool count = st->type == FLAG_CNT;
    switch (st->type) {
    case FLAG_LOG:
        switch (st->command) {
        case FLAG_AND: want = on ? full : 0; break;
        case FLAG_IOR: want = on ? 1 : 0; break;
        case FLAG_EOR: want = on ? 1 : 0; break;
        case FLAG_NOT: want = on ? 0 : 1; break;
        case FLAG_MSK: want = on ? (st->shortA & full) : ((st->shortA ^ 1) & full); break;
        default: return false;
        }
        break;
    case FLAG_VAL: case FLAG_CNT:
        switch (st->command) {
        case FLAG_EQU: want = on ? st->shortA : st->shortA ^ 1; break;
        case FLAG_NEQ: want = on ? st->shortA ^ 1 : st->shortA; break;
        case FLAG_GRT: want = on ? st->shortA + 1 : 0; break;
        case FLAG_LST: want = on ? 0 : st->shortA; break;
        default: return false;
        }
        if (count && want > (u16)n) return false;
        if (!count && (want & ~full)) return false;
        break;
    default: return false;
    }
    if (n == 0) return false;
    bool ok = true;
    EventFlag* inputs = gameStates->other_pointer + st->shortB;
    for (int i = 0; i < n; i++) {
        if (inputs[i] == 0xFFFF) continue;
        bool bit = count ? i < want : (want >> i) & 1;
        if (!FlagSolve(inputs[i], bit, depth + 1, out)) ok = false;
    }
    return ok;
}
void Port_ToolsFlagSet(int flag, bool on) {
    if (!Port_GameBooted() || flag < 0 || flag >= FLAG_Total) return;
    if (gameStates && flag >= gameStates->bitFlags) {   // a computed flag: set what its rule reads
        std::string set;
        bool ok = FlagSolve((u16)flag, on, 0, set);
        set_gamestateFunnel_f(gameStates);
        Port_Log("tools: flag %d %s (computed; set%s%s): it is %s", flag, on ? "on" : "off", set.c_str(),
                 ok ? "" : "; part of the rule can't be chosen", getEventFlag((u16)flag) ? "on" : "off");
        return;
    }
    setEventFlag((u16)flag, on);
    Port_Log("tools: flag %d %s", flag, on ? "on" : "off");
}
int Port_ToolsRecruitCount() {
    return kRecruitCount;
}
bool Port_ToolsDismiss(const char* name) {
    if (!Port_GameBooted() || !PARTY) return false;
    for (int i = 0; i < kRecruitCount; i++) {
        if (!SameName(kRecruits[i].name, name)) continue;
        ItemID id = IDEnt(entityList[kRecruits[i].index]);
        u32 before = get_memUsed();
        bool ok = PARTY->removeAliveMemberByID(id) != 0;
        Port_Log("tools: dismiss %s: %s (heap %u -> %u)", kRecruits[i].name, ok ? "left" : "not in the party", before, get_memUsed());
        return ok;
    }
    Port_Log("tools: dismiss %s: unknown", name ? name : "?");
    return false;
}
const char* Port_ToolsRecruitName(int i) {
    return i >= 0 && i < kRecruitCount ? kRecruits[i].name : "";
}
bool Port_ToolsRecruit(const char* name) {
    if (!Port_GameBooted() || !PARTY) return false;
    for (int i = 0; i < kRecruitCount; i++) {
        if (!SameName(kRecruits[i].name, name)) continue;
        ItemID id = IDEnt(entityList[kRecruits[i].index]);
        for (int m = 0; m < MAXPARTY; m++)
            if (PARTY->Members[m] && PARTY->Members[m]->ID == id) {
                Port_Log("tools: recruit %s: already in the party", kRecruits[i].name);
                return false;
            }
        bool ok = PARTY->AddMember(id) != 0;
        Port_Log("tools: recruit %s: %s", kRecruits[i].name, ok ? "joined" : "no room");
        return ok;
    }
    Port_Log("tools: recruit %s: unknown", name ? name : "?");
    return false;
}
int Port_ToolsGold() {   // K11j: `expect gold <n>` (as an int: gold above 2^31 reads negative, as the game prints it)
    return Port_GameBooted() && PARTY ? (int)PARTY->Gold : -1;
}
int Port_ToolsRegion() {   // N2: `expect region <n>`
    return Port_GameBooted() && gGlobals.appstate == 1 ? (int)gGlobals.gameVars.mapDatA : -1;
}
int Port_ToolsCell() {   // N2: `expect cell <x * 100 + y>`
    return Port_GameBooted() && gGlobals.appstate == 1 ? (int)gGlobals.gameVars.mapShort1 * 100 + gGlobals.gameVars.mapShort2 : -1;
}
int Port_ToolsSenseAuraOpen() {   // U12: `wait-until aura 1` (the box closes at any press)
    if (!Port_GameBooted() || gGlobals.gameStateA != GameStateA_Combat || !gCombatP) return -1;
    return gCombatP->SenseAuraWidget ? 1 : 0;
}
// (the story tour) What holds the map paused (the parts of the game's isPaused(), src/game/GameTrek.cpp). A script that
// starts talks with `talk` and moves with `warp` never presses A or B on the map, so a popup the game opens after a
// talk ("A new journal entry has been added.") stayed open: the stick did nothing and walk-in objects waited.
int Port_ToolsTrekPopup() {
    if (!Port_GameBooted()) return -1;
    if (!gPlayer || gGlobals.gameStateA != GameStateA_1) return 0;   // (a battle, a scene: nothing holds the map)
    const player_char_struct* pc = &gGlobals.playerCharStruct;
    if (pc->text_window) return 1;
    if (gPopupWidget || freeWidgetFunc) return 2;
    if (gGlobals.scene.diaClass && gGlobals.scene.diaClass->menu) return 3;
    if (pc->smallerDebugWindow || pc->debugMenuTP || pc->debugMenuActor || pc->debugMenuUnused0 || pc->debugMenuEnemy ||
        pc->debugMenuArena || pc->debugMenuUnused1)
        return 4;
    return 0;
}
const char* Port_ToolsTrekPopupName(int popup) {
    switch (popup) {
        case 0: return "nothing";
        case 1: return "a text popup (A or B closes it)";
        case 2: return "a popup widget";
        case 3: return "a conversation's menu";
        case 4: return "a debug menu";
    }
    return "no game";
}
bool Port_ToolsSetGold(u32 gold) {   // K11j: `gold <n>`
    if (!Port_GameBooted() || !PARTY) return false;
    PARTY->Gold = gold;
    Port_Log("tools: gold set to %u", gold);
    return true;
}
int Port_ToolsPartySize() {   // K11f: `expect party <n>`
    return Port_GameBooted() && PARTY ? PARTY->PartySize : 0;
}
int Port_ToolsPartyCount() {
    return Port_GameBooted() && PARTY ? MAXPARTY : 0;
}
const char* Port_ToolsPartyName(int member) {
    if (!Port_GameBooted() || !PARTY || member < 0 || member >= MAXPARTY || !PARTY->Members[member]) return "";
    return PARTY->Members[member]->name ? PARTY->Members[member]->name : "?";
}
int Port_ToolsPartyStat(int member, int stat, bool base) {
    if (!Port_GameBooted() || !PARTY || member < 0 || member >= MAXPARTY || !PARTY->Members[member] ||
        !PARTY->Members[member]->Stats || stat < 0 || stat >= STATCOUNT)
        return -1;
    CharStats_s* st = PARTY->Members[member]->Stats;
    return base ? st->Base[stat] : CharStats::getModded(st, (u8)stat);   // (the raw base: getBase caps it)
}
bool Port_ToolsPartySetStat(int member, int stat, int value) {
    if (!Port_GameBooted() || !PARTY || member < 0 || member >= MAXPARTY || !PARTY->Members[member] ||
        !PARTY->Members[member]->Stats || stat < 0 || stat >= STATCOUNT || value < 0 || value > 255)
        return false;
    CharStats_s* st = PARTY->Members[member]->Stats;
    // as CharStats::AddBase, without its cap
    int d = value - st->Base[stat];
    st->Base[stat] = (u8)value;
    st->magicMod[stat] = (u8)(st->magicMod[stat] + d);
    CharStats::addModdedHealth(st, (u8)stat, d);
    Port_Log("tools: %s's %s set to %d (base)", Port_ToolsPartyName(member), kStatNames[stat], value);
    return true;
}
static const char* const kSkillNames[SKILLCOUNT] = {"Alchemist", "Diplomat", "Healer", "Loremaster", "Mechanic", "Merchant",
                                                    "Ranger", "Stealth", "Thief", "Troubadour", "Warrior", "Wizard"};
static bool SameNoCase(const char* a, const char* b) {   // (MSVC has no strcasecmp)
    for (; *a && *b; a++, b++)
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return false;
    return *a == 0 && *b == 0;
}
int Port_ToolsSkillByName(const char* name) {   // N3
    for (int i = 0; i < SKILLCOUNT; i++)
        if (SameNoCase(name, kSkillNames[i])) return i;
    char* end = nullptr;
    long n = strtol(name, &end, 10);
    return end && *end == 0 && n >= 0 && n < SKILLCOUNT ? (int)n : -1;
}
bool Port_ToolsPartySetSkill(int member, int skill, int value) {   // N3: `skill <member> <skill> <n>`
    if (!Port_GameBooted() || !PARTY || member < 0 || member >= MAXPARTY || !PARTY->Members[member] ||
        !PARTY->Members[member]->Skills || skill < 0 || skill >= SKILLCOUNT || value < 0 || value > SKILLMAXMOD)
        return false;
    CharSkills* sk = PARTY->Members[member]->Skills;
    s8 d = (s8)(value - sk->SkillBase[skill]);
    sk->SkillBase[skill] = (s8)value;
    sk->SkillModded[skill] = (s8)(sk->SkillModded[skill] + d);
    Port_Log("tools: %s's %s skill set to %d (base)", Port_ToolsPartyName(member), kSkillNames[skill], value);
    return true;
}
bool Port_ToolsPartyTeachSpell(int member, int spellIndex, int level) {   // N5: `spell <member> <index> <level>`
    if (!Port_GameBooted() || !PARTY || member < 0 || member >= MAXPARTY || !PARTY->Members[member] ||
        !PARTY->Members[member]->spellbook || spellIndex < 0 || spellIndex >= SpellInd_TOTAL || level < 1 || level > 10)
        return false;
    CharSheet* chara = PARTY->Members[member];
    ItemID id = (ItemID)((DB_SPELL << 8) | SpellList[spellIndex]);
    u8 at;
    if (chara->spellbook->HaveSpell(id, &at)) chara->spellbook->spells[at]->level = (u8)level;
    else chara->spellbook->NewSpell(id, (u8)level);
    const char* name = "?";
    if (chara->spellbook->HaveSpell(id, &at) && chara->spellbook->spells[at]) name = chara->spellbook->spells[at]->base.name;
    Port_Log("tools: %s learns %s (spell %d) at level %d", Port_ToolsPartyName(member), name, spellIndex, level);
    return true;
}
const char* Port_ToolsStatName(int stat) {
    return stat >= 0 && stat < STATCOUNT ? kStatNames[stat] : "?";
}
int Port_ToolsPartyHP(int member) {   // (B07)
    if (!Port_GameBooted() || !PARTY || member < 0 || member >= MAXPARTY || !PARTY->Members[member] ||
        !PARTY->Members[member]->Stats)
        return -1;
    return Entity::getHPCurrent(PARTY->Members[member]);
}
int Port_ToolsPartyEffects(int member) {   // (U108) potions and spells running on the member (-1: none there)
    if (!Port_GameBooted() || !PARTY || member < 0 || member >= MAXPARTY || !PARTY->Members[member]) return -1;
    CharSheet* c = PARTY->Members[member];
    int n = 0;
    if (c->potionEffects)
        for (int k = 0; k < POTION_FXMAX; k++) n += c->potionEffects[k] != NULL;
    if (c->effects)
        for (int k = 0; k < MAGIC_FXMAX; k++) n += c->effects[k] != NULL;
    return n;
}
bool Port_ToolsDoors(int trips) {   // (E05)
    if (!Port_GameBooted() || trips < 1) return false;
    for (int i = 0; i < trips; i++) memset_voxelChart_entries();
    Port_Log("tools: doors %d: the voxel chart counted down as %d door trips", trips, trips);
    return true;
}
bool Port_ToolsDrink(int member, u16 potion) {   // U28
    if (!Port_GameBooted() || !PARTY || member < 0 || member >= MAXPARTY || !PARTY->Members[member] ||
        gGlobals.gameStateA != GameStateA_1 || ITEMIDTYPE(potion) != DB_POTION)
        return false;
    s32 slot = PARTY->Inventory->GetItemIndex((ItemID)potion);
    if (slot < 0) {
        Port_Log("tools: drink %04X: none in the pack", potion);
        return false;
    }
    gGlobals.text[0] = 0;
    if (!Entity::UsePotion(PARTY->Members[member], (u8)slot, (u8)GETINDEX(potion), gGlobals.text)) {
        Port_Log("tools: drink %04X: refused \"%s\"", potion, gGlobals.text);
        return false;
    }
    Port_Log("tools: %s drank %04X (%d left)", PARTY->Members[member]->name, potion, Port_ToolsItemCount(potion));
    return true;
}
bool Port_ToolsGive(u16 item, int count) {   // (Q22)
    if (!Port_GameBooted() || !PARTY || !PARTY->Inventory || count < 1) return false;
    PARTY->Inventory->AddItem(item, count);
    Port_Log("tools: give %04X x%d: the pack holds %d", item, count, Port_ToolsItemCount(item));
    return true;
}
// K10b (B17): the item `id` member `member` wears (weapon, armor, shield or a piece of gear), its gear index in *gearIndex
// (-1 for the weapon, -2 armor, -3 shield), or null.
static ItemInstance* WornItem(int member, u16 id, int* gearIndex) {
    if (!Port_GameBooted() || !PARTY || member < 0 || member >= MAXPARTY || !PARTY->Members[member]) return nullptr;
    CharSheet* c = PARTY->Members[member];
    if (c->weapons && c->weapons->base.id == id) { *gearIndex = -1; return &c->weapons->base; }
    if (c->armor[0] && c->armor[0]->base.id == id) { *gearIndex = -2; return &c->armor[0]->base; }
    if (c->armor[1] && c->armor[1]->base.id == id) { *gearIndex = -3; return &c->armor[1]->base; }
    if (c->pItemList)
        for (u32 i = 0; i < c->pItemList->maxItems; i++)
            if (c->pItemList->pItem[i] && c->pItemList->pItem[i]->base.id == id) {
                *gearIndex = (int)i;
                return &c->pItemList->pItem[i]->base;
            }
    return nullptr;
}
bool Port_ToolsEquip(int member, u16 item) {
    if (!Port_GameBooted() || !PARTY || !PARTY->Inventory || member < 0 || member >= MAXPARTY || !PARTY->Members[member])
        return false;
    s32 slot = PARTY->Inventory->GetItemIndex(item);
    if (slot < 0) {
        Port_Log("tools: equip %04X: not in the pack", item);
        return false;
    }
    ItemID replaced = 0;
    u8 error = PARTY->GetEquipError((u8)member, (char)slot, &replaced);   // (the party menu's own path)
    int gearIndex;
    ItemInstance* worn = WornItem(member, item, &gearIndex);
    static const char* const kAspects[] = {"no aspect", "lunar", "solar", "aspect ?"};
    ItemInstance* inPack = PARTY->Inventory->GetItemEntry(slot) ? &PARTY->Inventory->GetItemEntry(slot)->base : nullptr;
    Port_Log("tools: equip %04X on %s: %s %d (charges %d; replaced %04X; the pack holds %d more; the item %s, %s %s)", item,
             Port_ToolsPartyName(member), error ? "refused, error" : "worn", error,
             worn && worn->spellCharge ? worn->spellCharge->Charges : -1, replaced, Port_ToolsItemCount(item),
             kAspects[inPack && inPack->aspect < 3 ? inPack->aspect : 3], Port_ToolsPartyName(member),
             kAspects[PARTY->Members[member]->EXP && PARTY->Members[member]->EXP->GetAspect() < 3 ? PARTY->Members[member]->EXP->GetAspect() : 3]);
    return error == 0 && worn;
}
bool Port_ToolsUnequip(int member, u16 item) {
    int gearIndex;
    if (!WornItem(member, item, &gearIndex)) {
        Port_Log("tools: unequip %04X: %s doesn't wear it", item, Port_ToolsPartyName(member));
        return false;
    }
    u8 error = gearIndex == -1 ? PARTY->RemoveWeaponsFrom((u8)member)
             : gearIndex == -2 ? PARTY->RemoveArmorFrom((u8)member)
             : gearIndex == -3 ? PARTY->RemoveShieldFrom((u8)member)
                               : PARTY->RemoveGearFrom((u8)member, (u8)gearIndex);
    Port_Log("tools: unequip %04X from %s: %s (the pack holds %d)", item, Port_ToolsPartyName(member),
             error ? "refused" : "into the pack", Port_ToolsItemCount(item));
    return error == 0;
}
bool Port_ToolsSetCharges(int member, u16 item, int charges) {
    int gearIndex;
    ItemInstance* worn = WornItem(member, item, &gearIndex);
    if (!worn || !worn->spellCharge || charges < 0 || charges > 127) return false;
    int was = worn->spellCharge->Charges;
    worn->SetMagicCharges((s8)charges);
    Port_Log("tools: charges of %04X on %s: %d (were %d)", item, Port_ToolsPartyName(member), worn->spellCharge->Charges, was);
    return true;
}
int Port_ToolsCharges(int member, u16 item) {
    int gearIndex;
    ItemInstance* worn = WornItem(member, item, &gearIndex);
    return worn && worn->spellCharge ? worn->spellCharge->Charges : -1;
}
int Port_ToolsItemCount(u16 item) {   // (Q22; K10b: every slot, as a used wand keeps a slot of its own since K10a)
    if (!Port_GameBooted() || !PARTY || !PARTY->Inventory) return -1;
    int total = 0;
    for (s32 i = 0; i < 128; i++) {
        Inventory_item* e = PARTY->Inventory->GetItemEntry(i);
        if (e && e->base.id == item) total += e->Quantity;
    }
    return total;
}
bool Port_ToolsPartySetHP(int member, int hp) {   // (B07)
    int now = Port_ToolsPartyHP(member);
    if (now < 0 || hp < 0) return false;
    CharSheet* m = PARTY->Members[member];
    int max = Entity::getHPMax(m);
    if (hp > max) hp = max;
    if (hp < now) Entity::DamageToLevel(m, (u16)(now - hp), nullptr);
    else if (hp > now) Entity::addHP(m, (u16)(hp - now));
    Port_Log("tools: %s's HP set to %d (was %d, max %d; now %d)", Port_ToolsPartyName(member), hp, now, max,
             Entity::getHPCurrent(m));
    return true;
}

// T7 an encounter
namespace {
struct EntityName { const char* name; int index; };
const EntityName kEntityNames[] = {
#include "entity_names.inc"
};
const int kEntityNameCount = (int)(sizeof(kEntityNames) / sizeof(kEntityNames[0]));
int sEncounter[12];
int sEncounterCount = 0;
} // namespace

int Port_ToolsEntityCount() {
    return kEntityNameCount;
}
const char* Port_ToolsEntityName(int i) {
    return i >= 0 && i < kEntityNameCount ? kEntityNames[i].name : "";
}
int Port_ToolsEntityFind(const char* name) {
    if (!name || !*name) return -1;
    for (int i = 0; i < kEntityNameCount; i++)
        if (SameName(kEntityNames[i].name, name)) return kEntityNames[i].index;
    return -1;
}
void Port_ToolsRequestEncounter(const int* entIndices, int count) {
    sEncounterCount = count < 0 ? 0 : count > 12 ? 12 : count;
    for (int i = 0; i < sEncounterCount; i++) sEncounter[i] = entIndices[i];
}
void Port_ToolsEncounterTick() {
    if (!sEncounterCount) return;
    int count = sEncounterCount;
    sEncounterCount = 0;
    if (!Port_GameBooted() || gGlobals.appstate != 1 || gGlobals.gameStateA != GameStateA_1 || !gPlayer || !PARTY) {
        Port_Log("tools: encounter: only while walking on a map");
        return;
    }
    // as load_camp_ambush fills the record, with the chosen enemies
    EncounterDat* encounter = &gGlobals.encounterDat;
    get_battle_terrain(encounter);
    encounter->collisionByte = 2;
    encounter->globalLoot = 0;
    encounter->aniByte = 0;
    encounter->EncounterID = 0;
    encounter->canFlee = true;
    encounter->fromMapObject = 0;
    encounter->mapDatA = gGlobals.gameVars.mapDatA;
    encounter->MapSAhortA = gGlobals.gameVars.mapShort1;
    encounter->MapShortB = gGlobals.gameVars.mapShort2;
    for (int i = 0; i < 12; i++) encounter->enemy_entities[i] = i < count ? IDEnt(entityList[sEncounter[i]]) : 0;
    gGlobals.combatBytes[2] = true;
    gGlobals.playerCharStruct.gameStateB = GameStateB_2;
    Port_Log("tools: an encounter with %d enemies", count);
    for (int i = 0; i < count; i++) {
        const char* name = "?";
        for (int k = 0; k < kEntityNameCount; k++)
            if (kEntityNames[k].index == sEncounter[i]) name = kEntityNames[k].name;
        Port_Log("tools:   enemy %d: %s", i + 1, name);
    }
}

// The battle tour: `fight <object>` and `camp-ambush <terrain> <tier>`
void Emergency_skeleton_func(monsterparty_dat* party);   // src/game/Globals.cpp
extern float camp_float_array[30];                        // src/gameclasses/Party.cpp: each terrain's camp risk
static const char* EntityNameOf(ItemID id) {
    for (int k = 0; k < kEntityNameCount; k++)
        if (IDEnt(entityList[kEntityNames[k].index]) == id) return kEntityNames[k].name;
    return "?";
}
static void LogEncounterEnemies(const char* what) {
    std::string list;
    int n = 0;
    for (int i = 0; i < 12; i++) {
        ItemID id = gGlobals.encounterDat.enemy_entities[i];
        if (!id) continue;
        char one[64];
        snprintf(one, sizeof one, " %s (%04X)", EntityNameOf(id), id);
        list += one;
        n++;
    }
    Port_Log("tools: %s: %d enemies:%s", what, n, list.empty() ? " none" : list.c_str());
}
static bool BattleToolWalking(const char* what) {
    if (!Port_GameBooted() || gGlobals.appstate != 1 || gGlobals.gameStateA != GameStateA_1 || !gPlayer || !PARTY ||
        !gGlobals.gameVars.borg9DatPointer || isDialougeMode()) {
        Port_Log("tools: %s: only while walking on a map", what);
        return false;
    }
    if (int popup = Port_ToolsTrekPopup(); popup > 0) {   // (U20's rule)
        Port_Log("tools: %s: the game is paused by %s", what, Port_ToolsTrekPopupName(popup));
        return false;
    }
    return true;
}
// `fight <object>`: the battle of the cell's battle party <object>, started as its touch does when it chases the player
// (Wander.cpp: battle_setup_func with its won flag, the wanderer stopped, the fade to the trek's combat state), so its
// own size roll, battlefield and loot. Only a shown battle party whose wanderer stands on the map.
bool Port_ToolsFight(int object) {
    char what[32];
    snprintf(what, sizeof what, "fight %d", object);
    if (!BattleToolWalking(what)) return false;
    Borg9Data* map = gGlobals.gameVars.borg9DatPointer;
    if (object < 0 || object >= map->voxelObjCount) {
        Port_Log("tools: %s: the cell has %u objects", what, map->voxelObjCount);
        return false;
    }
    voxelObject* v = &map->voxelObjs[object];
    if (v->header.type != VOXEL_MonsterParty || v->monster.borg_13) {
        Port_Log("tools: %s: not a battle party (kind %u, dialogue %u)", what, v->header.type,
                 v->header.type == VOXEL_MonsterParty ? v->monster.borg_13 : 0);
        return false;
    }
    if (!some_monster_check(v, map)) {
        Port_Log("tools: %s: not shown (won flag %u %s, flag A %u)", what, v->header.flagB,
                 getEventFlag(v->header.flagB) ? "set" : "clear", v->header.flagA);
        return false;
    }
    WanderManager* wm = &gGlobals.wander;
    Wanderer* w = nullptr;
    if (wm->wanderSubstructs && v->monster.wandererIndex < wm->wanderersmax) {
        Wanderer* c = &wm->wanderSubstructs[v->monster.wandererIndex];
        if (c->isActive && c->VoxelIndex == object && c->playerDat) w = c;
    }
    if (!w) {
        Port_Log("tools: %s: its wanderer isn't on the map", what);
        return false;
    }
    gGlobals.encounterDat.collisionByte = 2;
    gGlobals.encounterDat.aniByte = 0;
    battle_setup_func(v, v->header.flagB, w->VoxelIndex);
    w->moveType = 0;
    FadeToTrekState(GameStateB_2);
    Port_Log("tools: %s: the party at (%.1f, %.1f), avatar %04X, size %u-%u, won flag %u, battlefield %u",
             what, w->playerDat->collision.pos.x, w->playerDat->collision.pos.z, v->monster.entityID, v->monster.minsize,
             v->monster.maxsize, v->header.flagB, gGlobals.encounterDat.battlefield);
    LogEncounterEnemies(what);
    return true;
}
// `camp-ambush <terrain 0-26> <tier 0-9>`: a camp ambush from the ROM table's entry (load_camp_ambush's own steps with
// the terrain's row and the tier given instead of the map's terrain and the party's level; the battlefield is the
// spot's), then the combat state as making camp does. Tiers 5-9 are never read by the game (R31).
bool Port_ToolsCampAmbush(int terrain, int tier) {
    char what[40];
    snprintf(what, sizeof what, "camp-ambush %d %d", terrain, tier);
    if (terrain < 0 || terrain > 26 || tier < 0 || tier > 9) {
        Port_Log("tools: %s: terrain 0-26, tier 0-9", what);
        return false;
    }
    if (!BattleToolWalking(what)) return false;
    EncounterDat* encounter = &gGlobals.encounterDat;
    get_battle_terrain(encounter);
    encounter->collisionByte = 2;
    encounter->globalLoot = 0;
    encounter->aniByte = 0;
    encounter->EncounterID = 0;
    encounter->canFlee = false;
    gGlobals.combatBytes[2] = true;
    monsterpartyEntry fromRom[2];
    uintptr_t romAddr = (uintptr_t)ROM_PTR(u8, campAmbushTable_OFFSET) + terrain * 80 + tier * sizeof(fromRom);   // (a ROM offset)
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
    Port_Log("tools: %s%s: risk %.2f, entries %s (%04X) %u-%u and %s (%04X) %u-%u, battlefield %u", what,
             tier >= 5 ? " (a tier the game never reads)" : "", camp_float_array[terrain],
             fromRom[0].enemyID ? EntityNameOf(fromRom[0].enemyID) : "none", fromRom[0].enemyID, fromRom[0].min, fromRom[0].max,
             fromRom[1].enemyID ? EntityNameOf(fromRom[1].enemyID) : "none", fromRom[1].enemyID, fromRom[1].min, fromRom[1].max,
             encounter->battlefield);
    Emergency_skeleton_func(&party);
    LogEncounterEnemies(what);
    gGlobals.playerCharStruct.gameStateB = GameStateB_2;
    return true;
}

// The battle tour's `dialogue <n> [<line>]`: conversation <n> started where the player stands (as the camp's scenes
// start theirs: dialoug_func with the current map), then, with a line, moved straight to that line with the game's own
// step (NextDialogStep, as CreateNewDialouge_ does): the conversations that start a battle set their monsters and
// battlefield on lines just before it, so a script jumps to the first of those and presses through.
bool Port_ToolsDialogue(int borg13, int line) {
    char what[40];
    snprintf(what, sizeof what, "dialogue %d", borg13);
    if (!BattleToolWalking(what)) return false;
    // a dialogue object of the cell for it: its reference point and map, as the game starts it (a scene's cameras and
    // actors are placed from that point; from point 0 a scene away from its map read a missing camera object)
    Borg9Data* map = gGlobals.gameVars.borg9DatPointer;
    const voxelObject* spot = nullptr;
    for (u16 i = 0; map->voxelObjs && i < map->voxelObjCount && !spot; i++)
        if (map->voxelObjs[i].header.type == VOXEL_Dialouge && map->voxelObjs[i].dialoug.borg_13 == borg13) spot = &map->voxelObjs[i];
    if (spot) {
        const dialoug_dat& d = spot->dialoug;
        Port_Log("tools: %s: from its dialogue object (reference point %u)", what, d.RefPointID);
        dialoug_func((u32)borg13, d.RefPointID, d.MapDatA, d.MapShortA, d.MapShortB, 0x7FFF);
    } else
        dialoug_func((u32)borg13, 0, gGlobals.gameVars.mapDatA, gGlobals.gameVars.mapShort1, gGlobals.gameVars.mapShort2, 0x7FFF);
    if (!dialougemode_pointer || !dialougemode_pointer->borg13_dat) {
        Port_Log("tools: %s: the game didn't start it", what);
        return false;
    }
    if (line >= 0) {
        if (line >= dialougemode_pointer->borg13_dat->CmdCount) {
            Port_Log("tools: %s: it has %u lines, not %d", what, dialougemode_pointer->borg13_dat->CmdCount, line);
            return false;
        }
        // (the scene starts over from its first line when the game enters the conversation state: the move waits
        // for that; Port_ToolsBattleTick)
        sDialogueLine = line;
        sDialogueWait = 0;
        sDialogueAt = false;
    }
    Port_Log("tools: %s started%s%d", what, line >= 0 ? " at line " : "", line >= 0 ? line : 0);
    return true;
}
// The dialogue tour: `dialogue <n> at <object>`: conversation n started from map object <object> of the player's cell
// the way the game starts it there: a dialogue object (its reference point and map) through dialoug_func, a talking
// NPC (a monster party with that dialogue) as A beside it (as `talk`, which needs the NPC standing: shown and placed).
bool Port_ToolsDialogueAt(int borg13, int object, int line) {
    char what[64];
    if (line >= 0) snprintf(what, sizeof what, "dialogue %d at %d line %d", borg13, object, line);
    else snprintf(what, sizeof what, "dialogue %d at %d", borg13, object);
    if (!BattleToolWalking(what)) return false;
    Borg9Data* map = gGlobals.gameVars.borg9DatPointer;
    if (!map->voxelObjs || object < 0 || object >= map->voxelObjCount) {
        Port_Log("tools: %s: the cell has %u objects", what, map->voxelObjs ? map->voxelObjCount : 0);
        return false;
    }
    voxelObject* v = &map->voxelObjs[object];
    if (v->header.type == VOXEL_Dialouge) {
        if (v->dialoug.borg_13 != (u32)borg13) {
            Port_Log("tools: %s: that dialogue object holds dialogue %u", what, v->dialoug.borg_13);
            return false;
        }
        const dialoug_dat& d = v->dialoug;
        Port_Log("tools: %s: a dialogue object at (%.1f, %.1f), reference point %u", what, v->header.pos.x, v->header.pos.z, d.RefPointID);
        dialoug_func((u32)borg13, d.RefPointID, d.MapDatA, d.MapShortA, d.MapShortB, 0x7FFF);
    } else if (v->header.type == VOXEL_MonsterParty && v->monster.borg_13) {
        if (v->monster.borg_13 != (u32)borg13) {
            Port_Log("tools: %s: that NPC holds dialogue %u", what, v->monster.borg_13);
            return false;
        }
        if (!some_monster_check(v, map)) {
            Port_Log("tools: %s: the NPC isn't shown here (flag A %u, bits %04X)", what, v->header.flagA, v->header.Bitfeild);
            return false;
        }
        WanderManager* wm = &gGlobals.wander;
        bool standing = false;
        for (s16 k = 0; wm->wanderSubstructs && k < wm->wanderersmax; k++)
            if (wm->wanderSubstructs[k].isActive && wm->wanderSubstructs[k].VoxelIndex == object &&
                &wm->wanderSubstructs[k] == &wm->wanderSubstructs[v->monster.wandererIndex] &&
                (u32)wm->wanderSubstructs[k].MapTally == MAPCENTER.MapTally && wm->wanderSubstructs[k].playerDat)
                standing = true;
        if (!standing) {
            Port_Log("tools: %s: the NPC (entity %04X) isn't standing here yet", what, v->monster.entityID);
            return false;
        }
        Port_Log("tools: %s: the talking NPC %04X at (%.1f, %.1f)", what, v->monster.entityID, v->header.pos.x, v->header.pos.z);
        run_voxelFuncs0(v, object, 0);
        if (!dialougemode_pointer) {   // (U26, DL-01: a talk whose first step ends it has come and gone)
            Port_Log("tools: %s: ended on its first step (or never started)", what);
            return true;
        }
    } else {
        Port_Log("tools: %s: object %d is of type %u, not a dialogue object or a talking NPC", what, object, v->header.type);
        return false;
    }
    if (!dialougemode_pointer || !dialougemode_pointer->borg13_dat) {
        Port_Log("tools: %s: the game didn't start it", what);
        return false;
    }
    if (line >= 0) {   // (the shop tour) straight to the shop's or the trainer's line, as `dialogue <n> <line>`
        if (line >= dialougemode_pointer->borg13_dat->CmdCount) {
            Port_Log("tools: %s: it has %u lines, not %d", what, dialougemode_pointer->borg13_dat->CmdCount, line);
            return false;
        }
        sDialogueLine = line;
        sDialogueWait = 0;
        sDialogueAt = v->header.type == VOXEL_MonsterParty;   // (a talking NPC: a map talk)
    }
    Port_Log("tools: %s started", what);
    return true;
}

// T8 the game's cheats
namespace {
struct CheatEntry {
    const char* name;
    u8 (*run)();   // NULL: done here
};
const CheatEntry kCheats[] = {
    {"balloon", Cheats::_balloon}, {"bigw", Cheats::_Bigw},         {"flea", Cheats::_Flea},
    {"slashing", Cheats::_slashing}, {"darkside", Cheats::_darkside}, {"crawdaddy", Cheats::_crawdaddy},
    {"fatboy", Cheats::_fatboy},   {"tweety", Cheats::_tweety},     {"version", NULL},
    {"exp", NULL},                 {"gold", NULL},
};
const int kCheatCount = (int)(sizeof(kCheats) / sizeof(kCheats[0]));
} // namespace

int Port_ToolsCheatCount() {
    return kCheatCount;
}
const char* Port_ToolsCheatName(int i) {
    return i >= 0 && i < kCheatCount ? kCheats[i].name : "";
}
bool Port_ToolsCheat(const char* name, int amount) {
    if (!Port_GameBooted() || !name) return false;
    for (int i = 0; i < kCheatCount; i++) {
        if (strcmp(kCheats[i].name, name) != 0) continue;
        bool ok = true;
        if (kCheats[i].run) ok = kCheats[i].run() != 0;
        else if (strcmp(name, "version") == 0) {
            version_flag = !version_flag;   // the position display (App.cpp), without the version box
        } else if (strcmp(name, "exp") == 0) {   // as "!cheater", repeatable, without its pause menu numbers
            if (!PARTY) return false;
            int n = amount > 0 ? amount : 500000;
            for (u8 m = 0; m < PARTY->PartySize; m++)
                if (PARTY->Members[m]) Entity::AddExp(PARTY->Members[m], n);
        } else if (strcmp(name, "gold") == 0) {   // as "!bingo", repeatable
            if (!PARTY) return false;
            PARTY->Gold += amount > 0 ? (u32)amount : 100000u;
        }
        Port_Log("tools: cheat %s%s: %s", name, amount > 0 ? " (amount given)" : "", ok ? "done" : "refused");
        return ok;
    }
    Port_Log("tools: cheat %s: unknown", name);
    return false;
}

// T9 god mode
namespace {
bool sGod = false;
}
void Port_ToolsSetGod(bool on) {
    if (on == sGod) return;
    sGod = on;
    Port_Log("tools: god %s", on ? "on" : "off");
}
bool Port_ToolsGod() {
    return sGod;
}

// The cell tour's switch: no random battles (script only)
namespace {
bool sNoBattles = false;
}
void Port_ToolsSetNoBattles(bool off) {
    if (off == sNoBattles) return;
    sNoBattles = off;
    Port_Log("tools: random battles %s", off ? "off" : "on");
}
bool Port_ToolsNoBattles() {
    return sNoBattles;
}
bool Port_ToolsGodProtects(const void* charSheet) {
    if (!sGod || !charSheet || !Port_GameBooted() || !PARTY) return false;
    for (int m = 0; m < MAXPARTY; m++)   // (not Party::HasEntity: it answers true for anyone)
        if (PARTY->Members[m] == charSheet) return true;
    return false;
}

// T10 time and weather
namespace {
const char* kWeatherNames[] = {"clear", "fog", "rain", "snow"};
}
bool Port_ToolsSetTime(int hour, int minute) {
    if (!Port_GameBooted() || !TerrainPointer || hour < 0 || hour > 23 || minute < 0 || minute > 59) return false;
    Calendar cal;
    World::GetCalendarDate(TerrainPointer, &cal);
    cal.hour = (u8)hour;
    cal.minute = (u8)minute;
    cal.second = 0;
    World::SetTimeFromCalendar(TerrainPointer, &cal);
    Port_Log("tools: time set to %02d:%02d (part of day %d)", hour, minute, TerrainPointer->partOfDay);
    return true;
}
bool Port_ToolsSetWeather(int kind, float scale) {
    if (!Port_GameBooted() || !TerrainPointer || kind < 0 || kind > 3) return false;
    WeatherTemp w;
    memset(&w, 0, sizeof(w));
    TerrainStruct* ter = TerrainPointer;
    switch (kind) {   // as World::SetWeather rolls them
        case 0: ter->windByte = WIND_CLEAR; w.precip = PRECIP_CLEAR; break;
        case 1: ter->windByte = WIND_FOG; w.precip = PRECIP_CLEAR; w.FogFloat = scale >= 0.0f ? scale : 0.5f; break;
        case 2:
        case 3:
            ter->windByte = WIND_STORM;
            w.precip = kind == 2 ? PRECIP_RAIN : PRECIP_SNOW;
            w.PrecipScale = scale >= 0.0f ? scale : sTerrainPrecipScale[ter->terrain];
            w.FogFloat = 0.2f;
            if (kind == 2) w.ThunderFloat = 0.5f * w.PrecipScale;
            break;
    }
    World::SetWithWeatherTemp(ter, &w);
    World::terrainStruct_floats(ter);
    Port_Log("tools: weather %s (precip %.2f fog %.2f)", kWeatherNames[kind], w.PrecipScale, w.FogFloat);
    return true;
}
const char* Port_ToolsWeatherName(int kind) {
    return kind >= 0 && kind < 4 ? kWeatherNames[kind] : "?";
}
bool Port_ToolsWorldStatus(int* hour, int* minute, int* weatherKind) {
    if (!Port_GameBooted() || !TerrainPointer) return false;
    TerrainStruct* ter = TerrainPointer;
    if (hour) *hour = World::GetHour(ter);
    if (minute) *minute = World::GetMinute(ter);
    if (weatherKind)
        *weatherKind = ter->rainByte == PRECIP_RAIN ? 2 : ter->rainByte == PRECIP_SNOW ? 3 : ter->windByte == WIND_FOG ? 1 : 0;
    return true;
}

// T11 noclip
namespace {
bool sNoclip = false;
}
void Port_ToolsSetNoclip(bool on) {
    if (on == sNoclip) return;
    sNoclip = on;
    Port_Log("tools: noclip %s", on ? "on" : "off");
}
bool Port_ToolsNoclip() {
    return sNoclip;
}

// K11a (B23) place / where
void Port_ToolsPlace(float x, float y, float z) {
    if (!gPlayer || gGlobals.appstate != 1 || gGlobals.gameStateA != GameStateA_1) {
        Port_Log("tools: place: only while walking on a map");
        return;
    }
    if (int popup = Port_ToolsTrekPopup(); popup > 0) {   // U20
        Port_Log("tools: place: the game is paused by %s", Port_ToolsTrekPopupName(popup));
        return;
    }
    gPlayer->collision.pos.x = x;
    gPlayer->collision.pos.y = y;
    gPlayer->collision.pos.z = z;
    gPlayer->collision.vel.x = gPlayer->collision.vel.y = gPlayer->collision.vel.z = 0.0f;
    Port_Log("tools: placed at (%.1f, %.1f, %.1f) of map %d cell (%d, %d)", x, y, z, gGlobals.gameVars.mapDatA,
             gGlobals.gameVars.mapShort1, gGlobals.gameVars.mapShort2);
}
int Port_ToolsDialogueLine() {   // K11f: `wait-until line <n>`, `press-until line <n> A`
    if (!Port_GameBooted() || !dialougemode_pointer || !isDialougeMode()) return -1;
    u8 line = dialougemode_pointer->inst.diags[0].next;
    return line == 0xFF ? -1 : line;
}
int Port_ToolsDialogueStage() {   // B143: `expect stage <n>`
    if (!Port_GameBooted() || !dialougemode_pointer || !isDialougeMode()) return -1;
    return dialougemode_pointer->RefPointID;
}
int Port_ToolsDialogueAnswers() {   // the dialogue tour: `answers` (-1 no conversation, 0 at a line, else the node's options)
    if (!Port_GameBooted() || !dialougemode_pointer || !isDialougeMode()) return -1;
    const dialougeInstance& in = dialougemode_pointer->inst;
    int n = 0;
    for (int i = 1; i < 9; i++)
        if (in.diags[i].next != 0xFF && in.diags[i].txt) n++;
    return n;
}
int Port_ToolsDialogueHighlight() {   // (M20: the recorder reads the answer the player is on)
    if (Port_ToolsDialogueAnswers() <= 0 || !gGlobals.scene.diaClass || !gGlobals.scene.diaClass->menu || !gGlobals.scene.diaClass->menuShown) return -1;
    WidgetScrollMenu* sm = ((DiaMenuSub*)gGlobals.scene.diaClass->menu->substruct)->scrollMenu;
    WSMSub* ms = sm ? (WSMSub*)sm->substruct : nullptr;
    return ms && ms->numChoices > 0 ? (int)ms->highlight : -1;
}
int Port_ToolsDialogueBox() {   // the dialogue tour: `box` (-1 no conversation, 1 once its text box is on screen, else 0)
    if (!Port_GameBooted() || !dialougemode_pointer || !isDialougeMode()) return -1;
    return gGlobals.scene.diaClass && gGlobals.scene.diaClass->menuShown ? 1 : 0;
}
bool Port_ToolsRequestAnswer(int k) {   // (-2: the last option shown)
    if ((k < 0 && k != -2) || k > 7) return false;
    if (!Port_GameBooted() || !dialougemode_pointer || !isDialougeMode()) {
        Port_Log("tools: answer %d: no conversation", k);
        return false;
    }
    sAnswer = k;
    sAnswerStep = 0;
    sAnswerWait = 0;
    sAnswerResult = 0;
    return true;
}
int Port_ToolsAnswerState() {
    return sAnswer != -1 ? 1 : sAnswerResult;   // (-2: `answer last`, still pending)
}

// ---- (the shop and trainer tour): the conditions and the logs ----
int Port_ToolsShopLines() {
    WidgetBarter* b = ShopScreen();
    WSMSub* s = b ? ListSub(b->itemWidget) : nullptr;
    return s ? (int)s->numChoices : -1;
}
int Port_ToolsTrainerLines() {
    WidgetMenuSpells* t = TrainScreen();
    WSMSub* s = t ? ListSub(t->SpellSkills[t->selected ? 1 : 0]) : nullptr;
    return s ? (int)s->numChoices : -1;
}
// (U46b) which line the menu's buttons are on: in a shop the shop's list's line k as k, the pack's as 100 + k; at a
// trainer the lesson's line; -1 elsewhere
int Port_ToolsMenuPick() {
    if (WidgetBarter* b = ShopScreen()) {
        bool pack = (WidgetTrainShop*)b->description == (WidgetTrainShop*)b->partyList;
        WSMSub* s = ListSub(b->description);
        return s ? (pack ? 100 : 0) + s->highlight : -1;
    }
    if (WidgetMenuSpells* t = TrainScreen()) {
        WSMSub* s = ListSub(t->SpellSkills[t->selected]);
        return s ? s->highlight : -1;
    }
    if (WidgetDollMenu* d = PartyPage()) {   // (U46c) the party page: the shown list's line
        WSMSub* s = d->lists ? ListSub(d->lists->menus[d->lists->menuIndex]) : nullptr;
        return s ? s->highlight : -1;
    }
    return -1;
}
// (U46c) the party page: the list shown (0 the first), the chosen member, the member's weapon (0: none); -1 elsewhere
int Port_ToolsMenuList() {
    WidgetDollMenu* d = PartyPage();
    return d && d->lists ? d->lists->menuIndex : -1;
}
// (U46d) the calendar page's choice: CAMP 0, HUNT 1, JOURNAL 2; -1 no pause menu
int Port_ToolsCalendarChoice() {
    if (!Port_GameBooted() || !gGlobals.pause.BigAssMenu) return -1;
    pause_Substruct* p = PauseSub;
    WCSub* sub = p && p->calendar ? (WCSub*)p->calendar->substruct : nullptr;
    if (!sub) return -1;
    return sub->selected == sub->campLabel ? 0 : sub->selected == sub->journalLabel ? 2 : 1;
}
int Port_ToolsMember() {   // (U97: a shop's too)
    if (Port_GameBooted() && gGlobals.pause.BigAssMenu && gGlobals.pause.pauseMenuState == PauseMenuState_Barter)
        return gPartyPicker;
    return PartyPage() ? gPartyPicker : -1;
}
int Port_ToolsSkillSection() {   // (U102) the member's skill list's section (party page or a trainer's); -1 without tabs
    if (!Port_GameBooted() || !gGlobals.pause.BigAssMenu || !gGlobals.pause.BigAssMenu->substruct) return -1;
    WidgetDollMenu* d = PauseSub->dollmenu;
    return d && d->lists && d->lists->skillMenu && d->lists->skillMenu->portTabs[0] ? d->lists->skillMenu->portSection : -1;
}
int Port_ToolsInvSection() {   // (U98d) the party page's inventory section shown; -1 without tabs or not there
    WidgetDollMenu* d = PartyPage();
    return d && d->lists && d->lists->invMenu && d->lists->invMenu->portTabs[0] ? d->lists->invMenu->portSection : -1;
}
int Port_ToolsShopSection() {   // (U100) a shop's section shown; -1 without tabs or not in a shop
    if (!Port_GameBooted() || !gGlobals.pause.BigAssMenu || gGlobals.pause.pauseMenuState != PauseMenuState_Barter) return -1;
    WidgetDollMenu* d = PauseSub->dollmenu;
    WidgetBarter* b = d ? d->barter_widget : nullptr;
    return b && b->itemWidget && b->itemWidget->portTabs[0] ? b->itemWidget->portSection : -1;
}
int Port_ToolsSellSection() {   // (U101) a shop's party list's tab (members, then the pack); -1 without tabs
    if (!Port_GameBooted() || !gGlobals.pause.BigAssMenu || gGlobals.pause.pauseMenuState != PauseMenuState_Barter) return -1;
    WidgetDollMenu* d = PauseSub->dollmenu;
    WidgetBarter* b = d ? d->barter_widget : nullptr;
    return b && b->partyList && b->partyList->portTabs[0] ? b->partyList->portSection : -1;
}
int Port_ToolsWeapon() {
    WidgetDollMenu* d = PartyPage();
    CharSheet* c = d && PARTY ? PARTY->Members[gPartyPicker] : nullptr;
    return c ? (c->weapons ? c->weapons->base.id : 0) : -1;
}
// (U46b) 1 when what follows the highlight shows the highlighted line (the shop's value line, a lesson's costs and
// the member's matching entry), worked out again here and compared; 0 when stale; -1 not in a shop or at a trainer
int Port_ToolsMenuFresh() {
    if (WidgetBarter* b = ShopScreen()) {
        std::string gold = TextOf(b->goldText), note = TextOf(b->portNote);
        b->UpdateGoldText();
        return gold == TextOf(b->goldText) && note == TextOf(b->portNote) ? 1 : 0;
    }
    if (WidgetMenuSpells* t = TrainScreen()) {
        std::string exp = TextOf(t->expCost), gold = TextOf(t->goldCost);
        WidgetTrainShop* own = t->lists ? t->lists->menus[t->lists->menuIndex] : nullptr;
        WSMSub* os = ListSub(own);
        int ownBefore = os ? os->highlight : -1;
        t->GetPrices();
        t->SetHighlight();
        return exp == TextOf(t->expCost) && gold == TextOf(t->goldCost) && ownBefore == (os ? os->highlight : -1) ? 1 : 0;
    }
    return -1;
}
void Port_ToolsShopLog() {
    WidgetBarter* b = ShopScreen();
    if (!b) { Port_Log("tools: shop-log: not in a shop"); return; }
    WSMSub* s0 = ListSub(b->itemWidget);
    WSMSub* s1 = ListSub(b->partyList);
    int n0 = s0 ? s0->numChoices : 0, n1 = s1 ? s1->numChoices : 0;
    Port_Log("tools: shop: keeper %04X barter %.4f gold %u; %d line(s) sold, %d in the pack; %s list shown; note \"%s\"", (unsigned)gGlobals.playerCharStruct.current_shopkeep,
             (double)gBarterFloat, PARTY ? PARTY->Gold : 0u, n0, n1, (WidgetTrainShop*)b->description == (WidgetTrainShop*)b->itemWidget ? "the shop's" : "the pack's",
             TextOf(b->portNote));   // (the PRICE DETAILS line: "Merchant -20 percent", "Too tired to haggle")
    for (int i = 0; i < n0; i++) ShopRowLog("shop", b->itemWidget, i, false);
    for (int i = 0; i < n1 && i < 12; i++) ShopRowLog("pack", b->partyList, i, true);
}
void Port_ToolsTrainerLog() {
    WidgetMenuSpells* t = TrainScreen();
    if (!t) { Port_Log("tools: trainer-log: not at a trainer"); return; }
    Port_Log("tools: trainer: keeper %04X member %d gold %u XP %u; %s list shown", (unsigned)gGlobals.playerCharStruct.current_shopkeep, (int)t->partyPicker,
             PARTY ? PARTY->Gold : 0u, TrainerExp(), t->selected ? "the skills" : "the spells");
    Port_Log("tools: trainer: cost line \"%s\"", TextOf(t->expCost));   // (U113: the reason when it can't be bought)
    DollMenuLists* lists = t->lists;
    for (int li = 0; li < 2; li++) {
        WidgetTrainShop* l = t->SpellSkills[li];
        // (U113) the member's own list of that kind: why they can't buy a line
        WidgetTrainShop* own = lists ? (li == 1 ? (WidgetTrainShop*)lists->skillMenu : (WidgetTrainShop*)lists->spellMenu) : nullptr;
        WSMSub* s = ListSub(l);
        for (int i = 0; s && i < s->numChoices; i++) {
            BaseWidget* e = s->items[i];
            if (li == 1) {
                WidgetSkillInfo* si = (WidgetSkillInfo*)e;
                const char* why = own && e->AFunc() ? own->PortWhyNot(e->varU16, e->AFunc()->varU16) : nullptr;
                Port_Log("tools: trainer: skill line %d id %04X \"%s\" teacher level %d; exp price %d gold price %d%s%s", i, e->varU16, TextOf(si->skillText),
                         si->skillVal ? (int)si->skillVal->varU16 : -1, (int)l->GetExpPrice(e->varU16), (int)l->GetGoldPrice(e->varU16),
                         why ? "; can't: " : "", why ? why : "");
            } else {
                WidgetSpellEntry* se = (WidgetSpellEntry*)e;
                const char* why = own && e->AFunc() ? own->PortWhyNot(e->varU16, e->AFunc()->varU16) : nullptr;
                Port_Log("tools: trainer: spell line %d id %04X \"%s\" rank %d; exp price %d gold price %d%s%s", i, e->varU16, se->spell ? se->spell->base.name : "?",
                         se->spell ? (int)se->spell->level : -1, (int)l->GetExpPrice(e->varU16), (int)l->GetGoldPrice(e->varU16),
                         why ? "; can't: " : "", why ? why : "");
            }
        }
    }
}
bool Port_ToolsRequestMenuJob(int kind, int line) {
    if (kind < 1 || kind > 4 || (line < 0 && kind != 2)) return false;
    if (kind <= 2 ? !ShopScreen() : !TrainScreen()) {
        Port_Log("tools: %s %d: %s", kind == 1 ? "buy" : kind == 2 ? "sell" : kind == 3 ? "train spells" : "train skills", line, kind <= 2 ? "not in a shop" : "not at a trainer");
        return false;
    }
    sJob = kind;
    sJobLine = line;
    sJobStage = 0;
    sJobWait = 0;
    sJobSteps = 0;
    sJobAux = 0;
    sJobResult = 0;
    sJobNote[0] = 0;
    return true;
}
int Port_ToolsMenuJobState() {
    return sJob ? 1 : sJobResult;
}
static void LogNpcs();
static void LogDialogue() {   // K11f: the conversation's line and the answers offered (the battle tour: also with no player)
    if (dialougemode_pointer && isDialougeMode()) {
        const dialougeInstance& in = dialougemode_pointer->inst;
        std::string ans;
        for (int i = 1; i < 9; i++)
            if (in.diags[i].next != 0xFF && in.diags[i].txt) {
                char one[16];
                snprintf(one, sizeof one, " %u", in.diags[i].next);
                ans += one;
            }
        Port_Log("tools: where: dialogue %u, line %u, answers:%s", dialougemode_pointer->borg13_dat ? dialougemode_pointer->borg13_dat->ID : 0,
                 in.diags[0].next, ans.empty() ? " none" : ans.c_str());
    }
}
// (the battle tour) In a battle, `where` lists the battlefield and each fighter's square on the grid: off the grid or
// sharing cells with another fighter is a bad spawn.
static void LogFighters() {
    CombatSubstructA* g = &gCombatP->substruct;
    CombatEntity* cur = gCombatP->current_Ent;
    Port_Log("tools: where: battle on battlefield %u, grid %u x %u, combat state %u, %u fighters (party %u of %u, "
             "enemies %u of %u), turn of %s", gGlobals.encounterDat.battlefield, g->sizeX, g->sizeY, gGlobals.combatBytes[0],
             gCombatP->EntCount, gCombatP->partyAlive, gCombatP->partyCount, gCombatP->EnemiesAlive, gCombatP->enemyCount,
             cur && cur->charSheetP ? cur->charSheetP->name : "nobody");
    if (MAPCENTER.mapPointer) {
        const Borg9Data& m = MAPCENTER.mapPointer->dat;
        Port_Log("tools: where: the battlefield's map: origin (%.1f, %.1f, %.1f), %u x %u sections of %.2f x %.2f", m.floatsA.x,
                 m.floatsA.y, m.floatsA.z, m.shortA, m.shortB, m.floatsB.x, m.floatsB.y);
    }
    int bad = 0;
    for (u32 i = 0; i < gCombatP->EntCount && i < 18; i++) {
        CombatEntity* e = gCombatP->combatEnts[i];
        if (!e || !e->charSheetP) continue;
        int x = e->GetCoordXU8(), y = e->GetCoordYU8(), size = e->size;
        bool off = SquareOutsideField(g, (s8)x, (s8)y, (u8)size);
        std::string shares;
        for (u32 k = 0; k < gCombatP->EntCount && k < 18; k++) {
            CombatEntity* o = gCombatP->combatEnts[k];
            if (k == i || !o || !o->charSheetP || Entity::isDead(o->charSheetP) || Entity::isDead(e->charSheetP)) continue;
            int ox = o->GetCoordXU8(), oy = o->GetCoordYU8(), os = o->size;
            if (x < ox + os && ox < x + size && y < oy + os && oy < y + size) shares += std::string(shares.empty() ? "" : ", ") + o->charSheetP->name;
        }
        if (off || !shares.empty()) bad++;
        playerData* actor = e->index < 14 ? gGlobals.combatActors[e->index] : nullptr;
        Port_Log("tools: where: fighter %u %s (%s%s, HP %d of %d): cell (%d, %d) size %d, body at (%.1f, %.1f) radius %.2f, height %.1f, animation %d (last %d, started %d%s), ground %d, %s%s%s", i,
                 e->charSheetP->name, e->Flag4() ? "enemy" : "party", Entity::isDead(e->charSheetP) ? ", down" : "",
                 (int)Entity::getHPCurrent(e->charSheetP), (int)Entity::getHPMax(e->charSheetP), x, y, size,
                 actor ? actor->collision.pos.x : -1.0f, actor ? actor->collision.pos.z : -1.0f, actor ? actor->scaleRad : 0.0f,
                 actor ? actor->collision.pos.y : -999.0f, actor ? actor->ani_type : -1, actor ? actor->lastAniType : -1,
                 actor ? actor->startAniType : -1, actor && actor->petrified ? ", held" : "",
                 off ? -1 : (g->cells[x][y] & 0x7F), off ? "OFF THE GRID" : "on the grid", shares.empty() ? "" : ", SHARES CELLS WITH ",
                 shares.c_str());
    }
    Port_Log("tools: where: spawns %s (%d bad)", bad ? "BAD" : "ok", bad);
}
void Port_ToolsWhere(const char* why) {
    bool battle = Port_GameBooted() && gGlobals.gameStateA == GameStateA_Combat && gCombatP;
    if (battle) LogFighters();
    if (!gPlayer) {
        if (battle) return;   // (no walking player in a battle: the fighters above say it all)
        LogDialogue();
        Port_Log("tools: where (%s): no player", why ? why : "");
        return;
    }
    int cx = gGlobals.gameVars.mapShort1, cy = gGlobals.gameVars.mapShort2;
    auto has = [](int x, int y) { return x >= 0 && y >= 0 && x < 22 && y < 30 && Port_ToolsCellExists(x, y); };
    Port_Log("tools: where (%s): map %d cell (%d, %d) of %.0f x %.0f, at (%.1f, %.1f, %.1f), velocity (%.3f, %.3f, %.3f), "
             "game state %d, heap %u; cells beside: x-1 %s, x+1 %s, y-1 %s, y+1 %s",
             why ? why : "", gGlobals.gameVars.mapDatA, cx, cy, gGlobals.gameVars.mapCellSize.x, gGlobals.gameVars.mapCellSize.y,
             gPlayer->collision.pos.x, gPlayer->collision.pos.y, gPlayer->collision.pos.z, gPlayer->collision.vel.x,
             gPlayer->collision.vel.y, gPlayer->collision.vel.z, gGlobals.gameStateA, get_memUsed(), has(cx - 1, cy) ? "yes" : "NO",
             has(cx + 1, cy) ? "yes" : "NO", has(cx, cy - 1) ? "yes" : "NO", has(cx, cy + 1) ? "yes" : "NO");
    if (int popup = Port_ToolsTrekPopup(); popup > 0)   // (the story tour: why the stick does nothing)
        Port_Log("tools: where: the game is paused by %s", Port_ToolsTrekPopupName(popup));
    vec3f whole;
    playerData* p = gPlayer;
    GetActorPosOnWholeMap(&p, &whole);
    Port_Log("tools: where: on the whole map (walk-to) at (%.1f, %.1f)", whole.x, whole.z);   // K11f
    LogNpcs();
    LogDialogue();

}
// K11f (B25): the talking NPCs (monster-party objects with a dialogue) of the player's cell, through the game's own
// show check (some_monster_check). -1: none with that character here.
static int sForcedRoll = 0;   // N5 `roll`
void Port_ToolsForceRoll(int value) {
    sForcedRoll = value < 0 ? 0 : value;
    if (sForcedRoll) Port_Log("tools: every die shows %d", sForcedRoll);
    else Port_Log("tools: dice roll again");
}
int Port_ToolsForcedRoll() { return sForcedRoll; }
// N5 `expect text <words>`: the battle text box's current text
const char* Port_ToolsCombatText() {
    if (!Port_GameBooted() || gGlobals.gameStateA != GameStateA_Combat || !gWidgetCombatTextboxP || !gWidgetCombatTextboxP->textW) return "";
    const char* t = Utilities::GetWidgetText(gWidgetCombatTextboxP->textW);
    return t ? Port_BattleTextReadable(t) : "";   // (U43: BATTLE TEXT's no-break spaces read as spaces)
}
// The test audit (B62) `expect popup-text <words>`: the walking message popup's text (gGlobals.playerCharStruct.
// text_window, which its A / B button clears when it closes)
const char* Port_ToolsPopupText() {
    if (!Port_GameBooted() || !gGlobals.playerCharStruct.text_window) return "";
    const char* t = PopupText(gGlobals.playerCharStruct.text_window);
    return t ? t : "";
}
int Port_ToolsNpc(int entity) {
    Borg9Data* map = gGlobals.gameVars.borg9DatPointer;
    if (!map || !map->voxelObjs) return -1;
    int found = -1;
    for (u16 i = 0; i < map->voxelObjCount; i++) {
        voxelObject* v = &map->voxelObjs[i];
        if (v->header.type != VOXEL_MonsterParty || !v->monster.borg_13 || v->monster.entityID != entity) continue;
        if (some_monster_check(v, map)) return 1;
        found = 0;
    }
    return found;
}
// K11j `talk <entity>`: start the conversation with the cell's shown talking NPC of that character as the A button does
// next to it (monsterpary_func through run_voxelFuncs0), from wherever the player stands (some stand behind counters a
// scripted walk can't get round). Only while walking, not in a conversation.
bool Port_ToolsTalk(int entity) {
    Borg9Data* map = gGlobals.gameVars.borg9DatPointer;
    if (!Port_GameBooted() || !gPlayer || !map || !map->voxelObjs || gGlobals.gameStateA != GameStateA_1 || isDialougeMode()) {
        Port_Log("tools: talk %04X: only while walking", entity);
        return false;
    }
    if (int popup = Port_ToolsTrekPopup(); popup > 0) {   // (a player can't talk with a popup open)
        Port_Log("tools: talk %04X: the game is paused by %s", entity, Port_ToolsTrekPopupName(popup));
        return false;
    }
    WanderManager* wm = &gGlobals.wander;
    for (u16 i = 0; i < map->voxelObjCount; i++) {
        voxelObject* v = &map->voxelObjs[i];
        if (v->header.type != VOXEL_MonsterParty || !v->monster.borg_13 || v->monster.entityID != entity) continue;
        if (!some_monster_check(v, map)) continue;
        bool standing = false;
        for (s16 k = 0; wm->wanderSubstructs && k < wm->wanderersmax; k++)
            if (wm->wanderSubstructs[k].isActive && wm->wanderSubstructs[k].VoxelIndex == i &&
                &wm->wanderSubstructs[k] == &wm->wanderSubstructs[v->monster.wandererIndex] &&
                (u32)wm->wanderSubstructs[k].MapTally == MAPCENTER.MapTally && wm->wanderSubstructs[k].playerDat)   // (the dialogue tour: the slot can be another cell's, or without its actor yet: the talk crashed)
                standing = true;
        if (!standing) continue;
        Port_Log("tools: talk %04X: object %u, dialogue %u", entity, i, v->monster.borg_13);
        run_voxelFuncs0(v, i, 0);
        return true;
    }
    Port_Log("tools: talk %04X: no such NPC standing here", entity);
    return false;
}
// K11k `use <object>`: use map object number <object> of the player's cell as the A button does next to it (a chest
// opens, a door is tried), from wherever the player stands. Only while walking, not in a conversation.
bool Port_ToolsUse(int object) {
    Borg9Data* map = gGlobals.gameVars.borg9DatPointer;
    if (!Port_GameBooted() || !gPlayer || !map || !map->voxelObjs || gGlobals.gameStateA != GameStateA_1 || isDialougeMode()) {
        Port_Log("tools: use %d: only while walking", object);
        return false;
    }
    if (int popup = Port_ToolsTrekPopup(); popup > 0) {
        Port_Log("tools: use %d: the game is paused by %s", object, Port_ToolsTrekPopupName(popup));
        return false;
    }
    if (object < 0 || object >= map->voxelObjCount) {
        Port_Log("tools: use %d: the cell has %u objects", object, map->voxelObjCount);
        return false;
    }
    voxelObject* v = &map->voxelObjs[object];
    if (!(v->header.Bitfeild & VOXEL_Active)) {   // (E05: gone, or not shown here: A beside it finds nothing)
        Port_Log("tools: use %d: not active (gone or hidden): nothing to use", object);
        return true;
    }
    if (v->header.type == VOXEL_Container)
        Port_Log("tools: use %d: a container at (%.1f, %.1f), opened flag %u (%s), blown-up flag %u (%s), trap %u armed %u, lock %u", object, v->header.pos.x,
                 v->header.pos.z, v->container.openFlag, getEventFlag(v->container.openFlag) ? "on" : "off", v->container.explodeFlag,
                 getEventFlag(v->container.explodeFlag) ? "on" : "off", v->container.trap_lv, v->container.trapArmed, v->container.LockLV);
    else Port_Log("tools: use %d: kind %u at (%.1f, %.1f)", object, v->header.type, v->header.pos.x, v->header.pos.z);
    run_voxelFuncs0(v, (u16)object, 0);
    return true;
}
static void LogNpcs() {
    Borg9Data* map = gGlobals.gameVars.borg9DatPointer;
    if (!map || !map->voxelObjs) return;
    std::string list;
    for (u16 i = 0; i < map->voxelObjCount; i++) {
        voxelObject* v = &map->voxelObjs[i];
        if (v->header.type != VOXEL_MonsterParty || !v->monster.borg_13) continue;
        char one[80];
        snprintf(one, sizeof one, " %04X (dialogue %u) %s", v->monster.entityID, v->monster.borg_13, some_monster_check(v, map) ? "shown" : "hidden");
        list += one;
    }
    if (!list.empty()) Port_Log("tools: where: talking NPCs here:%s", list.c_str());
    std::string parties;   // (the battle tour) the cell's battle parties: shown by the game's check, standing on the map
    for (u16 i = 0; i < map->voxelObjCount; i++) {
        voxelObject* v = &map->voxelObjs[i];
        if (v->header.type != VOXEL_MonsterParty || v->monster.borg_13) continue;
        bool shown = some_monster_check(v, map);
        WanderManager* pm = &gGlobals.wander;
        bool standing = pm->wanderSubstructs && v->monster.wandererIndex < pm->wanderersmax &&
                        pm->wanderSubstructs[v->monster.wandererIndex].isActive && pm->wanderSubstructs[v->monster.wandererIndex].VoxelIndex == i &&
                        (u32)pm->wanderSubstructs[v->monster.wandererIndex].MapTally == MAPCENTER.MapTally;   // (the slot can be another cell's)
        char one[64];
        snprintf(one, sizeof one, " %u %s%s", i, shown ? "shown" : "hidden", standing ? "+standing" : "");
        parties += one;
    }
    if (!parties.empty()) Port_Log("tools: where: battle parties here:%s", parties.c_str());
    std::string walkers;   // the NPCs standing on the map now (the wanderers), by map object
    WanderManager* wm = &gGlobals.wander;
    for (s16 i = 0; wm->wanderSubstructs && i < wm->wanderersmax; i++) {
        Wanderer* w = &wm->wanderSubstructs[i];
        if (!w->isActive || !w->playerDat) continue;
        char one[80];
        snprintf(one, sizeof one, " object %u at (%.1f, %.1f)", w->VoxelIndex, w->playerDat->collision.pos.x, w->playerDat->collision.pos.z);
        walkers += one;
    }
    Port_Log("tools: where: NPCs on the map:%s", walkers.empty() ? " none" : walkers.c_str());
    {   // (the battle tour) the actor pool: the count it keeps against the actors really in use
        PlayerHandler* h = &PHANDLE;
        int live = 0;
        for (s16 i = 0; h->combatActors && i < h->max_player; i++) if (h->combatActors[i].state) live++;
        Port_Log("tools: where: actors: %d counted in use, %d live, of %d%s", h->playerCount, live, h->max_player,
                 h->playerCount != live ? " (THE COUNT IS OFF)" : "");
    }
}
bool Port_ToolsStanding() {
    // (not falling; the contact flag flickers on slopes while walking)
    return gPlayer && gPlayer->collision.vel.y > -0.05f && gPlayer->collision.vel.y < 0.05f && gPlayer->collision.pos.y > -50.0f;
}

