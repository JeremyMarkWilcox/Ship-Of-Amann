// CombatEntity, one fighter in a battle, and the combat AI that chooses its actions.
// Code: src/combat/CombatEntity.cpp, src/combat/ai/Ai.cpp, src/combat/ai/AiScores.cpp, src/combat/ai/AiInfo.cpp

#pragma once

#include "gameclasses/entity.h"
#include "engine/mathN64.h"
struct SceneData;
struct playerData;

u8 NotAspectBonus(u8 aspect);

//used by combatants
class CombatEntity {
    public:
    vec2f coord;
    vec2f coord2;
    s32 TargetIndex;
    u8 facingInd; // which of the 8 compass directions it faces (u8: the ROM reads it with lbu)
    vec2f facing;
    u8 index; //index of associated PlayerData Object
    u8 moveRange; // steps of range during turn/
    u8 numMoves;
    u8 size; // the fighter's size in grid cells (from GET_CELL_SIZE; set by Init)
    u8 AtkTypeOther;
    u8 AtkType;
    u8 itemIndex;
    u8 item;
    u8 mirrorVal; //enhanced by "mirror" spell.
    u8 damage;
    u8 Healing;
    u16 flags; //uses "COMBATENT_*" flags, or getter/setter methods.
    ElemResist resists[2];
    CharSheet *charSheetP;
    struct CombatAIInfo *aiP; //used by enemies and Sholeh
    u8 unk48[60]; //unused?
    u32 bowHand; //Bandits, ogres, Becan and Keelin are left-handed archers
    u8 wepLocator;
    u8 shieldLocator;
    u8 throwingFlag;
    void Init(CharSheet *charsheet, int unused, u8 startX, u8 startY, u8 facing, u8 size, int isAI, u8 actorIndex);
    void FreeAi();
    void GetCoordU8(u8 *x, u8 *y);
    void GetCoord2U8(u8 *x, u8 *y);
    void GetCoord(float *x, float *y);
    void GetCoord2(float *x, float *y);
    u8 GetCoordXU8();
    u8 GetCoordYU8();
    u8 GetCoord2XU8();
    u8 GetCoord2YU8();
    float GetCoordX();
    float GetCoordY();
    float GetCoord2X();
    float GetCoord2Y();
    void SetCoords(float x, float y);
    void SetCoords2(float x, float y);
    u8 Flag0();
    u8 Flag1();
    u8 Flag2();
    u8 Flag3();
    u8 Flag4();
    u8 Flag5();
    u8 Flag6();
    u8 Flag7();
    u8 Flag89();
    void SetFlag(u16 f);
    void UnsetFlag(u16 f);
    void ToggleFlag(u16 f);
    u8 UnusedMovement();
    void NOOP_80068350();
    u8 NotNearEnemy();
    void SetMovementRange();
    u8 DEXCheck();
    u8 GetProtection();
    u8 GetBlock(); // u8: the ROM masks the result
    u8 GetSheildProtection(u32 backstab); // u8: the ROM masks the sum; u32: no andi on the flag
    void Coord2IsCoord();
    void UpdateFromActor();
    void SetCardinalFacing(u32 dir);
    u8 AdjustFacing(u8 x, u8 y);
    u8 CheckFacings(float x, float y);
    u8 CheckBackstab(CombatEntity *target);
    void WalkActorToCell();
    void TurnActorToFacing();
    void FaceTarget(CombatEntity* target);
    void TeleportMovePlayer();
    void SetPlayerRotate();
    u8 GetWeaponAnimation(u8 attack);
    u16 GetAttackReach(); // u16: combat_control_case_0x12 passes it to a u16 parameter without masking
    u8 IsInMeleeRange(CombatEntity *target);
    u8 IsTargetInRange(CombatEntity *target, u8 x, u8 y, s32 mustFace); // u8 cell: the ROM masks x and y
    float Get2DProximity(CombatEntity *other);
    float DistanceTo(CombatEntity* other);
    u8 CanUsePotion(u32 potion); // (u32: hasUsablePotions passes the index unmasked)
    u8 CanUseFlask(CombatEntity *target);
    u8 CanTarget(CombatEntity *target, s32 unused); // CanBeTargeted passes its mustFace flag too (unused)
    u8 CanBeTargeted(CombatEntity *target, s32 mustFace);
    u8 GetSpellTargetCount(); // u8: the ROM masks the result
    u8 canControl(CombatEntity *target, SpellInstance *spell); // checks target (the ROM passes it in $a1)
    bool SpellEffectsTarget(CombatEntity *target, SpellInstance *spell); // bool: the ROM turns canControl's u8 into 0/1
    u8 AIShouldNotCastSpell(CombatEntity *target, SpellInstance *spell);
    u8 IsTargetNearPoint(CombatEntity *target, float range, float x, float y); // y: the ROM reads a 5th (stack) argument
    bool AIShouldCastMagic(CombatEntity *target); // bool: the ROM turns the last result into 0/1
    u8 SpellEffectsPartyInArea();
    u32 CanUseAtkType();
    void ResetForAction();
    void SwitchAtkType(u8 type);
    void FaceCell(u8 x, u8 y);
    void FaceDirection(u8 dir); // u8: the ROM masks it
    void EndTurn();
    void Escaped();
    u8 getNotAspectBonus();
    u8 IsAspectBonus();
    u8 IsFacedByTarget(CombatEntity *target, u8 x, u8 y);
    u8 isMagicElement(u8 element);
    u8 DoesElementResist(u8 element, u8 resisted);
    u8 CalcGearResist(u8 element, float *multiplier);
    u8 CanResistSpell(SpellInstance *spell, u8 element);
    u8 MagicResistChecks(SpellInstance *spell, float *multiplier);
    u32 CheckVSMagic(SpellInstance *cast); // u32: VSMagic masks the result itself
    u32 GetSTRSteps();
    void Death();
    u8 HasPetrifyEffect();
    s16 AttackCalc1(CombatEntity *target, u8 x, u8 y, s32 backstab); // u8 cell: the ROM masks x and y; backstab read as a word
    s16 SkillCheckFloat(s16 roll, s16 chance, u8 skill);
    void WeaponSkillUpChance(u8 chance, u8 weapon);
    s16 CalcAttackResist(CombatEntity* target, s16 damage, u8 element);
    u16 UseWeaponEnchantment(CombatEntity *target); // u16: the ROM returns it unextended
    u16 CalculateWeaponAttack(CombatEntity *target); // u16: the ROM masks the result
    u16 STRTheifCheck(s16 chance, s16 result, CombatEntity *target, s32 diceMulti, s32 backstab); // from the ROM
    s16 TroubadorMod(s16 value); // s16: the ROM sign-extends the result
    s16 AspectMulti(s16 value); // s16: the ROM sign-extends the result
    s16 NightCheck(s16 value, s16 stormPenalty, s16 fogPenalty, s16 nightPenalty, u16 dist);
    s16 Unk8006bfc0(s16 value, u8 x, u8 y, s16 downhill, s16 uphill);
    s16 TheifBackstabMod(s16 chance,s32 backstab,s32 factor,s16 bonus); // the ROM uses backstab and factor unmasked
    s16 CalculateAttackAccuracy(CombatEntity* target, u8 x, u8 y, s32 backstab); // u8 cell (masked); backstab read as a word
    u16 WeaponAttack(CombatEntity *target);
    u8 GetSpellError(CombatEntity *target, SpellInstance *spell, s32 quiet); // quiet unmasked in the ROM
    void PrintSpellFailCause(char *message);
    void PrintSpellCast(CombatEntity *target, SpellInstance *spell);
    void PrintSpellFail(SpellInstance *unused); // the callers pass the spell
    void PrintSpellResist(CombatEntity *target, SpellInstance *spell, const char *reason = NULL);   // PORT (N5): reason replaces the resist line
    void PrintSpellError(CombatEntity* target, s32 error, s32 quiet); // quiet unmasked in the ROM
    u8 IsControlMagic(u8 index);
    u8 isPetrify(u8 index);
    u8 IsControlSpellBlocked(CombatEntity *target, SpellInstance *spell);
    u8 ControlPetrifyCheck(CombatEntity *target, SpellInstance* spell, u8 index);
    u8 CheckForPetrify(CombatEntity *target, SpellInstance *spell, u8 index);
    u8 CheckSpellIngredient(SpellInstance *spell);
    s16 AspectMulti_check(u8 wizard); // s16: the ROM sign-extends the result
    u8 SpellIngredientCheck(SpellInstance* spell, s16 result, s16 chance);
    u8 CheckSpellWizard(CombatEntity* target, SpellInstance *spell, s32 fixedLevel); // flag unmasked in the ROM
    u8 UseSpellCharge(CombatEntity* target, SpellInstance *spell, s32 fixedLevel); // flag unmasked in the ROM
    u8 MagicCheck(SpellInstance *spell, CombatEntity *target);
    u8 VSMagic(SpellInstance *spell, CombatEntity *target, u8 *power);
    s32 Banish(CombatEntity *target, SpellInstance *spell, u8 unused); // s32: CalcSpellDamage sign-extends it; also gets the spell index
    s32 DispelMagic(CombatEntity *target, SpellInstance *spell, u8 index, u8 power);
    s32 EnchantAlly(CombatEntity *target, SpellInstance *spell, u8 index, u8 power, u8 level);
    s16 CalcSpellDamage(SpellInstance *spell, CombatEntity *target, u8 level, u8 power);
    u16 MagicDamageResistCalc(CombatEntity *target, SpellInstance *spell, s32 fixedLevel); // u16: compared with 0xFFFD unextended; flag unmasked
    s16 CalcMagicResist(CombatEntity *target, s16 damage, SpellInstance *spell); // the ROM passes the target
    void SubtractPotion();
    void HealByPotion(CombatEntity *target, u16 low, u16 high);
    u8 UsePotion(CombatEntity *target);
    s16 PotionAccuracy(CombatEntity *target, u8 x, u8 y, u8 prox); // x, y: the target cell (unused)
    void PrintFlaskMiss(CombatEntity *target, u8 practice);
    void FlaskNoop(u8 *x, u8 *y, bool critical, s16 margin, u8 dist); // the ROM passes the cell by pointer
    s16 GetFlaskDamage();
    void FlaskAttack(CombatEntity *target, s16 damage);
    u16 PotionAttack(CombatEntity *target); // u16: SelectAttack sign-extends the result
    s16 HealingSkill(CombatEntity *target, playerData* actor, playerData* unused); // s16: masked to u16 by the caller; CalculateAttack passes the target actor too
    s16 SelectAttack(CombatEntity *target, playerData *actor, playerData* unused); // s16: returned unmasked; CalculateAttack passes the target actor too
    s16 CastAmuletSpell(CombatEntity *target, playerData *actor, playerData *targetActor);
    s16 GoblinAmbushAttack(CombatEntity *target, s16 damage);
    void TryCheatDeath(CombatEntity *target, s16 damage); // the ROM passes the target in $a1
    u8 CalculateAttack(CombatEntity *target,s32 useWeapon,u32 line,const char* filename); // s32: used unmasked
    void TroubadourEnd();
    void UpdateMoveFlag();
    void TroubadourUpChance(u8 practice);
    void WalkActor();
    void Troubadour();
    void ChooseHealing(u16 flag);
    void ChooseLayOnHands();
    void ChooseHerbs();
    void TakePotion(ItemID id, u8 slot);    
    void ShowWeaponFlask();
    u32 GetShieldModel();
    s32 GetWeaponModel(); // s32: returns -1 for "no model" unmasked
    u8 BowEquipped();
    void AttachWeaponShieldModel(s32 node,s32 locator,s32 borg5); // s32 node: masked only where used
    void ThrowingEquipped();
    void ShowWeaponSheild();
    SceneData* GetWeaponScene();
    void GetWeaponRanges(float *range, float *arc, float *angle);
    void ClearSpellEffects();
    void UpdatePosition();
    void CheckTargetIndex();
    void PrintDamage(CombatEntity *target, s16 damage); // the ROM passes the target in $a1
    void PrintHealing(CombatEntity *target, s16 healed); // the ROM passes the target in $a1
    void SetAktRangeMulti(s32 refresh); // s32: used unmasked
    void PrintEvade(CombatEntity *target);
    void PrintSwingAndMiss(CombatEntity *target);
};
enum AtkTypes{
    ATKT_0,
    ATKT_1,
    ATKT_2,
    ATKT_Potion,
    ATKT_4,
};

struct combat_aiscore {
    u8 spell_pri;
    u8 x;
    u8 y;
    u8 spellSlot;   // 1-based AI spell slot, 0 = none
    CombatEntity *combatEnt;
};
#define AIFlag_01 1 //trying to flee?
#define AIFlag_02 2 //
#define AIFlag_04 4 //read but not set. -2 morale
#define AIFlag_08 8 //always set
#define AIFlag_10 0x10 //set when hit. -2 morale

struct CombatAIInfo {
    WeaponInstance *weapon;
    char attackMode;   // 0 melee, 1 ranged, 2 magic first
    s8 entIndex;
    u8 morale;
    char wantedMode;   // the mode chosen for this turn (weapons are swapped if it differs)
    u8 command;
    u8 flags;
    s8 spells[8]; //spell indices, -1 = none
    s8 pathPos;   // the current cell in gCombatP->aiPath
    u8 pathEnd;   // the end of the path in gCombatP->aiPath
    CombatEntity *combatEnt;
    int waitTurns;   // set to 4, counts down
};
struct voxelObject; // forward declaration
// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct CombatAI {
    static bool IsBoss(u8 index);
    static void Init(CombatAIInfo *info,ItemID id,CombatEntity *cEnt);
    static void Free(CombatAIInfo *info);
    static u8 WillTheyFlee(ItemID id);
    static s8 JudgeAIMorale(CombatEntity *ent,u32 useLeader);
    static u8 IsTiredOrLonely(CombatEntity *ent);
    static void DebateFleeing(CombatEntity *ent,u32 canFlee);
    static u8 IsNotDeadNorAlly(CombatAIInfo *info,CombatEntity *target);
    static u8 CanMoveToTarget(CombatAIInfo *info);
    static u8 GetSpellPriority(CombatAIInfo *info,u8 spell);
    static void ScoreTargetsWhereTheyStand(CombatAIInfo *info);
    static void ScoreWeaponCells(CombatAIInfo *info);
    static void ScoreNearestCellPerTarget(CombatAIInfo *info);
    static int FireballCalc(CombatAIInfo *info);
    static u32 FireballFunc2(CombatAIInfo *info);
    static u8 SpellStamina(CombatAIInfo *info);

    static void SwapWeapons(CombatAIInfo *info);
    static u8 ShouldSwapWeapons(CombatAIInfo* info);

    static struct voxelObject * FindFleeingRefpoint(CombatAIInfo *info,float *dist);
    static u8 GetFleePointCoords(CombatAIInfo *info,u8 x,u8 y,u8 *outX,u8 *outY,float *dist);
    static void FaceTarget(CombatAIInfo* info);

    static u8 ElementalInCombat(void *info);
    static u8 ZombieInCombat(void *info);
    static u8 IsSomeonePoisoned(void *info);

    static void ClearEntIndex(CombatAIInfo *info);
    static u8 IsAlly(CombatAIInfo *info);
    static void LookToFlee(CombatAIInfo *info);
};
//TODO: add these to above namespace once better understood.

void ChooseFleeCell(CombatAIInfo *info);
u8 AdjustScoreForFriends(CombatAIInfo *info,u8 x,u8 y,u8 score,int avoid,u8 radius);
void ScoreByDistance(CombatAIInfo *info,s32 avoid);
void ChooseAttackCells(CombatAIInfo *info);
u8 TrySpells(CombatAIInfo *info);
void AICommand_Nearest(CombatAIInfo *info);
void AICommand_AttackCell(CombatAIInfo *info);
void AICommand_Ranged(CombatAIInfo *info);
void AICommand_MeleeOrKeepAway(CombatAIInfo *info);
void AICommand_AttackCell2(CombatAIInfo *info);
void AICommand_SpellOrNearest(CombatAIInfo *info);
void AICommand_SpellOrWeapon(CombatAIInfo *info);
void AICommand_SpellOrMeleeOrKeepAway(CombatAIInfo *info);
void AICommand_SpellOrAttackCell(CombatAIInfo *info);
void AICommand_SpellOrReachable(CombatAIInfo *info);
void AICommand_SpellOrMeleeOrKeepAway2(CombatAIInfo *info);
void combatAI_run_cmd(CombatAIInfo *info,u8 *x,u8 *y);
void AimFireball(CombatAIInfo *info);
bool PathEntersRadius(vec2f *center,float radius,vec2f *from,vec2f *to,vec2f *out);
u8 WalkStraightLine(u8 x,u8 y,u8 *toX,u8 *toY,u8 size);
void FaceNextPathCell(CombatAIInfo *info);
bool FollowPath(CombatAIInfo *info);
void combat_ai_shadow(CombatAIInfo*info);
u8 RunToNearFleePoint(CombatAIInfo *info);
bool FindPathTo(CombatAIInfo *info,u8 x,u8 y);
u8 StepUpToTarget(CombatAIInfo *info);
void MoveFraction(CombatAIInfo *ai,float x0,float y0,float x1,float y1,float scale,playerData *pDat);
u8 GoTo(CombatAIInfo *info,u8 x,u8 y);
u8 AllyFlee(CombatAIInfo *info,u8* x,u8* y);
u8 ChooseMoveOrAct(CombatAIInfo *info,u8 *xOut,u8 *yOut);
u8 AimAndAct(CombatAIInfo *info);
u8 CanActOnTarget(CombatAIInfo *info);
void TakeTurn(CombatAIInfo *info);
void StuckAllyTurn(CombatAIInfo*info);
void ActInPlace(CombatAIInfo *info);
u8 ChooseWeaponTarget(CombatAIInfo *info);
u8 ChooseSpellTarget(CombatAIInfo *info);
u8 ChooseTarget(CombatAIInfo *info);


// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct CombatAIScore {
    static s32 SortFuncA(combat_aiscore *A,combat_aiscore *B);
    static s32 SortFuncB(combat_aiscore *A,combat_aiscore *B);
    static void Reset(u16 max);
    static void SetEntry(u8 x,u8 y,u8 spellSlot,u8 score,CombatEntity *cEnt);
    static void Free();
    static void Sort(bool lowestFirst);
    static void MoveEntry();
};

// The AI's list of scored choices (aiscores.cpp). One struct: the original
// reaches all three fields from one base address.
struct AIScoreList {
    u16 max;                // room in `scores` (was aiscores_move)
    u16 count;              // entries in use (was combat_AiScore_tally)
    combat_aiscore* scores; // (was combat_AiScores_pointer)
};
extern AIScoreList gAIScoreList;

#define COMBATENT_CASTING 1<<0  /* casting Magic */
#define COMBATENT_CANMOVE 1<<1  /* petrify? */
#define COMBATENT_BARD    1<<2  /* troubador */
#define COMBATENT_FLAG3   1<<3  //something wi AI
#define COMBATENT_ALLY    1<<4  /* friend If Set */
#define COMBATENT_ENEMY   1<<5  /* npc if set */
#define COMBATENT_FLED    1<<6  /* escaped */
#define COMBATENT_FLAG7   1<<7  /* something w/ movement */
#define COMBATENT_MEDIC   1<<8  /* lay on hands */
#define COMBATENT_HERBS   1<<9  /* heal with herbs */
#define COMBATENT_BENCH   1<<10 /* benched */

//stop playing Troubador if applicable
#define TroubadourStop if(this->Flag2())this->TroubadourEnd()

void noop_80070658(CombatEntity * x);

extern u32 u32_800f5440; //used as 3rd arg for getSpellSafe(). not set, unused in said function.

//two functions refenced in a table near the bottom of .data

s16 retMinus1(u16,u16);
s16 passto_retMinus1(void);