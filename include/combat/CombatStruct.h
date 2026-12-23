// CombatStruct, the state of the whole battle (fighters, turns, encounter), and the combat main loop.
// Code: src/combat/GameCombat.cpp, src/combat/Encounter.cpp, src/combat/Sound.cpp, src/combat/BossFlag.cpp

#pragma once

#include "gameclasses/GenericInventory.h"
#include "ui/widgets/WidgetMenu.h"
#include "combat/substructA.h"
#include "combat/control.h"
#include "combat/encounterDat.h"
#include "combat/CombatGui.h"
#include "combat/turn.h"
#include "data/chestdb.h"


struct CombatStruct { /* combat structure. needs more study */
    u8 partOfDay;
    u8 EntCount; //all entities at start of battle
    u8 EntsAlive; //all living entities
    u8 partyCount; //all party members
    u8 partyAlive; //remaining party members
    u8 enemyCount; //enemies
    u8 EnemiesAlive; //remaining enemies
    u8 enemy_index;
    u32 firstKill; //set with battle's first deayj
    s32 leaderDead; //leader has been killed
    u8 leaderIndex; //index of leader's Combat Enitity
    u8 leaderMorale; //morale of leader
    u8 flask_byte; // byte when using flask
    u8 TroubadorLV; //troubadour-modified value
    u8 some_index;
    vec2f SpellMarkerPos; //XZ coords for spell cursor
    u32 gold_pool; //gold earned
    u32 EXP_pool; //experience earned
    EncounterDat *encounter_dat;
    CombatEntity *current_Ent; //entity currently taking turn.
    CombatTurn_s turn;
    CombatSubstructA substruct;  //used for AI calculation
    CombatSubstructB substruct2[2];//used for AI calculation
    GenericInventory *loot_pool; //items earned
    WidgetMenu* SenseAuraWidget; //displays "Sense Arua" data
    s32 waitTimer;
    char** textArray; //loaded romstring refernced in macros. use COMBATSTRING_* enums
    char textboxes[3][256]; //buffers for combat text
    u32 TextboxFlag;
    u32 TurnCount;
    u32 AniTimer;
    CombatEntity *combatEnts[18]; //the fighters: the party first, then the enemies
    vec2f entity_XY;
    u8 aiPath[142][2]; // the cells of the path an AI fighter walks (pathPos to pathEnd in its CombatAIInfo): as many as the grid's diagonal
    s32 reinforcmentsWillFlee;
    u32 hasFleeRefpoints;
    u8 potionPos[4];
    u32 renderTicker;
};

extern CombatStruct* gCombatP;

// gGlobals from combatBytes on. The original code often reaches these fields
// through a pointer to gGlobals.combatBytes kept in a register, as if they
// were one struct inside gGlobals; this struct lets our code do the same.
// (Only the fields used so far.)
struct CombatBlock {
    u8 combatBytes[4];
    EncounterDat encounterDat;
    playerData* combatActors[14];
    vec3f combatCursorPos; // where a thrown flask lands (gGlobals.combatCursorPos)
    u8 ShadowIndex;
    u8 AlaronIndex;
    u8 GoblinHitTally;
    u32 expGained;
    u32 combatByteMirror;  // 0x80
};
#define COMBAT_BLOCK ((CombatBlock*)gGlobals.combatBytes)
extern char** encounterType_labels;
extern char** walking_labels;
extern char* sFilenameCombatEngine;
extern char** element_labels;
extern u32 some_combat_flag_;
extern u16 gZoneEngineFreed; // 1 after combat freed the zone engine (map), 0 once it is set up again

//refernce romstring loaded during combat
#define ComString(x) gCombatP->textArray[COMBATSTRING_##x]

//use gGlobals.text as sprintf buffer for combat string
// PORT: standard variadic macro (was GNU-style "args..." with ", ##args"; __VA_OPT__ drops the comma
// when there are no arguments, as ", ##" did)
#define CSprintf(x, ...) Gsprintf(ComString(x) __VA_OPT__(,) __VA_ARGS__)

// a very odd macro, repeated a few times
// might be part of a casting macro. float is calculated THRICE.
#define CombatInitMacro1(id,A,B)\
            if (0.0 < (gEntityDB->GetCollideRadius(id) * gEntityDB->GetScale(id))*2)\
          A = ((gEntityDB->GetCollideRadius(id) * gEntityDB->GetScale(id))*2)+0.5;\
        extern else A;

void set_boss_flag(CombatStruct* combat);

//combatengine/combat.cpp

bool EntityCannotFight(ItemID id);
void memset_combat_struct(CombatStruct *combat);
voxelObject * get_refpoint_by_name(u32 number,u32 letter,bool good);
void Combat_GetSpawnPoint(CombatStruct *combat,u8 *x,u8 *z,u8 *rand,u8 size,u8 ambush,int ally,int sameRow,u8 index);
void combatEnt_setup(CombatStruct *combat,u8 index);
u16 count_enemies(EncounterDat *dat);
u16 find_sholeh(EncounterDat *dat);
void NOOP_800658a0(u8 players,u8 enemies);
u16 recount_enemy_party(EncounterDat *enc,u16 i);
int look_for_flasks(void);
u16 Combat_CreatePartyMembers(u8 ambush);
u16 Combat_CreateAlly(ItemID id,u16 count,u8 ambush);
void look_for_boss_shadow(ItemID id);
void Combat_CreateEnemies(u16 count,u8 ambush);
void encounter_id_check(u16 encounterID);
void scoot_enemy_list(EncounterDat *enc);
void Combat_InitEncounter(CombatStruct *combat,EncounterDat *enc);
bool SkipFleeingEnemies(CombatStruct *combat);
bool Ofunc_CombatLeaderDead(CombatStruct *combat,s32 index);
bool some_combat_proximity_check(CombatStruct *combat,ItemID id,float x,float y);
bool FindRefpointPlace(CombatStruct *combat,u32 number,u16 id,u8 size,float *coordA,float *CoordB,u32 enemy);
void Combat_FindStartPlace(CombatStruct *combat,u8 *outX,u8 *outY,u8 *rand,u8 size,u8 ambush,u32 ally,u32 sameRow,u8 index,ItemID id);
void UpdateEnemyParty(CombatStruct *combat);
void get_gear_drop(CombatStruct *combat,EntityRAM *ent,Loot_RAM *loot);
void get_exp_mod(CombatStruct *combat,Loot_RAM *loot,u32 slot);
void calc_loot(CombatStruct *combat,u8 table,EntityRAM *ent);
void add_globalLoot(CombatStruct *combat,ItemID id);
void calc_combat_loot(CombatStruct *combat);
void Combat_FreeFighters(CombatStruct *combat);
void Combat_SetupTargetLists(CombatStruct *combat);
void copy_string_to_combat_textbox(CombatStruct *combat,char *txt,u32 flag);
void print_combat_textbox(CombatStruct *combat,char *text,u32 flag);
char * copy_to_combat_textbox_2(CombatStruct *combat,char *text,u32 flag);
void passto_combat_widget_print_func(CombatStruct *combat);
void copy_to_textbox_1(CombatStruct *combat);
void ShowTextLine3(CombatStruct *combat);
void check_battlefeild_fleeing_refpoints(CombatStruct *combat);
bool renderTicker_GreaterThan3(CombatStruct *combat);

//src/gamecombat.cpp aka combat/gameCombat.cpp

void Combat_SetHideMarkers(u32 hide);
void Set_keelover_aniType(playerData *actor);
void Print_damage_healing(playerData *PDAT,u16 DMG,u16 Healing,u8 isdead,CharSheet *sheet); // u16/u8: callers pass them unextended
Gfx * DrawThrownWeapon(Gfx *g);
Gfx * DrawSpellTargetMarker(Gfx *g,u16 delta,CharSheet *caster);
Gfx * Combat_Render(Gfx *gfx,s16 delta);
u8 CombatStateFunc_0(Gfx **GG,u16 delta);
bool WaitForActorAnimation(Gfx **GG,u16 delta);
u8 CombatStateFunc_2(Gfx **GG,u16 delta);
void func_keel_over_after_ambush(CombatEntity *target,playerData *actor);
void ThrownWeaponArrived();
u8 CombatStateFunc_3(Gfx **GG,u16 delta);
void Combat_ActorDeath(playerData *actor,u8 index,CombatEntity *fighter);
void FinishAttack();
u8 CombatStateFunc_4(Gfx** GG,u16 delta);
u8 CombatStateFunc_5(Gfx **GG,u16 delta);
u8 CombatStateFunc_6(Gfx **GG,u16 delta);
u8 CombatStateFunc_7(Gfx **GG,u16 delta);
u8 CombatStateFunc_8(Gfx **GG,u16 delta);
u8 CombatStateFunc_12(Gfx **GG,u16 delta);
u8 CombatStateFunc_13(Gfx **GG,u16 delta);
u8 CombatStateFunc_14(Gfx **GG,u16 delta);
u8 CombatStateFunc_16(Gfx **GG,u16 delta);
u8 CombatStateFunc_17(Gfx **GG,u16 delta);
u8 CombatStateFunc_18(Gfx **GG,u16 delta);
u8 CombatStateFunc_19(Gfx **GG,u16 delta);
u8 CombatStateFunc_20(Gfx **GG,u16 delta);
u8 CombatStateFunc_21(Gfx **GG,u16 delta);
u8 CombatStateFunc_22(Gfx **GG,u16 delta);
u8 CombatStateFunc_23(Gfx **GG,u16 delta);
u8 CombatStateFunc_1(Gfx **GG,u16 delta);
u8 CombatStateFunc_24(Gfx **gg,u16 delta);
u8 CombatStateFunc_26(Gfx **GG,u16 delta);
void PauseCombat();
u8 CombatStateFunc_27(Gfx **GG,u16 delta);
u8 CombatStateFunc_28(Gfx **GG,u16 delta);
u8 CombatStateFunc_29(Gfx **GG,u16 delta);
u8 CombatStateFunc_30(Gfx **GG,u16 delta);   // PORT: declared for gCombatStateFuncs (defined in GameCombat.cpp)
u8 CombatStateFunc_31(Gfx **GG,u16 delta);
bool fleeing_reinforcements_func();
u8 Combat_GameState(Gfx **GG);
void combat_start_turn_();
void init_combat_struct();
void clear_combat_func();
void refersh_terrain_check_anidat_alaronMerge();
void EndTurnAfterWait();
void gamecombat_weapon_func();
void random_enemy_generator();
void clear_alaron_shadow_indices();
void alaron_shadow_merge_attempt();
void shadow_merge_cinematic();
void merge_no_horn();
void set_shadow_index(u8 index);
void set_alaron_index(u8 index);
void clear_shadow_index();
void clear_alaron_index();
u8 HasHornOfKynon(); // u8: returns Party::hasItem as it is
bool shadow_combat_func();
bool IsCEntInRange(CombatEntity *entA,CombatEntity *entB,float f);
bool IsShadowNearAnyone(CombatEntity *shadow);
bool IsNearShadow(CombatEntity *fighter);
void Combat_AlaronDown();
void Combat_InitGameOver();
void combat_byte_0x1a(playerData* actor);
void Combat_GoblinAmbushKO();

void ShadowMergeBoost(s8 shadInd);

s8 GetCombatEntityIndex(playerData *actor);
ItemID get_some_weapon_id(playerData *actor);
ItemID GetArmorItemID(playerData *actor);
ItemID GetShieldItemID(playerData *actor);
u16 GetWeaponHitSound(playerData *actor);