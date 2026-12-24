// =============================================================================
// Combat: one fighter in a battle (CombatEntity)
//
// Every party member and enemy in a battle gets a CombatEntity: where it
// stands on the battle grid, which way it faces, how far it may move this
// turn, its flags (ally, enemy, fled...), and the code for everything it
// does: attacking, casting, using potions and flasks, playing the lute,
// taking damage and dying.
//
// Used by: the whole combat engine (turns, AI, controls, GUI).
//
// ROM: 0x5F600-0x67FD0 (Rev 1); yaml name "combat/combatEntity"
// =============================================================================
// BUILD: combat/combatEntity 5f600   (yaml file name, ROM start: this file is finished and built into the ROM)
// All 171 functions match.

#include "globals.h"
#include "port/tools.h"   // PORT (U25): god mode
#include "combat/CombatStruct.h"
#include "combat/CombatEntity.h"
#include "combat/substructA.h"
#include "combat/CombatCamera.h"
#include "combat/Visuals.h"
#include "gameclasses/CharStats.h"
#include "data/armordb.h"
#include "port/enhance.h"   // PORT (N4): THIEF HIT BONUS
#include "port/spell_details.h"   // PORT (N5): SPELL DETAILS
#include "port/battle_text.h"     // PORT (U36, Q38): BATTLE TEXT
#include "port/battle_info.h"     // PORT (U104): the song's cost in its message

#define FILENAME "../combatengine/combatEntity.cpp"

// The combat code's own view of gSkillCheck: here it returns a byte. The ROM uses
// its result in this file untrimmed and compares it unsigned, while Party's code
// trims it after the call (so there it was declared wider). C++ names don't
// include the return type, so the original files could disagree; this declares
// the same function (same symbol) with the combat code's return type.
// PORT: a wrapper (was an asm label giving this declaration gSkillCheck's N64 symbol). gSkillCheck
// returns 1..22, so the byte holds the whole value, as the ROM's untrimmed use did.
static inline u8 gSkillCheck_combat(s16 value) { return (u8)gSkillCheck(value); }
#define gSkillCheck gSkillCheck_combat

// An entity's item ID. This file adds the type byte (the ROM has addiu);
// the IDEntInd macro ORs it in.
#define ENTITY_ID(name) ((DB_ENTITY << 8) + entityList[EntInd_##name])

// Two empty functions at the start of the file.
void Ofunc_NOOP_80067c70(void) {}
void Ofunc_NOOP_(void) {}

// Set up the fighter for `charsheet` at (startX, startY), facing `facing`.
void CombatEntity::Init(CharSheet* charsheet, int unused, u8 startX, u8 startY, u8 facing, u8 size, int isAI,
                        u8 actorIndex) {
    CLEAR(this);
    this->charSheetP = charsheet;
    u8 entIndex = GETINDEX(charsheet->ID);
    coord2.x = startX;
    coord.x = startX;
    coord2.y = startY;
    coord.y = startY;
    facingInd = facing;
    this->size = size;
    SetCardinalFacing(facing);
    bowHand = gEntityDB->IsRightHanded(charsheet->ID);
    MarkSquareTaken(&gCombatP->substruct, GetCoordXU8(), GetCoordYU8(), this->size);
    // start with the first spell in the spell book
    u32 i;
    SpellBook* book = charsheet->spellbook;
    i = 0;  // written this way to match the original: i is set before the spell-book test
    if (book && book->spells) {
        for (i = 0; i < charsheet->spellbook->count; i++) {
            if (charsheet->spellbook->spells[i]) {
                charSheetP->spellSwitch = 1;
                charSheetP->currSpell = i;
                break;
            }
        }
    }
    EntityRAM* entity = &gEntityDB->entities[entIndex];
    for (i = 0; i < 2; i++) {
        resists[i].element = entity->Resist[i];
        resists[i].percent = entity->resistAmmount[i];
    }
    flags = COMBATENT_CANMOVE;
    if (isAI) flags = COMBATENT_CANMOVE | COMBATENT_ALLY | COMBATENT_ENEMY;
    index = actorIndex;
    if (isAI) {
        aiP = (CombatAIInfo*)HALLOC(sizeof(CombatAIInfo), 204);
        CombatAI::Init(aiP, charSheetP->ID, this);
    }
    shieldLocator = 2;
    TargetIndex = -1;
    // the Horn of Kynon makes the Shadow at least this nimble
    if (ENTITY_ID(Shadow) == charSheetP->ID && HasHornOfKynon()) {
        s32 missing = 30 - CharStats::getBase(charSheetP->Stats, STAT_DEX);
        if (missing > 0) CharStats::AddBase(charSheetP->Stats, STAT_DEX, missing);
    }
}

// Free the AI data (enemies and Sholeh).
void CombatEntity::FreeAi() {
    if (aiP) {
        CombatAI::Free(aiP);
        HFREE(aiP, 240);
        aiP = NULL;
    }
}

// The grid cell the fighter stands on.
void CombatEntity::GetCoordU8(u8* x, u8* y) {
    *x = GetCoordXU8();
    *y = GetCoordYU8();
}

// The grid cell where the fighter started its turn.
void CombatEntity::GetCoord2U8(u8* x, u8* y) {
    *x = GetCoord2XU8();
    *y = GetCoord2YU8();
}

// The fighter's position.
void CombatEntity::GetCoord(float* x, float* y) {
    *x = coord.x;
    *y = coord.y;
}

// Where the fighter started its turn.
void CombatEntity::GetCoord2(float* x, float* y) {
    *x = coord2.x;
    *y = coord2.y;
}

// The position rounded to a grid cell (x).
u8 CombatEntity::GetCoordXU8() {
    u8 cell;
    if (coord.x > 0.0f) cell = (s32)(coord.x + 0.5);
    else cell = -(s32)(0.5 - coord.x);
    return cell;
}

// The position rounded to a grid cell (y).
u8 CombatEntity::GetCoordYU8() {
    u8 cell;
    if (coord.y > 0.0f) cell = (s32)(coord.y + 0.5);
    else cell = -(s32)(0.5 - coord.y);
    return cell;
}

// The turn's start position rounded to a grid cell (x).
u8 CombatEntity::GetCoord2XU8() {
    u8 cell;
    if (coord2.x > 0.0f) cell = (s32)(coord2.x + 0.5);
    else cell = -(s32)(0.5 - coord2.x);
    return cell;
}

// The turn's start position rounded to a grid cell (y).
u8 CombatEntity::GetCoord2YU8() {
    u8 cell;
    if (coord2.y > 0.0f) cell = (s32)(coord2.y + 0.5);
    else cell = -(s32)(0.5 - coord2.y);
    return cell;
}

// Single coordinates.
float CombatEntity::GetCoordX() { return coord.x; }
float CombatEntity::GetCoordY() { return coord.y; }
float CombatEntity::GetCoord2X() { return coord2.x; }
float CombatEntity::GetCoord2Y() { return coord2.y; }

// Move the fighter.
void CombatEntity::SetCoords(float x, float y) {
    coord.x = x;
    coord.y = y;
}

// Set the turn's start position.
void CombatEntity::SetCoords2(float x, float y) {
    coord2.x = x;
    coord2.y = y;
}

// The flag bits (see COMBATENT_*).
u8 CombatEntity::Flag0() { return (bool)(flags & COMBATENT_CASTING); }
u8 CombatEntity::Flag1() { return flags >> 1 & 1; }
u8 CombatEntity::Flag2() { return flags >> 2 & 1; }
u8 CombatEntity::Flag3() { return flags >> 3 & 1; }
u8 CombatEntity::Flag4() { return flags >> 4 & 1; }
u8 CombatEntity::Flag5() { return flags >> 5 & 1; }
u8 CombatEntity::Flag6() { return flags >> 6 & 1; }
u8 CombatEntity::Flag7() { return flags >> 7 & 1; }
// Is the fighter using one of the two healing skills?
u8 CombatEntity::Flag89() { return (flags & (COMBATENT_MEDIC | COMBATENT_HERBS)) != 0; }
void CombatEntity::SetFlag(u16 f) { flags |= f; }
void CombatEntity::UnsetFlag(u16 f) { flags &= ~f; }
void CombatEntity::ToggleFlag(u16 f) { flags ^= f; }

// How many steps of this turn's movement are left.
u8 CombatEntity::UnusedMovement() {
    if (moveRange - (u8)sub_square_add_sqrt(GetCoordXU8(), GetCoordYU8(), GetCoord2XU8(), GetCoord2YU8()) < 1)
        return 0;
    return moveRange - sub_square_add_sqrt(GetCoordXU8(), GetCoordYU8(), GetCoord2XU8(), GetCoord2YU8());
}

// Does nothing.
void CombatEntity::NOOP_80068350() {}

// Is no living enemy next to the fighter?
u8 CombatEntity::NotNearEnemy() {
    for (u32 i = 0; i < gCombatP->EntCount; i++) {
        CombatEntity* ent = gCombatP->combatEnts[i];
        if (ent && this != ent && !Entity::isDead(ent->charSheetP) && ent->Flag1()) {
            if (ent->Flag4() != Flag4() && IsInMeleeRange(ent)) return false;
        }
    }
    return true;
}

// How far a fighter moves for each step of dexterity (15 steps).
u8 DEX_steps[16];  // PORT: was extern (N64 data block). initial values from ROM 0xE1860, filled at start-up (port/data_image.h) (size from the N64 layout)

// Never less than 0.
#define ZERO_OR_MORE(x) ((x) < 1 ? 0 : (x))

// Work out how far the fighter may move this turn: dexterity, Stellar
// Gravity and Haste, a nearby enemy or the Shadow.
void CombatEntity::SetMovementRange() {
    NOOP_80068350();
    moveRange = 0;
    while (moveRange < 14) {
        if (CharStats::getModded(charSheetP->Stats, STAT_DEX) <= DEX_steps[moveRange]) break;
        moveRange++;
    }
    u8 i = 0;
    CharSheet* chara = charSheetP;
    for (; i < MAGIC_FXMAX; i++) {
        Temp_enchant* effect = chara->effects[i];
        if (effect) {
            // PORT (U7, sweep S-11): the two spells as their descriptions say. Stellar Gravity: "reduced by 1 per Rank.
            // If the target's Movement Rate is reduced to zero, then he cannot move" (the ROM stopped at 1); Haste:
            // "increased by 2 per Rank" (the ROM gave 1 per rank)
            if (effect->index == SpellInd_StellarGravity) {
                if (moveRange > effect->lv) moveRange -= effect->lv;
                else moveRange = 0;
            }
            else if (effect->index == SpellInd_Haste) moveRange += effect->lv * 2;
        }
    }
    UnsetFlag(COMBATENT_FLAG7);
    if (!NotNearEnemy()) {
        // an enemy is next to us: one step only
        SetFlag(COMBATENT_FLAG7);
        moveRange = moveRange < 2 ? moveRange : 1;
        TroubadourStop;
    }
    else if (Flag2()) moveRange = moveRange < 2 ? moveRange : 1;  // playing music: one step
    else if (IsNearShadow(this)) {
        if (this == gCombatP->current_Ent && index != gGlobals.ShadowIndex) {
            CSprintf(XShadow, charSheetP->name);
            copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
            print_combat_textbox(gCombatP, gGlobals.text, 0);
        }
        moveRange = 1;
    }
    CIEL(moveRange, 13);
    // Pochanargat never moves
    if (charSheetP->ID == ENTITY_ID(Pochanargat)) moveRange = 0;
}

// How many turns the fighter gets per round (from dexterity).
u8 CombatEntity::DEXCheck() {
    u32 oddRound = gCombatP->turn.oddRound;
    NOOP_80068350();
    s8 dex = CharStats::getBase(charSheetP->Stats, STAT_DEX);
    if (dex <= 0) return 0;
    if (dex < 18) return 1;
    if (dex < 25) return oddRound ? 2 : 1;
    if (dex < 30) return 2;
    if (dex >= 35) return 3;
    return oddRound ? 3 : 2;
}

// The fighter's armor protection (with potions and the Warrior skill).
// ((s32): the ROM compares the sum signed, blez; warrior_dividing returns u32.)
u8 CombatEntity::GetProtection() {
    u8 acid = 0;
    int defence = 0;
    for (u8 i = 0; i < POTION_FXMAX; i++) {
        PotionEffect* potion = charSheetP->potionEffects[i];
        if (potion) {
            if (potion->ID == POTION_ACID) acid += potion->power;
            if (potion->ID == POTION_DEFENCE) defence = 15;
        }
    }
    u8 armor = 0;
    if (charSheetP->armor[0]) armor = charSheetP->armor[0]->Protect;
    if (charSheetP->EXP->protection + armor - acid +
            (s32)warrior_dividing(charSheetP->Skills->getModdedSkill(SKILL_Warrior), 5, false, 0, 0) + defence < 1)
        return 0;
    return (s32)warrior_dividing(charSheetP->Skills->getModdedSkill(SKILL_Warrior), 5, false, 0, 0) +
           (charSheetP->EXP->protection + armor - acid) + defence;
}

// The fighter's chance to block (Warrior skill plus shield).
u8 CombatEntity::GetBlock() {
    ArmorInstance* shield = charSheetP->armor[1];
    u8 defence = 0;
    if (shield) defence = shield->DEF;
    s8 shieldSkill = charSheetP->Skills->getModdedSheild();
    return charSheetP->Skills->getModdedSkill(SKILL_Warrior) + defence * shieldSkill;
}

// Protection with the shield (which doesn't help against a backstab).
u8 CombatEntity::GetSheildProtection(u32 backstab) {
    ArmorInstance* shield = charSheetP->armor[1];
    u8 protection = GetProtection();
    if (!shield) return protection;
    if (backstab) return protection;
    return protection + shield->Protect;
}

// The turn starts where the fighter stands now.
void CombatEntity::Coord2IsCoord() {
    coord2.x = coord.x;
    coord2.y = coord.y;
}

// Take the actor's position and facing after it moved; count the move and
// update who can be targeted.
void CombatEntity::UpdateFromActor() {
    playerData* actor = gGlobals.combatActors[index];
    if (actor) {
        vec2f oldPos;
        STACK_PAD(oldPos);
        Vec2Set(&oldPos, coord.x, coord.y);
        UpdatePosition();
        gCombatP->SpellMarkerPos.x = coord.x;
        gCombatP->SpellMarkerPos.y = coord.y;
        vec2f* actorFacing = &actor->facing;
        vec2f oldFacing;
        STACK_PAD(oldFacing);
        Vec2Copy(&facing, &oldFacing);
        facing.x = -actorFacing->x;
        facing.y = -actorFacing->y;
        if (oldPos.x != coord.x || oldPos.y != coord.y || oldFacing.x != facing.x || oldFacing.y != facing.y) {
            if (numMoves >= 3) SetFlag(COMBATENT_FLAG3);
            else numMoves++;
            Targets_Start(&gCombatP->substruct2[0], this);
            Targets_Start(&gCombatP->substruct2[1], this);
        }
    }
}

// Face one of the 8 compass directions (0 = north, then clockwise).
void CombatEntity::SetCardinalFacing(u32 dir) {
    s8 directions[16] = {0, -1, 1, -1, 1, 0, 1, 1, 0, 1, -1, 1, -1, 0, -1, -1};
    STACK_PAD(directions);
    u8 i = (u8)dir * 2;  // (x, y) pair of this direction
    Vec2Set(&facing, directions[i], directions[i + 1]);
    Vec2Normalize(&facing);
}

// Turn towards cell (x, y). True if the facing changed.
u8 CombatEntity::AdjustFacing(u8 x, u8 y) {
    vec2f old;
    STACK_PAD(old);
    old.x = facing.x;
    old.y = facing.y;
    facing.x = x - coord.x;
    facing.y = y - coord.y;
    Vec2Normalize(&facing);
    u8 changed = false;
    float change = facing.x - old.x;
    if (!(change > 0.0f)) change = -change;
    if (!(change <= 1.0e-4)) changed = true;
    else {
        change = facing.y - old.y;
        if (!(change > 0.0f)) change = -change;
        if (!(change <= 1.0e-4)) changed = true;
    }
    return changed;
}

// Does the fighter face the cell at (x, y)?
u8 CombatEntity::CheckFacings(float x, float y) {
    vec2f aim;
    STACK_PAD(aim);
    vec2f from;
    STACK_PAD(from);
    vec2f to;
    STACK_PAD(to);
    Vec2Set(&from, coord.x, coord.y);
    Vec2Set(&to, x, y);
    float dist = Vec2Dist(&from, &to);
    if (dist == 0.0f) return true;
    // the point straight ahead at the same distance must be in that cell
    aim.x = facing.x * dist + coord.x;
    aim.y = facing.y * dist + coord.y;
    if (x - 0.5f <= aim.x && aim.x <= x + 0.5f && y - 0.5f <= aim.y && aim.y <= y + 0.5f) return true;
    return false;
}

// Is the fighter behind `target` (facing it, and both facing the same way)?
u8 CombatEntity::CheckBackstab(CombatEntity* target) {
    if (!CheckFacings(target->coord.x, target->coord.y)) return false;
    // the cosine between the two facings, rounded to 6 decimals
    float dot = facing.x * target->facing.x + facing.y * target->facing.y;
    dot *= 1000000.0f;
    float rounded;
    if (dot > 0.0f) rounded = (s32)((double)dot + 0.5);
    else rounded = -(s32)(0.5 - (double)dot);
    dot = rounded / 1000000.0f;
    return dot >= 0.707107f;  // within 45 degrees
}

// Send the actor walking to the fighter's cell.
void CombatEntity::WalkActorToCell() {
    playerData* actor = gGlobals.combatActors[index];
    if (actor) Actor::SetAiDest(actor, coord.x + actor->scaleRad, coord.y + actor->scaleRad, actor->scaleRad, 0);
}

// Turn the actor the way the fighter faces, and go to combat state 6.
void CombatEntity::TurnActorToFacing() {
    CombatBlock* block = COMBAT_BLOCK;
    playerData* actor = block->combatActors[index];
    if (actor) {
        if (facing.x != 0.0f || facing.y != 0.0f) Actor::SetFacing(actor, -facing.x, -facing.y);
        block->combatBytes[1] = gGlobals.combatBytes[0];
        block->combatBytes[0] = CombatState_6;
    }
}

// Turn to face `target`.
void CombatEntity::FaceTarget(CombatEntity* target) {
    CombatBlock* block = COMBAT_BLOCK;
    block->combatBytes[0] = CombatState_6;
    block->combatBytes[1] = CombatState_6;
    if (target != this) {
        playerData* me = block->combatActors[index];
        playerData* them = block->combatActors[target->index];
        if (me && them) {
            facing.x = them->collision.pos.x - me->collision.pos.x;
            facing.y = them->collision.pos.z - me->collision.pos.z;
            Vec2Normalize(&facing);
            if (facing.x != 0.0f || facing.y != 0.0f) Actor::SetFacing(me, -facing.x, -facing.y);
        }
    }
}

// Put the actor on the fighter's cell at once.
void CombatEntity::TeleportMovePlayer() {
    playerData* actor = gGlobals.combatActors[index];
    if (actor) {
        actor->collision.pos.x = coord.x + actor->scaleRad;
        actor->collision.pos.z = coord.y + actor->scaleRad;
        Actor::CheckCollision(actor, 0, 0, 0);
    }
}

// Turn the actor the way the fighter faces.
void CombatEntity::SetPlayerRotate() {
    if (facing.x != 0.0f || facing.y != 0.0f) {
        playerData* actor = gGlobals.combatActors[index];
        if (actor) {
            actor->facing.x = -facing.x;
            actor->facing.y = -facing.y;
            Vec2Normalize(&actor->facing);
        }
    }
}

// The actor animation for attack number `attack`.
u8 CombatEntity::GetWeaponAnimation(u8 attack) {
    u8 table[14] = {0, AniType_Atk0, 1, AniType_Atk1, 2, AniType_Atk2, 3, AniType_Atk3,
                    4, AniType_Atk4, 5, AniType_Atk5, 0xFF, 0xFF};
    STACK_PAD(table);
    for (u32 i = 0; table[i] != 0xFF; i += 2) {
        if (table[i] == attack) return table[i + 1];
    }
    return AniType_Atk6;
}

// The reach of the planned attack (400 for a thrown flask).
u16 CombatEntity::GetAttackReach() {
    if (AtkType == ATKT_Potion) return 400;
    if (AtkType == ATKT_1) return 0;
    if (!charSheetP) return 0;
    WeaponInstance* weapon = charSheetP->weapons;
    if (weapon) return weapon->range;
    ShowWeaponSheild();
    return 0;
}

// Is cell (x, y) straight ahead of `ent` (in its facing direction, or on
// the diagonal for diagonal facings)? True for its own cell too.
u8 IsCellAhead(CombatEntity* ent, u8 x, u8 y) {
    s8 dx = ent->GetCoordXU8() - x;
    s8 dy = ent->GetCoordYU8() - y;
    if (dx == 0 && dy == 0) return true;
    u8 ahead;
    switch (ent->facingInd) {
        case 0: // north
            ahead = false;
            if (dx == 0) ahead = dy > 0;
            break;
        case 1:
            ahead = false;
            if (dx >= 0 || dy <= 0) break;
            goto diagonal;
        case 2:
            ahead = false;
            if (dy == 0) ahead = dx < 0;
            break;
        case 3:
            ahead = false;
            if (dx >= 0 || dy >= 0) break;
            goto diagonal;
        case 4:
            ahead = false;
            if (dx == 0) ahead = dy < 0;
            break;
        case 5:
            ahead = false;
            if (dx <= 0 || dy >= 0) break;
            goto diagonal;
        case 6:
            ahead = false;
            if (dy == 0) ahead = dx > 0;
            break;
        case 7:
            ahead = false;
            if (dx <= 0 || dy <= 0) break;
        diagonal:
            // on the diagonal: as far across as along
            ahead = (dx < 0 ? -dx : dx) == (dy < 0 ? -dy : dy);
            break;
        default:
            ahead = false;
    }
    return ahead;
}

// Is `target` close enough to hit with a melee weapon?
u8 CombatEntity::IsInMeleeRange(CombatEntity* target) {
    GlobalsAidyn* globals = &gGlobals;
    playerData* me = globals->combatActors[index];
    if (!me) return false;
    playerData* them = globals->combatActors[target->index];
    if (!them) return false;
    float dist = DistanceTo(target);
    float myRadius = me->combatRadius < me->scaleRad ? me->scaleRad : me->combatRadius;
    float theirRadius = them->combatRadius < them->scaleRad ? them->scaleRad : them->combatRadius;
    u8 inRange = true;
    if (!(dist <= myRadius + theirRadius + 0.75f)) inRange = false;
    return inRange;
}

// Can the planned attack reach `target` (at cell x, y)? With `mustFace`,
// the fighter must also face it. Without a weapon the attack type resets.
u8 CombatEntity::IsTargetInRange(CombatEntity* target, u8 x, u8 y, s32 mustFace) {
    if (mustFace && !CheckFacings(x, y)) return false;
    if (AtkType == ATKT_Potion) return true;
    if (Flag89()) return IsInMeleeRange(target);
    if (AtkType == ATKT_1) {
        if (charSheetP->weapons) return IsInMeleeRange(target);
        AtkType = ATKT_0;
        return false;
    }
    else {
        if (AtkType != ATKT_2 && AtkType != ATKT_4) return false;
        if (!charSheetP->weapons) {
            AtkType = ATKT_0;
            return false;
        }
        u32 dist = Get2DProximity(target);
        if (AtkType == ATKT_2) {
            // a ranged weapon: not with an enemy next to us, and not too close
            if (!NotNearEnemy()) return false;
            u8 inRange = false;
            if (dist >= 3) inRange = dist <= charSheetP->weapons->range;
            return inRange;
        }
        return dist <= charSheetP->weapons->range;
    }
}

// The distance to `other`.
float CombatEntity::Get2DProximity(CombatEntity* other) {
    vec2f a;
    STACK_PAD(a);
    vec2f b;
    STACK_PAD(b);
    Vec2Set(&a, coord.x, coord.y);
    Vec2Set(&b, other->coord.x, other->coord.y);
    return Vec2Dist(&a, &b);
}

// The distance to `other`, after updating both positions.
float CombatEntity::DistanceTo(CombatEntity* other) {
    other->UpdatePosition();
    UpdatePosition();
    return Get2DProximity(other);
}

// Can the fighter use potion `potion`?
u8 CombatEntity::CanUsePotion(u32 potion) { return Entity::CanUsePotion(charSheetP, potion, NULL); }

// Can the fighter's planned flask or potion be used on `target`?
u8 CombatEntity::CanUseFlask(CombatEntity* target) {
    if (AtkType != ATKT_Potion) return true;
    // flasks are thrown at enemies, potions drunk by the fighter itself
    if (item < POTION_HEALING) return Flag4() != target->Flag4();
    if (target != this) return false;
    return CanUsePotion(item);
}

// May the fighter attack (or heal, or throw at) `target` at all?
u8 CombatEntity::CanTarget(CombatEntity* target, s32 unused) {
    if (target->Flag6()) return false;
    if (Entity::isDead(target->charSheetP)) return false;
    if (AtkType != ATKT_Potion && !Flag89() && Flag4() == target->Flag4()) return false;
    if (!CanUseFlask(target)) return false;
    if (Flag89() && Flag4() != target->Flag4()) return false;
    if (!Flag89() && AtkType == ATKT_0) return false;
    return true;
}

// Can the fighter attack (or heal) `target` from where it stands? With
// `mustFace`, the fighter must also face it.
u8 CombatEntity::CanBeTargeted(CombatEntity* target, s32 mustFace) {
    if (target->charSheetP->ID == ENTITY_ID(Shadow)) return false;
    if (Flag89()) {
        // healing: a living, hurt friend that hasn't fled
        if (Entity::isDead(target->charSheetP)) return false;
        if (target->Flag6()) return false;
        if (target->Flag4() != Flag4()) return false;
        if (Entity::getHPCurrent(target->charSheetP) == Entity::getHPMax(target->charSheetP)) return false;
        if (flags & COMBATENT_MEDIC) {
            if (target == this) return false;  // no laying on hands on yourself
        }
        else if (target == this) return true;
    }
    else {
        if (gGlobals.combatBytes[0] == CombatState_25) return target == this;
        if (!CanTarget(target, mustFace)) return false;
    }
    u8 targetPos[2];
    targetPos[0] = 0;
    targetPos[1] = 0;
    target->GetCoordU8(&targetPos[0], &targetPos[1]);
    if (!IsTargetInRange(target, targetPos[0], targetPos[1], mustFace)) return false;
    if (CanSeeCell(&gCombatP->substruct, GetCoordXU8(), GetCoordYU8(), targetPos[0], targetPos[1])) return true;
    // no clear grid line: try a line of sight between the two actors
    CombatBlock* block = COMBAT_BLOCK;
    playerData* me = block->combatActors[index];
    playerData* them = block->combatActors[target->index];
    if (me && them) {
        vec3f from;
        STACK_PAD(from);
        vec3f to;
        STACK_PAD(to);
        Vec3Copy(&me->collision.pos, &from);
        Vec3Copy(&them->collision.pos, &to);
        from.y += -me->scaleRad + gEntityDB->GetHeight(charSheetP->ID);
        from.y += -them->scaleRad + gEntityDB->GetHeight(target->charSheetP->ID);  // (sic: not to.y)
        return LineIsClear(&gCombatP->substruct, &from, &to, index, target->index);
    }
    return false;
}

// How many fighters the fighter's current spell hits.
u8 CombatEntity::GetSpellTargetCount() {
    SpellInstance* spell = Entity::GetSpell(charSheetP);
    if (!spell) return 0;
    if (spell->cast == MCAST_ALL) return gCombatP->EntCount;
    if (spell->cast == MCAST_RANK) return Entity::CheckSpellWizard(charSheetP, spell) + 1 >> 1;
    return 1;
}

// Can a control spell (`spell`) take hold of `target`? (Each case breaks out when
// it works: the ROM shares one "return true" at the end.)
u8 CombatEntity::canControl(CombatEntity* target, SpellInstance* spell) {
    u8 spellIndex = GETINDEX(spell->base.id);
    ItemID id = target->charSheetP->ID;
    switch (spellIndex) {
        case SpellInd_ControlElem:
        case SpellInd_Banishing:
            if (Entity::IsElemental(id)) break;
            return false;
        case SpellInd_Charming:
            // (the ROM compares with 5, ENTITY_NATURAL; the pseudocode said CHAOS)
            if (gEntityDB->entities[GETINDEX(id)].Category != ENTITY_NATURAL) break;
            return false;
        case SpellInd_ControlMarquis:
            if (id == ENTITY_ID(Marquis)) break;
            return false;
        case SpellInd_ControlZombies:
            if (id == ENTITY_ID(Zombie)) break;
            if (id != ENTITY_ID(PlagueZombie)) return false;
            break;
    }
    return true;
}

// Can `spell` work on `target` (alive, the right side, not already under it)?
bool CombatEntity::SpellEffectsTarget(CombatEntity* target, SpellInstance* spell) {
    if (!spell) return false;
    if (target->Flag6()) return false;
    if (Entity::isDead(target->charSheetP)) return false;
    if (spell->target == MTarget_Party && target->Flag4() != Flag4()) return false;
    if (spell->target == MTarget_Enemy && target->Flag4() == Flag4()) return false;
    if (Entity::HasSpellEffect(target->charSheetP, GETINDEX(spell->base.id))) return false;
    if (Entity::CheckSpellSpecial(target->charSheetP, spell)) return false;
    return canControl(target, spell);
}

// Can the AI cast `spell` on `target` now (stamina, charges, time of day)?
// Always true for fighters without (active) AI.
u8 CombatEntity::AIShouldNotCastSpell(CombatEntity* target, SpellInstance* spell) {
    if (!aiP || !(aiP->flags & AIFlag_08)) return true;
    if (CharStats::getModded(charSheetP->Stats, STAT_STAM) <
        Entity::SpellStaminaSubtract(charSheetP, spell, Entity::CheckSpellWizard(charSheetP, spell)))
        return false;
    if (!Entity::GetSpellCharges(charSheetP)) return false;
    if (Entity::CheckSpellSpecial(target->charSheetP, spell)) return false;
    return Entity::CheckSpellTimeOfDay(charSheetP, spell) == 0;
}

// Is `target`'s actor within `range` (plus its size) of the point (x, y)?
u8 CombatEntity::IsTargetNearPoint(CombatEntity* target, float range, float x, float y) {
    playerData* actor = gGlobals.combatActors[target->index];
    if (!actor) return false;
    vec2f center;
    STACK_PAD(center);
    vec2f actorPos;
    STACK_PAD(actorPos);
    vec2f pos;
    STACK_PAD(pos);
    vec2f* c = &center;
    CLEAR(c);
    center.x = x;
    center.y = y;
    CLEAR(&pos);
    pos.x = actor->collision.pos.x;
    pos.y = actor->collision.pos.z;
    actorPos = pos;
    u8 inRange;
    if (!(Vec2Dist(c, &actorPos) <= (range += actor->scaleRad))) inRange = false;
    else inRange = true;
    return inRange;
}


// Round a position to its grid cell.
static inline u8 RoundToCell(float pos) {
    u8 cell;
    if (pos > 0.0f) cell = (s32)(pos + 0.5);
    else cell = -(s32)(0.5 - pos);
    return cell;
}
// Should the AI cast its current spell at `target`: can the spell work on
// it, is it in range, and can the caster see it?
bool CombatEntity::AIShouldCastMagic(CombatEntity* target) {
    if (target->index == (u8)gGlobals.ShadowIndex) return false;
    if (index == (u8)gGlobals.ShadowIndex) return false;
    SpellInstance* spell = Entity::GetSpell(charSheetP);
    if (!SpellEffectsTarget(target, spell)) return false;
    u8 spellIndex = GETINDEX(spell->base.id);
    if (!AIShouldNotCastSpell(target, spell)) return false;
    // spells on yourself
    if (spellIndex == SpellInd_Teleportation || spell->cast == MCAST_SELF) return target == this;
    s32 wizard = Entity::CheckSpellWizard(charSheetP, spell);
    u32 range = wizard * spell->range;
    float x = GetCoordX();
    float y = GetCoordY();
    u8 cellX = GetCoordXU8();
    u8 cellY = GetCoordYU8();
    u8 targetPos[2];
    targetPos[0] = 0;
    targetPos[1] = 0;
    target->GetCoordU8(&targetPos[0], &targetPos[1]);
    if (spell->aspect_flag & 0x10) {
        // an area spell: measured from the spell marker
        x = gCombatP->SpellMarkerPos.x;
        y = gCombatP->SpellMarkerPos.y;
        cellX = RoundToCell(x);
        cellY = RoundToCell(y);
        range = wizard;
    }
    if (spellIndex != SpellInd_SenseAura) {
        if (!IsTargetNearPoint(target, range, x, y)) return false;
    }
    if (CanSeeCell(&gCombatP->substruct, cellX, cellY, targetPos[0], targetPos[1])) return true;
    if (cellX == targetPos[0] && cellY == targetPos[1]) return true;
    // look from the ground of the caster's cell up to the target's head
    playerData* actor = COMBAT_BLOCK->combatActors[target->index];
    if (!actor) return false;
    vec3f eye;
    STACK_PAD(eye);
    vec3f below;
    STACK_PAD(below);
    vec3f ground;
    STACK_PAD(ground);
    float fx = cellX;
    float fy = cellY;
    collisionSphere* sphere = &actor->collision;
    Borg9Data* map = &MAPCENTER.mapPointer->dat;
    Vec3Set(&eye, fx, 50.0f, fy);
    Vec3Set(&below, fx, -10.0f, fy);
    if (!CheckCollision(map, &eye, &below, 0.5f, &ground, NULL, 0)) Vec3Set(&ground, fx, 10.0f, fy);
    else ground.y += 2.0f;
    Vec3Copy(&sphere->pos, &eye);
    eye.y += -actor->scaleRad + gEntityDB->GetHeight(target->charSheetP->ID);
    return LineIsClear(&gCombatP->substruct, &ground, &eye, target->index, target->index);
}

// Does the fighter's current spell work on its own party?
u8 CombatEntity::SpellEffectsPartyInArea() {
    SpellInstance* spell = Entity::GetSpell(charSheetP);
    u8 onParty = false;
    if (spell) onParty = spell->target == MTarget_Party;
    return onParty;
}

// Can the fighter use attack type AtkType with its weapon?
u32 CombatEntity::CanUseAtkType() {
    u32 breath = false;
    u32 ranged = false;
    if (charSheetP->weapons) {
        breath = isBreathSpitOrSpikes(charSheetP->weapons);
        ranged = charSheetP->weapons->range != 0;
    }
    u32 allowed[5];
    STACK_PAD(allowed);
    allowed[0] = false;
    allowed[1] = breath;
    allowed[2] = ranged;
    allowed[3] = true;
    allowed[4] = breath && ranged;
    return allowed[AtkType];
}

// Get ready for a new action: stop playing and healing, reset the moves.
void CombatEntity::ResetForAction() {
    TroubadourStop;
    UnsetFlag(COMBATENT_MEDIC);
    UnsetFlag(COMBATENT_HERBS);
    SetAktRangeMulti(true);
    numMoves = 1;
    if (CombatPauseState) gGlobals.combatBytes[1] = CombatState_19;
}

// Switch to attack type `type` if the weapon allows it, and end the turn.
void CombatEntity::SwitchAtkType(u8 type) {
    if (AtkType != type) {
        u8 oldType = AtkType;
        AtkType = type;
        if (!CanUseAtkType()) AtkType = oldType;
        else {
            TroubadourStop;
            UnsetFlag(COMBATENT_MEDIC);
            UnsetFlag(COMBATENT_HERBS);
            Targets_Start(&gCombatP->substruct2[0], this);
            ShowWeaponSheild();
            EndTurn();
        }
    }
}

// Face cell (x, y) (one of the 8 compass directions).
void CombatEntity::FaceCell(u8 x, u8 y) {
    s8 dx = x - GetCoordXU8();
    s8 dy = y - GetCoordYU8();
    if (dx == 0 && dy == 0) return;
    s8 dir;
    if (dx < 0) {
        dir = 7;
        if (dy >= 0) {
            dir = 5;
            if (dy <= 0) dir = 6;
        }
    }
    else if (dx > 0) {
        dir = 1;
        if (dy >= 0) {
            dir = 3;
            if (dy <= 0) dir = 2;
        }
    }
    else {
        if (dy < 0) {
            facingInd = 0;
            return;
        }
        dir = 4;
    }
    facingInd = dir;
}

// Face compass direction `dir` and update who can be targeted.
void CombatEntity::FaceDirection(u8 dir) {
    facingInd = dir;
    SetCardinalFacing(dir);
    Targets_Start(&gCombatP->substruct2[0], this);
    Targets_Start(&gCombatP->substruct2[1], this);
    TurnActorToFacing();
}

// End the fighter's turn: clean up the spell, flasks and markers, and
// move on to the next fighter.
void CombatEntity::EndTurn() {
    clear_camera_playerdata_focus();
    CombatAIInfo* ai = aiP;
    if (ai && (ai->flags & AIFlag_08)) CombatAI::ClearEntIndex(ai);
    charSheetP->spellVal = -1;
    UnsetFlag(COMBATENT_CASTING);
    CharSheet* chara = charSheetP;
    if (chara->spellSwitch == 5) {
        // a scroll or wand with no charges left is thrown away
        GearInstance* gear = chara->pItemList->pItem[chara->currSpell];
        if (gear->base.spellCharge->Charges == 0) {
            u16 type = ITEMIDTYPE(gear->base.id);
            if (type == DB_SCROLL || type == DB_WAND) {
                Entity::UnequipGear(chara, chara->currSpell);
                charSheetP->spellSwitch = 0;
            }
        }
    }
    gGlobals.combatBytes[0] = CombatState_1;
    Combat_SetHideMarkers(0);
    if (!Entity::isDead(charSheetP) && !Flag6()) gGlobals.combatActors[index]->ani_type = 0;
    ShowWeaponFlask();
    // a thrown flask is gone
    if (AtkType == ATKT_Potion && item < POTION_HEALING && charSheetP->weapons) PARTY->RemoveWeaponsFrom(index);
    CheckTargetIndex();
    CombatTurn::NextTurn(&gCombatP->turn);
}

// The fighter has fled the battle.
void CombatEntity::Escaped() {
    if (Flag6()) return;
    FREE_FIGHTER_CELLS(this);
    SetFlag(COMBATENT_FLED);
    gCombatP->EntsAlive--;
    if (Flag4()) gCombatP->EnemiesAlive--;
    else gCombatP->partyAlive--;
    ClearSpellEffects();
    Entity::ClearAllPotionEffects(charSheetP);
    GlobalsAidyn* globals = &gGlobals;
    StopFollowingActor(globals->combatActors[index]);
    PotionVisualsStopFollowing(globals->combatActors[index]);
    Actor::DeathFlag(globals->combatActors[index]);
    globals->combatActors[index] = NULL;
    flee_draw_crossbones(charSheetP->ID, index);
}

// Is the time of day bad for `aspect` (lunar by day, solar by night)?
u8 NotAspectBonus(u8 aspect) {
    u8 time = TerrainPointer->partOfDay;
    if (aspect == ASPECT_LUNAR) return time != TIME_NIGHT;
    if (aspect == ASPECT_SOLAR) return time == TIME_NIGHT;
    return false;
}

// Is the time of day bad for the fighter's aspect?
u8 CombatEntity::getNotAspectBonus() { return NotAspectBonus(charSheetP->EXP->GetAspect()); }

// Is the time of day good for the fighter's aspect?
u8 CombatEntity::IsAspectBonus() {
    u8 aspect = charSheetP->EXP->GetAspect();
    u8 time = TerrainPointer->partOfDay;
    if (aspect == ASPECT_NONE) return false;
    if (aspect == ASPECT_LUNAR) return time == TIME_NIGHT;
    if (aspect == ASPECT_SOLAR) return time != TIME_NIGHT;
    return false;
}

// Is the fighter (looking towards the target at cell x, y) placed and
// turned so that `target` faces it? Checked per facing of the target.
u8 CombatEntity::IsFacedByTarget(CombatEntity* target, u8 x, u8 y) {
    u8 myX = GetCoordXU8();
    u8 myY = GetCoordYU8();
    u8 ret;
    // For each facing of the target, the three cells next to it on that side
    // count, each only if the fighter there looks the matching way.
    switch (target->facingInd) {
        case 0:
            ret = (myX < x && y < myY && facingInd == 1) ||
                  (myX == x && y < myY && facingInd == 0) ||
                  (x < myX && y < myY && facingInd == 7);
            break;
        case 1:
            ret = (myX < x && myY == y && facingInd == 2) ||
                  (myX < x && y < myY && facingInd == 1) ||
                  (myX == x && y < myY && facingInd == 0);
            break;
        case 2:
            ret = (myX < x && myY < y && facingInd == 3) ||
                  (myX < x && myY == y && facingInd == 2) ||
                  (myX < x && y < myY && facingInd == 1);
            break;
        case 3:
            ret = (myX < x && myY < y && facingInd == 3) ||
                  (myX == x && myY < y && facingInd == 4) ||
                  (myX < x && myY == y && facingInd == 2);
            break;
        case 4:
            ret = (myX < x && myY < y && facingInd == 3) ||
                  (myX == x && myY < y && facingInd == 4) ||
                  (x < myX && myY < y && facingInd == 5);
            break;
        case 5:
            ret = (x < myX && myY == y && facingInd == 6) ||
                  (x < myX && myY < y && facingInd == 5) ||
                  (myX == x && myY < y && facingInd == 4);
            break;
        case 6:
            ret = (x < myX && y < myY && facingInd == 7) ||
                  (x < myX && myY == y && facingInd == 6) ||
                  (x < myX && myY < y && facingInd == 5);
            break;
        case 7:
            ret = (x < myX && y < myY && facingInd == 7) ||
                  (myX == x && y < myY && facingInd == 0) ||
                  (x < myX && myY == y && facingInd == 6);
            break;
        default:
            return false;
    }
    return ret;
}

// Is `element` a magical element (not physical, cutting, smashing or holy)?
u8 CombatEntity::isMagicElement(u8 element) {
    switch (element) {
        case ELEMENT_NONE:
        case ELEMENT_PHYSICAL:
        case ELEMENT_CUTTING:
        case ELEMENT_SMASHING:
        case ELEMENT_HOLY:
            return false;
        case ELEMENT_EARTH:
        case ELEMENT_SOLAR:
        case ELEMENT_NECROMANCY:
        case ELEMENT_FIRE:
        case ELEMENT_LUNAR:
        case ELEMENT_NAMING:
        case ELEMENT_WATER:
        case ELEMENT_MAGIC:
        case ELEMENT_AIR:
        case ELEMENT_STAR:
        case ELEMENT_ELEMENTAL:
        case ELEMENT_CHAOS:
            return true;
        default:
            return false;
    }
}

// Does a resistance to `resisted` cover an attack of element `element`?
u8 CombatEntity::DoesElementResist(u8 element, u8 resisted) {
    if (resisted == ELEMENT_NONE) return false;
    if (element == resisted) return true;
    switch (resisted) {
        case ELEMENT_PHYSICAL:
            // covers cutting and smashing too
            if (element == ELEMENT_CUTTING) return true;
            if (element == ELEMENT_SMASHING) return true;
            break;
        case ELEMENT_MAGIC:
            return isMagicElement(element);
    }
    return false;
}

// Multiply all resistances (own, armor, weapon, gear) against `element`
// into *multiplier. True if any applied.
u8 CombatEntity::CalcGearResist(u8 element, float* multiplier) {
    float factor = 1.0f;
    u8 found = false;
    u8 i;
    for (i = 0; i < 2; i++) {
        if (DoesElementResist(element, resists[i].element)) {
            found = true;
            factor *= resists[i].percent;
        }
        ArmorInstance* armor = charSheetP->armor[i];
        if (armor && armor->resist && DoesElementResist(element, armor->resist->element)) {
            found = true;
            factor *= armor->resist->percent;
        }
    }
    WeaponInstance* weapon = charSheetP->weapons;
    if (weapon && weapon->resist && DoesElementResist(element, weapon->resist->element)) {
        found = true;
        factor *= weapon->resist->percent;
    }
    CharGear* gear = charSheetP->pItemList;
    for (i = 0; i < gear->maxItems; i++) {   // PORT (U13, sweep 3 A-01): every slot (a gap hid the last piece)
        GearInstance* item = gear->pItem[i];
        if (item && item->resist && DoesElementResist(element, item->resist->element)) {
            found = true;
            factor *= item->resist->percent;
        }
    }
    *multiplier = factor;
    return found;
}

// Does a resistance to element `element` help against `spell`?
u8 CombatEntity::CanResistSpell(SpellInstance* spell, u8 element) {
    u8 spellIndex = GETINDEX(spell->base.id);
    u8 resists;
    u8 other;
    switch (element) {
        case ELEMENT_MAGIC:
            return true;
        case ELEMENT_SOLAR:
            return spell->aspect_flag >> 1 & 1;
        case ELEMENT_LUNAR:
            return spell->aspect_flag & 1;
        case ELEMENT_NAMING:
            return spell->school == SCHOOL_Naming;
        case ELEMENT_NECROMANCY:
            return spell->school == SCHOOL_Necromancy;
        case ELEMENT_STAR:
            return spell->school == SCHOOL_Star;
        case ELEMENT_ELEMENTAL:
            return spell->school == SCHOOL_Elemental;
        case ELEMENT_CHAOS:
            return spell->school == SCHOOL_Chaos;
        case ELEMENT_EARTH:
            return spellIndex == SpellInd_EarthSmite;
        case ELEMENT_AIR:
            return spellIndex == SpellInd_Wind;
        case ELEMENT_FIRE:
            resists = false;
            if (spellIndex == SpellInd_DragonFlames) goto yes;
            other = SpellInd_Fireball;
            goto check;
        case ELEMENT_WATER:
            resists = false;
            if (spellIndex == SpellInd_Lightning) goto yes;
            other = SpellInd_FrozenDoom;
        check:
            if (spellIndex == other) {
            yes:
                resists = true;
            }
            return resists;
        case ELEMENT_NONE:
        case ELEMENT_PHYSICAL:
        case ELEMENT_CUTTING:
        case ELEMENT_SMASHING:
        case ELEMENT_HOLY:
        default:
            return false;
    }
}

// Multiply all resistances (own, armor, weapon, gear) against `spell` into
// *multiplier. True if any applied.
u8 CombatEntity::MagicResistChecks(SpellInstance* spell, float* multiplier) {
    float factor = 1.0f;
    u8 found = false;
    u8 i;
    for (i = 0; i < 2; i++) {
        if (CanResistSpell(spell, resists[i].element)) {
            found = true;
            factor *= resists[i].percent;
        }
        ArmorInstance* armor = charSheetP->armor[i];
        if (armor && armor->resist && CanResistSpell(spell, armor->resist->element)) {
            found = true;
            factor *= armor->resist->percent;
        }
    }
    WeaponInstance* weapon = charSheetP->weapons;
    if (weapon && weapon->resist && CanResistSpell(spell, weapon->resist->element)) {
        found = true;
        factor *= weapon->resist->percent;
    }
    CharGear* gear = charSheetP->pItemList;
    for (i = 0; i < gear->maxItems; i++) {   // PORT (U13, sweep 3 A-01): every slot (a gap hid the last piece)
        GearInstance* item = gear->pItem[i];
        if (item && item->resist && CanResistSpell(spell, item->resist->element)) {
            found = true;
            factor *= item->resist->percent;
        }
    }
    *multiplier = factor;
    return found;
}

// The protection from a "Vs <school>" spell against `cast` (6 per level).
u32 CombatEntity::CheckVSMagic(SpellInstance* cast) {
    u8 protections[5][2] = {{SpellInd_VsElemental, SCHOOL_Elemental},
                            {SpellInd_VsNaming, SCHOOL_Naming},
                            {SpellInd_VsNecromancy, SCHOOL_Necromancy},
                            {SpellInd_VsStar, SCHOOL_Star},
                            {0xFF, 0xFF}};
    STACK_PAD(protections);
    for (u32 i = 0; i < MAGIC_FXMAX; i++) {
        Temp_enchant* effect = charSheetP->effects[i];
        if (effect && protections[0][0] != 0xFF) {
            u8 index = effect->index;
            u32 row = 0;
            do {
                if (protections[row][0] == index && protections[row][1] == cast->school)
                    return (u8)(effect->lv * 6);
                row++;
            } while (protections[row][0] != 0xFF);
        }
    }
    return 0;
}

// Strength needed for each step of the throwing range (8 steps).
u8 STR_Steps[8];  // PORT: was extern (N64 data block). initial values from ROM 0xE1870, filled at start-up (port/data_image.h) (size from the N64 layout)

// How many steps of strength the fighter has (0-8).
u32 CombatEntity::GetSTRSteps() {
    u8 steps = 0;
    while (steps < 8) {
        if (CharStats::getModded(charSheetP->Stats, STAT_STR) <= STR_Steps[steps]) break;
        steps++;
    }
    return steps;
}

// The fighter has died.
void CombatEntity::Death() {
    u32 i;
    // petrification ends with death
    for (i = 0; i < MAGIC_FXMAX; i++) {
        Temp_enchant* effect = charSheetP->effects[i];
        if (effect && isPetrify(effect->index)) Entity::ClearSpellEffect(charSheetP, i, this);
    }
    FREE_FIGHTER_CELLS(this);
    gCombatP->EntsAlive--;
    if (ENTITY_ID(Sholeh) == charSheetP->ID) setEventFlag(FLAG_PartySholehDeath, true);
    if (!Flag5()) {
        gCombatP->partyAlive--;
        PARTY->CheckDeaths();
        TroubadourStop;
    }
    else {
        gCombatP->EnemiesAlive--;
        if (!gCombatP->firstKill) {
            gCombatP->firstKill = true;
            for (i = 0; i < gCombatP->EntCount; i++) {
                CombatEntity* ent = gCombatP->combatEnts[i];
                if (ent && ent == this && ent->Flag4() && ent->aiP) ent->aiP->flags |= AIFlag_02;
            }
        }
    }
}

// Is the fighter petrified (or under another petrify effect)?
u8 CombatEntity::HasPetrifyEffect() {
    for (u8 i = 0; i < MAGIC_FXMAX; i++) {
        if (charSheetP->effects[i] && isPetrify(charSheetP->effects[i]->index)) return true;
    }
    return false;
}

// The chance (in %) to hit `target` (at cell x, y) with a melee weapon.
s16 CombatEntity::AttackCalc1(CombatEntity* target, u8 x, u8 y, s32 backstab) {
    CharSheet* chara = charSheetP;
    CharStats_s* stats = chara->Stats;
    CharStats_s* targetStats = target->charSheetP->Stats;
    CharSkills* skills = chara->Skills;
    WeaponInstance* weapon = chara->weapons;
    // the attacker: strength, endurance and level, the weapon's hit bonus
    // and the weapon and Warrior skills
    s16 chance = CharStats::getModded(stats, STAT_STR) + CharStats::getModded(stats, STAT_END) +
                 CharStats::getBase(stats, STAT_LV);
    u8 hit = weapon->hit;  // (read before the skill calls, as in the ROM)
    chance += hit + skills->getModdedWeapon(weapon->weaponType) * 6 + skills->getModdedSkill(SKILL_Warrior) * 2;
    // the defender: dexterity, level and blocking (none when petrified)
    u8 petrified = target->HasPetrifyEffect();
    u8 dex = petrified ? 0 : CharStats::getModded(targetStats, STAT_DEX);
    s32 block = petrified ? 0 : target->GetBlock();
    chance = TheifBackstabMod(chance - (dex * 2 + CharStats::getBase(targetStats, STAT_LV) + block), backstab, 1, 20);
    if (CharStats::getModded(targetStats, STAT_STAM) == 0) chance *= 1.15f;  // a tired target
    s32 height = HeightDifference(&gCombatP->substruct, x, y, GetCoordXU8(), GetCoordYU8());
    chance = height * 0.05f * chance + chance;  // higher ground
    if (CharStats::getModded(stats, STAT_STAM) == 0) chance *= 0.8f;  // a tired attacker
    if (TerrainPointer->partOfDay == TIME_NIGHT) chance *= 0.9f;
    chance = TroubadorMod(AspectMulti(chance));
    return chance < 5 ? 5 : chance;
}


// The roll needed against a skill check: rolls above the lower of the
// skill and a fifth of the chance always count; others lose 1-100.
s16 CombatEntity::SkillCheckFloat(s16 roll, s16 chance, u8 skill) {
    s8 level = charSheetP->Skills->getModdedSkill(skill);
    float limit = chance * 0.2f;
    if ((level < limit ? level : limit) < roll) return roll;
    return roll - (u8)RollD(1, 100);
}

// A small chance (chance / 10 %) to learn from using weapon `weapon`.
void CombatEntity::WeaponSkillUpChance(u8 chance, u8 weapon) {
    chance = chance * 0.1f;
    if (chance >= RollD(1, 100)) charSheetP->Skills->AddToBaseWeapon(weapon, 1);
}

// Apply `target`'s resistances against `element` to `damage`. A target hit by
// an element it is weak to gets angry (AI flags).
s16 CombatEntity::CalcAttackResist(CombatEntity* target, s16 damage, u8 element) {
    float multiplier = 0.0f;
    if (!target->CalcGearResist(element, &multiplier)) return damage;
    damage = damage * multiplier;
    if (multiplier != 0.0f) damage = damage < 1 ? 1 : damage;  // never 0 unless immune
    if (multiplier <= 1.0f) return damage;
    CombatAIInfo* ai = target->aiP;
    if (ai && (ai->flags & AIFlag_08)) ai->flags |= AIFlag_10 | AIFlag_02;
    return damage;
}

// Extra damage from the weapon's enchantment spell (0 if none works).
u16 CombatEntity::UseWeaponEnchantment(CombatEntity* target) {
    WeaponInstance* weapon = charSheetP->weapons;
    if (!weapon || !weapon->enchantment) return 0;
    SpellInstance spell;
    STACK_PAD(spell);
    TempSpell::Init(&spell, IDSpell(SpellList[weapon->enchantment->index]), weapon->enchantment->lv);
    u16 damage = 0;
    if (SpellEffectsTarget(target, &spell)) {
        damage = MagicDamageResistCalc(target, &spell, true);
        if (damage == (u16)-3) damage = 0;
        if (damage == (u16)-1) damage = 0;
        if (damage == (u16)-2) damage = 0;
    }
    spell.base.RemoveStatSpell();
    return damage;
}

// A weapon attack on `target`: roll to hit, print the result and return the
// damage.
// PORT: a blow or a flask on a target immune to it does 0 damage. "<target> is immune: no damage." (Jeremy, 2026-11-24:
// one wording for both). U13 (sweep 3 A-07): for a weapon the ROM printed the dodge text (the port's first line, after
// the game's own "<attacker> attacks <target>", was "<target> is unharmed."); U40: for a fire flask its 1-HP line
// ("<target> loses 1 hit point").
static void PortPrintImmune(CombatEntity* target) {
    Gsprintf("%s is immune: no damage.", target->charSheetP->name);
    Port_BattleTextHit(target, 0, gGlobals.text);   // PORT (U36, Q38): BATTLE TEXT
    print_combat_textbox(gCombatP, gGlobals.text, 0);
}

u16 CombatEntity::CalculateWeaponAttack(CombatEntity* target) {
    WeaponInstance* weapon = charSheetP->weapons;
    if (!weapon) return 0;
    u8 x = target->GetCoordXU8();
    u8 y = target->GetCoordYU8();
    CharSkills* skills = charSheetP->Skills;
    u8 backstab = CheckBackstab(target);
    s16 chance = AttackCalc1(target, x, y, backstab);
    s16 roll = RollD(1, 100);
    s16 damage = SkillCheckFloat(roll, chance, SKILL_Warrior);
    s16 result = damage;  // written this way to match the original: one variable first holds the result, then the damage
    u8 critical = roll != result;
    Port_BattleTextAttack(this, target, PORT_BT_MELEE, chance, roll, result, critical, backstab);   // PORT (U36, Q38)
    // practice helps less the better the fighter already is
    u8 weaponLevel = skills->getModdedWeapon(weapon->weaponType);
    u8 practice;
    if (weaponLevel < 6) practice = (8 - weaponLevel) * (8 - weaponLevel);
    else practice = 5;
    if (result >= chance) {
        WeaponSkillUpChance(practice >> 1, weapon->weaponType);
        PrintEvade(target);
        return 0;
    }
    damage = STRTheifCheck(chance, result, target, 1, backstab);
    WeaponSkillUpChance(practice, weapon->weaponType);
    if (critical) CSprintf(XCritsY, charSheetP->name, target->charSheetP->name);
    else CSprintf(XAttacksY, charSheetP->name, target->charSheetP->name);
    copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
    print_combat_textbox(gCombatP, gGlobals.text, 0);
    if (damage) PrintDamage(target, damage);
    else PortPrintImmune(target);   // PORT (U13, A-07): only an immunity gives 0 here (else at least 1)
    return damage;
}

// The damage of a hit: weapon dice (more with strength), the hit margin,
// level, the target's protection, a Thief's backstab, resistances and the
// weapon's enchantment.
u16 CombatEntity::STRTheifCheck(s16 chance, s16 result, CombatEntity* target, s32 diceMulti, s32 backstab) {
    s16 margin = chance - result;
    CharSheet* chara = charSheetP;
    WeaponInstance* weapon = chara->weapons;
    CharStats_s* stats = chara->Stats;
    CharSkills* skills = chara->Skills;
    u8 element = weapon->element;
    u8 dice = weapon->damage;
    // (the damage reuses `result`, as in the ROM)
    result = RollD(dice + GetSTRSteps() * diceMulti, 6);
    u8 protection = target->GetSheildProtection(backstab);
    s16 beforeArmor = result + gSkillCheck(margin) + CharStats::getBase(stats, STAT_LV);   // PORT (U36): BATTLE TEXT's
    result = beforeArmor - protection;   // (as shipped: the same sum, the protection read once)
    s32 thiefBonus = skills->getModdedSkill(SKILL_Theif) * 2;  // (its own int local: the ROM doubles the skill, not backstab)
    result += thiefBonus * backstab;
    s16 beforeResist = result < 1 ? 1 : result;
    result = CalcAttackResist(target, beforeResist, element);
    result = result < 0 ? 0 : result;
    u16 enchantment = UseWeaponEnchantment(target);
    Port_BattleTextDamage(beforeArmor, protection, beforeResist, result, enchantment);   // PORT (U36, Q38)
    return enchantment + result;
}

// The troubadour's song: helps the party and hinders the enemies.
s16 CombatEntity::TroubadorMod(s16 value) {
    if (!gCombatP->TroubadorLV) return value;
    float song = gCombatP->TroubadorLV * 0.01f;
    if (Flag4()) song = 0.95f - song;
    else song += 1.05f;
    return value * song;
}

// Lunar and solar fighters are weaker by day / night and stronger at their time.
s16 CombatEntity::AspectMulti(s16 value) {
    if (getNotAspectBonus()) return value * 0.75f;
    if (IsAspectBonus()) return value * 1.25f;
    return value;
}


// Weather and darkness penalties for ranged attacks (`dist` cells away).
s16 CombatEntity::NightCheck(s16 value, s16 stormPenalty, s16 fogPenalty, s16 nightPenalty, u16 dist) {
    s16 far = dist - 5;
    if (TerrainPointer->partOfDay == TIME_NIGHT) value -= nightPenalty;
    u8 wind = TerrainPointer->windByte;
    if (wind == WIND_STORM) {
        value -= stormPenalty;
        if (dist >= 7) value -= far;
        return value;
    }
    if (wind == WIND_FOG) {
        value -= fogPenalty;
        if (dist >= 7) value -= far;
        return value;
    }
    return value;
}

// Add `uphill` or `downhill` to `value` when the fighter stands higher or
// lower than cell (x, y).
s16 CombatEntity::Unk8006bfc0(s16 value, u8 x, u8 y, s16 downhill, s16 uphill) {
    s32 height = HeightDifference(&gCombatP->substruct, GetCoordXU8(), GetCoordYU8(), x, y);
    if (height == 0) return value;
    s16 bonus[2];
    STACK_PAD(bonus);
    bonus[0] = uphill;
    bonus[1] = downhill;
    s16 add = bonus[height < 0];
    return value + add;
}

// Add the backstab bonus and the Thief skill (times `factor` x 10) to `chance`.
s16 CombatEntity::TheifBackstabMod(s16 chance, s32 backstab, s32 factor, s16 bonus) {
    s16 total = chance + bonus * backstab;
    s32 skill = charSheetP->Skills->getModdedSkill(SKILL_Theif);
    s32 scale = factor * 10;
    // PORT (N4): as shipped the skill's bonus comes from any side, against the skill's description ("from behind");
    // THIEF HIT BONUS: FROM BEHIND ties it to the backstab, as the damage bonus is
    if (Port_Enhanced(PORT_ENH_THIEF_HIT) && !backstab) return total;
    return total + skill * scale;
}

// The chance (in %) to hit `target` (at cell x, y) with a ranged weapon.
s16 CombatEntity::CalculateAttackAccuracy(CombatEntity* target, u8 x, u8 y, s32 backstab) {
    CharStats_s* stats = charSheetP->Stats;
    CharStats_s* targetStats = target->charSheetP->Stats;
    WeaponInstance* weapon = charSheetP->weapons;
    CharSkills* skills = charSheetP->Skills;
    u8 weaponType = weapon->weaponType;
    u8 dist = Get2DProximity(target);
    // the archer: intelligence, dexterity and level, the hit bonus of the
    // weapon, and the weapon and Warrior skills
    s16 accuracy = CharStats::getModded(stats, STAT_INT) + CharStats::getModded(stats, STAT_DEX) +
                   CharStats::getBase(stats, STAT_LV);
    u8 hit = weapon->hit;  // (read before the skill calls, as in the ROM)
    accuracy += hit + skills->getModdedWeapon(weaponType) * 6 + skills->getModdedSkill(SKILL_Warrior) * 2;
    if (dist >= 7) accuracy -= dist - 5;  // far away
    // the target: level, dexterity and blocking (none when petrified)
    accuracy -= CharStats::getBase(targetStats, STAT_LV);
    if (!target->HasPetrifyEffect()) {
        accuracy -= CharStats::getModded(targetStats, STAT_DEX) * 2;
        accuracy -= target->GetBlock();
    }
    accuracy = TheifBackstabMod(accuracy, backstab, 0, 20);
    if (target->numMoves == 0) accuracy *= 1.2f;  // a target standing still
    if (CharStats::getModded(targetStats, STAT_STAM) == 0) accuracy *= 1.15f;
    s32 height = HeightDifference(&gCombatP->substruct, x, y, GetCoordXU8(), GetCoordYU8());
    accuracy = accuracy * (height * 0.05f + 1.0f);  // higher ground
    if (CharStats::getModded(stats, STAT_STAM) == 0) accuracy *= 0.9f;
    accuracy = accuracy * (1.0f - TerrainPointer->PrecipScale * 0.3f);  // rain and snow
    if (TerrainPointer->partOfDay == TIME_NIGHT) accuracy *= 0.7f;
    if (target->numMoves) accuracy *= 0.8f;  // a moving target
    accuracy = TroubadorMod(AspectMulti(accuracy));
    return accuracy < 5 ? 5 : accuracy;
}

// A ranged attack on `target`: roll to hit, print the result and return the
// damage.
u16 CombatEntity::WeaponAttack(CombatEntity* target) {
    u8 x = target->GetCoordXU8();
    u8 y = target->GetCoordYU8();
    CharSkills* skills = charSheetP->Skills;
    u8 weaponType = charSheetP->weapons->weaponType;
    u8 backstab = CheckBackstab(target);   // (PORT (U36): kept for BATTLE TEXT; the same call, once, as shipped)
    s16 chance = CalculateAttackAccuracy(target, x, y, backstab);
    s16 roll = RollD(1, 100);
    s16 result = SkillCheckFloat(roll, chance, SKILL_Warrior);
    u8 critical = roll != result;
    Port_BattleTextAttack(this, target, PORT_BT_RANGED, chance, roll, result, critical, backstab);   // PORT (U36, Q38)
    u8 weaponLevel = skills->getModdedWeapon(weaponType);
    u8 practice;
    if (weaponLevel < 6) practice = (8 - weaponLevel) * (8 - weaponLevel);
    else practice = 5;
    if (result >= chance) {
        WeaponSkillUpChance(practice >> 1, weaponType);
        PrintSwingAndMiss(target);
        return 0;
    }
    result = STRTheifCheck(chance, result, target, 0, 0);
    s16 damage = result;  // written this way to match the original: the damage goes through result first
    CharSheet* targetSheet = target->charSheetP;
    if (critical) CSprintf(XCritsY, charSheetP->name, targetSheet->name);
    else CSprintf(XAttacksY, charSheetP->name, targetSheet->name);
    copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
    print_combat_textbox(gCombatP, gGlobals.text, 0);
    if (damage) PrintDamage(target, damage);
    else PortPrintImmune(target);   // PORT (U13, A-07): only an immunity gives 0 here
    WeaponSkillUpChance(practice, weaponType);
    return damage;
}

// Is spell `index` one of the four "Dispel <school>" spells?
u8 isDispelMagic(u8 index) {
    u8 dispels[5] = {SpellInd_DispelElemental, SpellInd_DispelNaming, SpellInd_DispelNecro, SpellInd_DispelStar, 0xFF};
    STACK_PAD(dispels);
    for (u8 i = 0; dispels[i] != 0xFF; i++) {
        if (dispels[i] == index) return true;
    }
    return false;
}

// Can `spell` be cast on `target` now? If not, say why (unless `quiet`).
u8 CombatEntity::GetSpellError(CombatEntity* target, SpellInstance* spell, s32 quiet) {
    if (spell->target == MTarget_Field) {
        if (!quiet) {
            Gsprintf(ComString(SpellCant));
            copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
            print_combat_textbox(gCombatP, gGlobals.text, 0);
        }
        charSheetP->spellVal = -2;
        return false;
    }
    u8 error = Entity::CheckSpellSpecial(target->charSheetP, spell);
    if (error) {
        PrintSpellError(target, error, quiet);
        return false;
    }
    error = Entity::CheckSpellTimeOfDay(charSheetP, spell);
    if (error) {
        PrintSpellError(target, error, quiet);
        return false;
    }
    return true;
}

// Show why the spell failed, and drop it.
void CombatEntity::PrintSpellFailCause(char* message) {
    copy_string_to_combat_textbox(gCombatP, message, 0);
    print_combat_textbox(gCombatP, message, 0);
    charSheetP->spellVal = -2;
    charSheetP->spellSwitch = 0;
    clear_combat_substruc2(&gCombatP->substruct2[1]);
}

// "<caster> casts <spell>", "<spell> cast on <target>".
void CombatEntity::PrintSpellCast(CombatEntity* target, SpellInstance* spell) {
    CSprintf(SpellXCastsY, charSheetP->name, spell->base.name);
    copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
    CSprintf(SpellXCastOnY, spell->base.name, target->charSheetP->name);
    print_combat_textbox(gCombatP, gGlobals.text, 0);
    Port_SpellNotesAppend(gCombatP->textboxes[1]);   // PORT (N5): "weakened" / the resistances
}

// "<caster> fails to cast the spell".
void CombatEntity::PrintSpellFail(SpellInstance* unused) {
    CSprintf(SpellFail, charSheetP->name);
    copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
    print_combat_textbox(gCombatP, gGlobals.text, 0);
}

// "<caster> casts <spell>", "<target> resists the spell".
// PORT (N5): `reason` (SPELL DETAILS) replaces the resist line when given.
void CombatEntity::PrintSpellResist(CombatEntity* target, SpellInstance* spell, const char* reason) {
    CSprintf(SpellXCastsY, charSheetP->name, spell->base.name);
    copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
    if (reason) N64strcpy(gGlobals.text, (char*)reason);
    else CSprintf(SpellResist, target->charSheetP->name);
    print_combat_textbox(gCombatP, gGlobals.text, 0);
}

// Show spell error `error` (unless `quiet`).
void CombatEntity::PrintSpellError(CombatEntity* target, s32 error, s32 quiet) {
    if (!quiet) {
        CSprintf(X, Spell_error_labels[error]);
        copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
        print_combat_textbox(gCombatP, gGlobals.text, 0);
    }
}

// Is spell `index` a control spell?
u8 CombatEntity::IsControlMagic(u8 index) {
    u8 controls[5] = {SpellInd_ControlElem, SpellInd_Charming, SpellInd_ControlMarquis, SpellInd_ControlZombies, 0xFF};
    STACK_PAD(controls);
    for (int i = 0; controls[i] != 0xFF; i++) {
        if (controls[i] == index) return true;
    }
    return false;
}

// The spells that petrify (Wall of Bones, Frozen Doom, Web of Starlight).
u8 petrify_spells[8];  // PORT: was extern (N64 data block). initial values from ROM 0xE1878, filled at start-up (port/data_image.h) (size from the N64 layout)

// Is spell `index` a petrifying spell?
u8 CombatEntity::isPetrify(u8 index) {
    for (u8 i = 0; petrify_spells[i] != 0xFF; i++) {
        if (petrify_spells[i] == index) return true;
    }
    return false;
}

// Control and petrify spells fail when 3 or more enemies still stand
// (except in fight 12).
u8 CombatEntity::IsControlSpellBlocked(CombatEntity* target, SpellInstance* spell) {
    if (gCombatP->enemy_index == 12) return true;
    u32 standing = 0;
    for (u32 i = gCombatP->partyCount; i < gCombatP->EntCount; i++) {
        CombatEntity* ent = gCombatP->combatEnts[i];
        if (ent && !Entity::isDead(ent->charSheetP) && (!ent->Flag4() || ent->HasPetrifyEffect())) standing++;
    }
    if (standing < 3) return true;
    PrintSpellResist(target, spell, Port_SpellCapText(target->charSheetP->name, standing));   // PORT (N5)
    return false;
}

// Check a control or petrify spell (see IsControlSpellBlocked); others always work.
u8 CombatEntity::ControlPetrifyCheck(CombatEntity* target, SpellInstance* spell, u8 index) {
    if (IsControlMagic(index) || isPetrify(index)) {
        if (!Flag4()) return IsControlSpellBlocked(target, spell);
    }
    return true;
}

// Check a petrify spell (see IsControlSpellBlocked); others always work.
u8 CombatEntity::CheckForPetrify(CombatEntity* target, SpellInstance* spell, u8 index) {
    if (!isPetrify(index)) return true;
    return IsControlSpellBlocked(target, spell);
}

// Use up the spell's ingredient (party members only). False if missing.
u8 CombatEntity::CheckSpellIngredient(SpellInstance* spell) {
    if (Flag5()) return true;
    if (aiP) return true;
    if (!spell->cost) return true;
    if (PARTY->Inventory->TakeItem(TempSpell::GetIngredient(spell), 1)) return true;
    PrintSpellFailCause(ComString(SpellFailComponent));
    return false;
}

// The chance (in %) to cast a spell of wizard level `wizard`: intelligence,
// level and the moon (lunar casters) or the time of day.
s16 CombatEntity::AspectMulti_check(u8 wizard) {
    CharStats_s* stats = charSheetP->Stats;
    s32 intelligence = CharStats::getModded(stats, STAT_INT);
    s32 level = CharStats::getBase(stats, STAT_LV);
    float moonMod[4] = {0.5f, 0.75f, 1.25f, 1.5f};
    STACK_PAD(moonMod);
    float dayMod[5] = {0.75f, 1.25f, 1.25f, 0.75f, 0.75f};
    STACK_PAD(dayMod);
    u16 chance = intelligence * 4 + wizard * 6 + level;
    // (the scaling is written in both branches: that keeps the ROM's 16-bit trim of chance)
    const char* timeWord;   // PORT (N5)
    float timeMult;
    if (charSheetP->EXP->GetAspect() == ASPECT_LUNAR) {
        timeWord = "moon";
        timeMult = moonMod[TerrainPointer->moonPhases];
        chance = (s32)(chance * moonMod[TerrainPointer->moonPhases]);
    } else {
        static const char* const kDayWords[5] = { "morning", "midday", "afternoon", "evening", "night" };   // TIME_OF_DAY
        timeWord = TerrainPointer->partOfDay < 5 ? kDayWords[TerrainPointer->partOfDay] : "day";
        timeMult = dayMod[TerrainPointer->partOfDay];
        chance = (s32)(chance * dayMod[TerrainPointer->partOfDay]);
    }
    s32 result = TroubadorMod(chance);
    if ((u16)result < 5) result = 5;  // (an unsigned 16-bit test in the ROM)
    Port_SpellChanceParts(intelligence, wizard, level, timeWord, timeMult, chance ? (float)result / chance : 1.0f, result);   // PORT (N5)
    return result;
}

// After the casting roll: on success store the spell's power, on failure
// give back the ingredient. Either way the spell may get better (level up).
u8 CombatEntity::SpellIngredientCheck(SpellInstance* spell, s16 result, s16 chance) {
    u8 success = false;
    u8 learn = spell->level;
    if (learn >= 4) learn = 3;
    else learn = (5 - learn) * (5 - learn);
    if (result < chance) {
        charSheetP->spellVal = gSkillCheck(chance - result);
        success = true;
        Port_SpellCastRoll(charSheetP->name, chance, result, charSheetP->spellVal, charSheetP->Skills->getModdedSkill(SKILL_Wizard));   // PORT (N5): the log
    }
    else {
        if (!Flag5() && spell->cost) PARTY->Inventory->AddItem(TempSpell::GetIngredient(spell), 1);
        // PORT (N5): SPELL DETAILS says the roll and the chance's parts
        const char* why = Port_SpellFailText(charSheetP->name, chance, result, spell->level, charSheetP->Skills->getModdedSkill(SKILL_Wizard));
        if (why) {
            copy_string_to_combat_textbox(gCombatP, (char*)why, 0);
            print_combat_textbox(gCombatP, (char*)why, 0);
        } else PrintSpellFail(spell);
        learn >>= 1;
        charSheetP->spellVal = -1;
    }
    learn = learn * 0.1f;
    if (learn >= RollD(1, 100)) {
        s32 newLevel = spell->level + 1;
        if (newLevel > 10) newLevel = 10;
        spell->level = newLevel;
    }
    return success;
}

// Try to cast `spell` from the spell book: ingredient, stamina, then the
// casting roll. True if it worked.
u8 CombatEntity::CheckSpellWizard(CombatEntity* target, SpellInstance* spell, s32 fixedLevel) {
    u8 level;
    if (fixedLevel) level = spell->level;
    else level = Entity::CheckSpellWizard(charSheetP, spell);
    if (!CheckSpellIngredient(spell)) return false;
    if (!Entity::TestEquipStamina(charSheetP, Entity::SpellStaminaSubtract(charSheetP, spell, level))) {
        PrintSpellFailCause(ComString(SpellFailTired));
        return false;
    }
    s16 chance = AspectMulti_check(level);
    s16 result = SkillCheckFloat(RollD(1, 100), chance, SKILL_Wizard);
    return SpellIngredientCheck(spell, result, chance);
}

// Start casting: from the spell book, or use a charge of a scroll or wand.
// True if the fighter is now casting.
u8 CombatEntity::UseSpellCharge(CombatEntity* target, SpellInstance* spell, s32 fixedLevel) {
    u8 fromBook = charSheetP->spellSwitch == 1;
    if (Flag0()) return true;
    if (!fixedLevel) {
        if (fromBook) {
            if (!CheckSpellWizard(target, spell, false)) return false;
            goto casting;
        }
        if (!Entity::GetSpellCharges(charSheetP)) {
            const char* why = Port_SpellNoChargesText(charSheetP->name);   // PORT (N5)
            if (why) N64strcpy(gGlobals.text, (char*)why);
            else CSprintf(SpellFail, charSheetP->name);
            copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
            print_combat_textbox(gCombatP, gGlobals.text, 0);
            charSheetP->spellVal = -2;
            charSheetP->spellSwitch = 0;
            clear_combat_substruc2(&gCombatP->substruct2[1]);
            return false;
        }
        Entity::DecSpellCharge(charSheetP);
    }
    charSheetP->spellVal = gSkillCheck(RollD(1, 100));
casting:
    SetFlag(COMBATENT_CASTING);
    return true;
}

// Can `target` try to resist `spell` (a hostile spell)?
u8 CombatEntity::MagicCheck(SpellInstance* spell, CombatEntity* target) {
    u8 index = GETINDEX(spell->base.id);
    if (index == SpellInd_WallOfBones && target->charSheetP->ID == ENTITY_ID(Marquis)) return false;
    if (isDispelMagic(index)) return false;
    if (index == SpellInd_Teleportation) return false;
    if (spell->target == MTarget_Enemy) return true;
    if (spell->aspect_flag & 0x10) return true;
    if (index != SpellInd_Wind) return false;
    return target->Flag4() != Flag4();
}

// `target` tries to resist `spell` (willpower, endurance, level, "Vs"
// spells, aspects); a Mirror spell soaks up power. False if resisted.
u8 CombatEntity::VSMagic(SpellInstance* spell, CombatEntity* target, u8* power) {
    // no teleporting with the Shadow around
    if (spell->base.id == (DB_SPELL << 8) + SpellList[SpellInd_Teleportation] && (u8)gGlobals.ShadowIndex != 0xFF) {
        PrintSpellFail(spell);
        return false;
    }
    if (!MagicCheck(spell, target)) return true;
    CharStats_s* stats = target->charSheetP->Stats;
    s16 resist = CharStats::getModded(stats, STAT_WIL) * 3 + CharStats::getModded(stats, STAT_END) +
                 CharStats::getBase(stats, STAT_LV);
    u16 vs = target->CheckVSMagic(spell);
    if (vs) resist += vs;
    if ((spell->aspect_flag & 2) || (spell->aspect_flag & 1)) {
        u8 targetAspect = target->charSheetP->EXP->GetAspect();
        u8 myAspect = charSheetP->EXP->GetAspect();
        if (targetAspect != myAspect) resist *= 1.25f;
        else resist *= 0.75f;
    }
    s16 roll = RollD(1, 100);
    if (resist < roll) {
        Port_SpellResistMissed(target->charSheetP->name, resist, roll);   // PORT (N5): the log
        return true;
    }
    s16 resistPercent = resist;   // PORT (N5)
    s16 rolled = roll;
    resist = gSkillCheck(resist - roll);   // now: how much of the spell was resisted
    if (resist < charSheetP->spellVal && target->mirrorVal) {
        roll = charSheetP->spellVal - resist;   // (roll reused for the rest: written this way to match the original)
        if (roll < target->mirrorVal) target->mirrorVal -= roll;
        else target->mirrorVal = 0;
        resist = charSheetP->spellVal;
    }
    if (resist >= charSheetP->spellVal) {
        PrintSpellResist(target, spell, Port_SpellResistText(target->charSheetP->name, resistPercent, rolled, resist, charSheetP->spellVal, vs));   // PORT (N5)
        return false;
    }
    Port_SpellWeakened(*power, resist);   // PORT (N5)
    *power -= resist;
    return true;
}

// Banishing: `target` is banished (its HP are the damage).
s32 CombatEntity::Banish(CombatEntity* target, SpellInstance* spell, u8 unused) {
    PrintSpellCast(target, spell);
    CSprintf(XBanished, target->charSheetP->name);
    copy_to_combat_textbox_2(gCombatP, gGlobals.text, 4);
    return Entity::getHPCurrent(target->charSheetP);
}

// A Dispel spell on `target`.
s32 CombatEntity::DispelMagic(CombatEntity* target, SpellInstance* spell, u8 index, u8 power) {
    if (Entity::DispelMagic(target->charSheetP, target, index, power)) PrintSpellCast(target, spell);
    else {
        CSprintf(SpellXCastsY, charSheetP->name, spell->base.name);
        copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
        CSprintf(XFails, spell->base.name);
        print_combat_textbox(gCombatP, gGlobals.text, 0);
    }
    return -1;
}

// An enchantment: on a friend it lasts `level` x 30 seconds; on an enemy it
// does the spell's damage.
s32 CombatEntity::EnchantAlly(CombatEntity* target, SpellInstance* spell, u8 index, u8 power, u8 level) {
    PrintSpellCast(target, spell);
    if (target->Flag4() != Flag4()) return spell->damage;
    Entity::AllocEnchant(target->charSheetP, index, level, power, level * SECONDS(30), 1);
    return -1;
}

// What `spell` does to `target`: special spells, effects (-1), or the dice
// of damage.
s16 CombatEntity::CalcSpellDamage(SpellInstance* spell, CombatEntity* target, u8 level, u8 power) {
    u8 index = GETINDEX(spell->base.id);
    if (index == SpellInd_Banishing) return Banish(target, spell, SpellInd_Banishing);
    if (isDispelMagic(index)) return DispelMagic(target, spell, index, power);
    if (!ControlPetrifyCheck(target, spell, index) || !CheckForPetrify(target, spell, index)) return 0;
    if (spell->damage == 0 || TempSpell::IsBattleSpell(spell)) {
        target->damage = 0;
        target->Healing = 0;
        u32 duration = level * SECONDS(30);
        Entity::ApplySpellEffect(target->charSheetP, index, level, duration, power, target);
        if (index == SpellInd_tapStamina) Entity::AllocEnchant(charSheetP, SpellInd_tapStamina, level, 0, duration, 0);
        PrintSpellCast(target, spell);
        return -1;
    }
    if (spell->damage == 5) {
        PrintSpellCast(target, spell);
        return level;
    }
    if (index == SpellInd_Wind) return EnchantAlly(target, spell, SpellInd_Wind, power, level);
    PrintSpellCast(target, spell);
    return spell->damage;
}

// Cast `spell` at `target`: -2 if it can't be cast, -1 if resisted, -3 for
// an effect, else the damage.
u16 CombatEntity::MagicDamageResistCalc(CombatEntity* target, SpellInstance* spell, s32 fixedLevel) {
    Port_SpellBegin(charSheetP->name, spell->base.name, target->charSheetP->name);   // PORT (N5)
    if (!GetSpellError(target, spell, fixedLevel)) return -2;
    u8 level;
    if (fixedLevel) level = spell->level;
    else level = Entity::CheckSpellWizard(charSheetP, spell);
    if (!UseSpellCharge(target, spell, fixedLevel)) return -2;
    u8 power = charSheetP->spellVal;
    if (!VSMagic(spell, target, &power)) return -1;
    s16 dice = CalcSpellDamage(spell, target, level, power);
    if (dice < 0) return -3;
    return CalcMagicResist(target, RollD(power + dice, 6), spell);
}

// Apply `target`'s resistances against `spell` to `damage`. A target hit by
// a spell it is weak to gets angry (AI flags).
s16 CombatEntity::CalcMagicResist(CombatEntity* target, s16 damage, SpellInstance* spell) {
    float multiplier = 0.0f;
    if (!target->MagicResistChecks(spell, &multiplier)) return damage;
    Port_SpellMultiplier(multiplier);   // PORT (N5)
    Port_SpellNotesAppend(gCombatP->textboxes[1]);
    damage = damage * multiplier;
    if (multiplier != 0.0f) damage = damage < 1 ? 1 : damage;  // never 0 unless immune
    if (multiplier <= 1.0f) return damage;
    CombatAIInfo* ai = target->aiP;
    if (ai && (ai->flags & AIFlag_08)) ai->flags |= AIFlag_10 | AIFlag_02;
    return damage;
}

// Use up the potion or flask in hand (party members only).
void CombatEntity::SubtractPotion() {
    if (!aiP) {
        PARTY->Inventory->TakeItem((DB_POTION << 8) | item, 1);
        // PORT: a thrown flask stays the attack until it has landed (ThrownWeaponArrived puts the weapon back then).
        // The ROM went back to the weapon here when the flask was the last of its kind: the throw's flight and its
        // burst both ask for a flask in hand, so the last flask of a kind was thrown and nothing happened.
        if (item < POTION_HEALING) return;
        ShowWeaponFlask();
    }
}

// Show potion `potion` working on actor `actorIndex`, and link the visual
// to the character's potion effect.
void AddPotionVisualEffect(u8 actorIndex, u8 potion, CharSheet* chara) {
    playerData* actor = gGlobals.combatActors[actorIndex];
    if (actor) {
        actor->ani_type = AniType_GetBuff;
        u16 visual = InitPotionEffect(actor, potion);
        // find the effect of this potion that has no visual yet
        u32 i = 0;
        PotionEffect* effect = chara->potionEffects[0];
        while (!effect || effect->ID != potion || effect->SpellVisualIndex != 0xFFFF) {
            if (++i >= POTION_FXMAX) return;
            effect = chara->potionEffects[i];
        }
        effect->SpellVisualIndex = visual;
    }
}

// Drink a healing potion: heal `low`-`high` % of the maximum HP.
void CombatEntity::HealByPotion(CombatEntity* target, u16 low, u16 high) {
    s16 healed = Entity::HealByPotion(charSheetP, low, high);
    if (healed == 0) {
        CSprintf(XPotionFail, charSheetP->name);
        copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
        print_combat_textbox(gCombatP, gGlobals.text, 0);
    }
    else {
        AddPotionVisualEffect(index, item, charSheetP);
        PrintHealing(target, healed);
        copy_to_textbox_1(gCombatP);
    }
}

// Drink the potion in hand. False if it is a flask (to be thrown).
// (Each branch prints and returns on its own: written this way to match the original,
// where GCC merges the identical endings into the last branch.)
u8 CombatEntity::UsePotion(CombatEntity* target) {
    u8 potion = item;
    if (potion >= POTION_STRENGTH) {
        // the stat potions last 3 hours
        if (Entity::HasPotionEffect(charSheetP, potion)) CSprintf(XPotionedAlready, charSheetP->name);
        else {
            Entity::ApplyPotionEffect(charSheetP, item, 0, HOURS(3));
            CSprintf(XPotioned, charSheetP->name);
            AddPotionVisualEffect(index, item, charSheetP);
        }
        copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
        print_combat_textbox(gCombatP, gGlobals.text, 0);
        return true;
    }
    else if (potion == POTION_HEALING) {
        HealByPotion(target, 15, 25);
        return true;
    }
    else if (potion == POTION_CURING) {
        HealByPotion(target, 40, 60);
        return true;
    }
    else if (potion == POTION_STAMINA) {
        Entity::StaminaPotion(charSheetP);
        CSprintf(XPotionStamina, charSheetP->name);
        copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
        print_combat_textbox(gCombatP, gGlobals.text, 0);
        AddPotionVisualEffect(index, item, charSheetP);
        return true;
    }
    else if (potion == POTION_ANTIDOTE) {
        Entity::ApplySpellEffect(charSheetP, SpellInd_RemovePoison, 0, 0, 0xFF, this);
        CSprintf(XPotioned, charSheetP->name);
        copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
        print_combat_textbox(gCombatP, gGlobals.text, 0);
        AddPotionVisualEffect(index, item, charSheetP);
        return true;
    }
    else if (potion == POTION_RESTORE) {
        Entity::ClearDebuffSpells(charSheetP);
        AddPotionVisualEffect(index, item, charSheetP);
        CSprintf(XPotioned, charSheetP->name);
        copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
        print_combat_textbox(gCombatP, gGlobals.text, 0);
        return true;
    }
    return false;
}

// The chance (in %) to hit `target` with a thrown flask from `prox` cells.
s16 CombatEntity::PotionAccuracy(CombatEntity* target, u8 x, u8 y, u8 prox) {
    CharStats_s* stats = charSheetP->Stats;
    CharStats_s* targetStats = target->charSheetP->Stats;
    CharSkills* skills = charSheetP->Skills;
    // the thrower: intelligence, dexterity, level, the Thrown and Warrior skills
    s16 accuracy = CharStats::getModded(stats, STAT_INT) + CharStats::getModded(stats, STAT_DEX) +
                   CharStats::getBase(stats, STAT_LV);
    accuracy += 40 + skills->getModdedWeapon(WEAPON_Thrown) * 6 + skills->getModdedSkill(SKILL_Warrior) * 2;
    // the target: dexterity, level and half its blocking
    accuracy -= CharStats::getModded(targetStats, STAT_DEX) + CharStats::getBase(targetStats, STAT_LV) +
                (u8)(target->GetBlock() >> 1);
    if (prox >= 7) accuracy -= prox - 5;  // far away
    accuracy = TheifBackstabMod(accuracy, CheckBackstab(target), 0, 20);
    if (CharStats::getModded(targetStats, STAT_STAM) == 0) accuracy += 10;
    if (target->numMoves) accuracy -= 20;  // a moving target
    if (Flag3()) accuracy -= 25;
    accuracy = TroubadorMod(AspectMulti(NightCheck(accuracy, 20, 10, 30, prox)));
    return accuracy < 5 ? 5 : accuracy;
}

// The flask missed `target`: it lands at the target's feet anyway.
void CombatEntity::PrintFlaskMiss(CombatEntity* target, u8 practice) {
    CombatBlock* block = COMBAT_BLOCK;
    u8 half = practice >> 1;  // a miss teaches half as much
    playerData* actor = block->combatActors[target->index];
    Vec3Copy(&actor->collision.pos, &block->combatCursorPos);
    block->combatCursorPos.y += gEntityDB->GetHeight(target->charSheetP->ID) * 0.5f - actor->collision.radius;
    WeaponSkillUpChance(half, WEAPON_Thrown);
    actor = block->combatActors[index];
    actor->ani_type = AniType_Atk4;
    SubtractPotion();
    CSprintf(XAttacksY, charSheetP->name, target->charSheetP->name);
    copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
    CSprintf(XMiss, charSheetP->name);
    Port_BattleTextMiss(gGlobals.text);   // PORT (U36, Q38): BATTLE TEXT
    print_combat_textbox(gCombatP, gGlobals.text, 0);
}

// Does nothing (the flask's landing cell, a critical hit, by how much, distance).
void CombatEntity::FlaskNoop(u8* x, u8* y, bool critical, s16 margin, u8 dist) {}

// The damage of the flask in hand: fire 4d6, inferno 8d6, sleep 15, acid 2d6.
s16 CombatEntity::GetFlaskDamage() {
    struct Table { s16 v[4]; };
    Table damage;
    STACK_PAD(damage);
    Table rolls;   // (the original fills a temporary table, then copies it)
    STACK_PAD(rolls);
    rolls.v[0] = RollD(4, 6);
    rolls.v[1] = RollD(8, 6);
    rolls.v[2] = 15;
    rolls.v[3] = RollD(2, 6);
    damage = rolls;
    return damage.v[item];
}

// The flask bursts: everyone within reach of where it landed takes `damage`
// divided by the distance (acid burns instead).
void CombatEntity::FlaskAttack(CombatEntity* target, s16 damage) {
    CombatBlock* block = COMBAT_BLOCK;
    u8 acidRoll = 0;
    u8 x = gCombatP->potionPos[0];
    u8 y = gCombatP->potionPos[1];
    if (item == POTION_ACID) acidRoll = RollD(2, 6);
    for (u32 i = 0; i < gCombatP->EntCount; i++) {
        CombatEntity* ent = gCombatP->combatEnts[i];
        if (!ent || Entity::isDead(ent->charSheetP)) continue;
        u8 pos[2];
        pos[0] = 0;
        pos[1] = 0;
        ent->GetCoordU8(&pos[0], &pos[1]);
        u8 dist = (u8)sub_square_add_(x, y, pos[0], pos[1]) > 1 ? sub_square_add_(x, y, pos[0], pos[1]) : 1;
        if (item == POTION_ACID && dist <= acidRoll) {
            Entity::ApplyPotionEffect(ent->charSheetP, item, acidRoll / dist, HOURS(3));
            AddPotionVisualEffect(ent->index, item, ent->charSheetP);
            continue;
        }
        if (dist > damage) continue;
        s16 splash = damage / dist;
        // PORT (U13, sweep 3 A-05): fire flasks meet fire resistances, as weapons and spells do (the ROM skipped
        // them: the fire-immune Fire Elemental took full damage, Trolls no extra)
        if (item == POTION_FIRE || item == POTION_INFERNO) splash = CalcAttackResist(ent, splash, ELEMENT_FIRE);
        if (ent == target) {
            if (splash > 0) PrintDamage(ent, splash);
            else PortPrintImmune(ent);   // PORT (U40): 0 only from an immunity (CalcAttackResist), never "loses 1"
        }
        // only the target itself can be killed by the splash
        if (item == POTION_SLEEP) {
            if (ent != target && CharStats::getModded(ent->charSheetP->Stats, STAT_STAM) <= splash)
                splash = CharStats::getModded(ent->charSheetP->Stats, STAT_STAM) - 1;
            if (splash > 0) {
                Entity::DecreaseHP(ent->charSheetP, splash);
                AddPotionVisualEffect(ent->index, item, ent->charSheetP);
            }
        }
        else {
            if (ent != target && Entity::getHPCurrent(ent->charSheetP) <= splash)
                splash = Entity::getHPCurrent(ent->charSheetP) - 1;
            if (splash > 0) {
                Entity::DamageToLevel(ent->charSheetP, splash, ent);
                AddPotionVisualEffect(ent->index, item, ent->charSheetP);
            }
        }
        ent->damage = splash;
        if (ent == target) TryCheatDeath(ent, splash);
        playerData* actor = block->combatActors[ent->index];
        if (actor) {
            actor->ani_type = AniType_Hit;
            if (ent != target) {
                Print_damage_healing(actor, ent->damage, 0, false, ent->charSheetP);
                ent->damage = 0;
            }
        }
    }
}

// Drink the potion in hand, or throw the flask at `target`.
u16 CombatEntity::PotionAttack(CombatEntity* target) {
    CombatBlock* block = COMBAT_BLOCK;
    if (UsePotion(target)) {
        SubtractPotion();
        return 0;
    }
    CharSkills* skills = charSheetP->Skills;
    u8 pos[2];
    target->GetCoordU8(&pos[0], &pos[1]);
    u8 dist = Get2DProximity(target);
    s16 chance = PotionAccuracy(target, pos[0], pos[1], dist);
    s16 result = RollD(1, 100);
    s16 roll = result;  // the raw roll (a critical success changes the result)
    result = SkillCheckFloat(roll, chance, SKILL_Warrior);
    Port_BattleTextAttack(this, target, PORT_BT_FLASK, chance, roll, result, roll != result, false);   // PORT (U36, Q38)
    // how much the Thrown skill may learn: more for beginners
    u8 practice = skills->getModdedWeapon(WEAPON_Thrown);
    if (practice >= 6) practice = 5;
    else practice = (8 - practice) * (8 - practice);
    if (result >= chance) {
        PrintFlaskMiss(target, practice);
        return 0;
    }
    chance -= result;  // now: by how much it hit
    FlaskNoop(&pos[0], &pos[1], roll != result, chance, dist);
    // find the ground under the target's cell
    vec3f high;
    STACK_PAD(high);
    vec3f low;
    STACK_PAD(low);
    Borg9Data* map = &MAPCENTER.mapPointer->dat;
    Vec3Set(&high, pos[0], 50.0f, pos[1]);
    Vec3Set(&low, pos[0], -10.0f, pos[1]);
    if (!CheckCollision(map, &high, &low, 0.5f, &block->combatCursorPos, NULL, 0))
        Vec3Set(&block->combatCursorPos, pos[0], 0.0f, pos[1]);
    result = GetFlaskDamage();
    s16 damage = result;  // written this way to match the original: the damage goes through result first
    CSprintf(XAttacksY, charSheetP->name, target->charSheetP->name);
    copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
    print_combat_textbox(gCombatP, gGlobals.text, 0);
    gCombatP->potionPos[0] = pos[0];
    gCombatP->potionPos[1] = pos[1];
    this->damage = damage;
    WeaponSkillUpChance(practice, WEAPON_Thrown);
    block->combatActors[index]->ani_type = AniType_Atk4;
    SubtractPotion();
    return 0;
}

// Heal `target` with herbs, or by laying on hands (medics).
s16 CombatEntity::HealingSkill(CombatEntity* target, playerData* actor, playerData* unused) {
    s16 hp = Entity::getHPCurrent(target->charSheetP);  // before the healing
    s32 healer = PARTY->GetMemberIndex(charSheetP->ID);
    s32 patient = PARTY->GetMemberIndex(target->charSheetP->ID);
    if (healer == 0xFF || patient == 0xFF) return 0;
    if (flags & COMBATENT_MEDIC) PARTY->DoHandsHeal(healer, patient);
    else PARTY->DoHerbHeal(healer, patient);
    if (hp < Entity::getHPCurrent(target->charSheetP)) {
        hp = Entity::getHPCurrent(target->charSheetP) - hp;  // now the HP gained
        CSprintf(XHealsY, charSheetP->name, target->charSheetP->name);
        copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
        print_combat_textbox(gCombatP, gGlobals.text, 0);
        PrintHealing(target, hp);
        actor->ani_type = AniType_GetBuff;
        target->Healing = hp;
    }
    else {
        CSprintf(XHealFail, charSheetP->name);
        copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
        print_combat_textbox(gCombatP, gGlobals.text, 0);
    }
    return 0;
}

// Make this fighter's attack of its chosen kind on `target`; `actor` plays
// the weapon's animation. Returns the damage.
s16 CombatEntity::SelectAttack(CombatEntity* target, playerData* actor, playerData* unused) {
    s16 damage = 0;
    u8 animate = true;
    u8 type = AtkType;
    switch (type) {
        case ATKT_1:  // melee
            damage = CalculateWeaponAttack(target);
            break;
        case ATKT_4:  // melee if the target can be reached, else ranged
            AtkType = ATKT_1;
            if (CanBeTargeted(target, false)) {
                damage = CalculateWeaponAttack(target);
                AtkType = type;
                break;
            }
            AtkType = type;
            // fall through
        case ATKT_2:  // ranged
            damage = WeaponAttack(target);
            break;
        case ATKT_Potion:
            damage = PotionAttack(target);
            animate = false;
            break;
        default:
            animate = false;
    }
    if (animate) actor->ani_type = GetWeaponAnimation(charSheetP->weapons->animation);
    return damage;
}

// Set the actor's animation and the spell it shows.
void set_movement_spellUsed(playerData* actor, s16 animation, s16 spell) {
    actor->movement_ = animation;
    actor->spellUsed = spell;
}

// Cast the spell of the amulet (item 0x13CB) at `target`: show it, and link
// the visual to the spell's effect. Returns the damage.
s16 CombatEntity::CastAmuletSpell(CombatEntity* target, playerData* actor, playerData* targetActor) {
    SpellInstance* spell = Entity::GetSpellSafe(charSheetP, (DB_AMULET << 8) | 0xCB, 0);
    if (!spell) return 0;
    u16 damage = MagicDamageResistCalc(target, spell, false);
    s32 result = damage;  // what happened: -1 resisted, -2 not cast, -3 an effect
    if (damage == 0) target->PrintSpellResist(target, spell);
    if (damage == (u16)-3) damage = 0;
    if (damage == (u16)-1) {
        result = -1;
        damage = 0;
    }
    if (damage == (u16)-2) {
        result = -2;
        damage = 0;
    }
    actor->ani_type = AniType_GetBuff;
    u8 index = GETINDEX(spell->base.id);
    set_movement_spellUsed(actor, actor->ani_type, index);
    u16 visual = StartSpellVisuals(actor, targetActor, index, result);
    if ((damage || result == (u16)-3) && TempSpell::IsBattleSpell(spell)) {
        // find the target's effect of this spell that has no visual yet
        CharSheet* chara = target->charSheetP;
        for (u32 i = 0; i < 15; i++) {
            Temp_enchant* effect = chara->effects[i];
            if (effect && effect->index == index && effect->SpellVisualIndex == 0xFFFF) {
                effect->SpellVisualIndex = visual;
                break;
            }
        }
    }
    return damage;
}

// The goblin ambush at the start of the game: Alaron takes only 1 damage per
// hit, and falls (no strength left) after the last one.
s16 CombatEntity::GoblinAmbushAttack(CombatEntity* target, s16 damage) {
    if (!damage) return 0;
    CharSheet* chara = target->charSheetP;
    if (chara->ID != IDEntInd(Alaron)) return damage;
    if (gCombatP->encounter_dat->EncounterID != FLAG_GoblinAmbush) return damage;
    PrintDamage(target, 1);
    if (--gGlobals.GoblinHitTally == 0) {
        CharStats::addModdedHealth(chara->Stats, STAT_STR, -CharStats::getModded(chara->Stats, STAT_STR));
        target->UpdateMoveFlag();
    }
    return 1;
}

// `damage` would kill `target`: it dies, unless it can cheat death.
void CombatEntity::TryCheatDeath(CombatEntity* target, s16 damage) {
    if (damage < Entity::getHPCurrent(target->charSheetP)) return;
    if (Port_ToolsGodProtects(target->charSheetP)) return;   // PORT (U25, the spell tour SP-05): god mode: no death either (the damage is skipped in DecreaseHP)
    if (Entity::hasCheatDeath(target->charSheetP)) {
        CSprintf(CheatDeath, target->charSheetP->name);
        print_combat_textbox(gCombatP, gGlobals.text, 0);
    }
    else {
        CSprintf(XKilled, target->charSheetP->name);
        print_combat_textbox(gCombatP, gGlobals.text, 0);
        target->Death();
    }
}

// Act on `target`: heal it or attack it (`useWeapon`), or cast the amulet's
// spell. Ends this fighter's move. True if it did any damage.
u8 CombatEntity::CalculateAttack(CombatEntity* target, s32 useWeapon, u32 line, const char* filename) {
    CombatBlock* block = COMBAT_BLOCK;
    playerData* actor = block->combatActors[index];
    playerData* targetActor = block->combatActors[target->index];
    TroubadourStop;
    TargetIndex = target->index;
    u16 damage;
    if (useWeapon) {
        clear_substruct2_arrayB(&gCombatP->substruct2[1]);
        if (Flag89()) damage = HealingSkill(target, actor, targetActor);
        else damage = SelectAttack(target, actor, targetActor);
    }
    else {
        clear_substruct2_arrayB(&gCombatP->substruct2[0]);
        damage = CastAmuletSpell(target, actor, targetActor);
    }
    Actor::UnsetFlag(actor, ACTOR_2);
    damage = GoblinAmbushAttack(target, damage);
    TryCheatDeath(target, damage);
    numMoves = 1;
    u8 hit = damage != 0;
    if (AtkType != ATKT_Potion) target->damage = damage;
    set_camera_playerdata_focus(actor, targetActor);
    block->combatBytes[0] = CombatState_2;
    block->combatBytes[1] = CombatState_2;
    Combat_SetHideMarkers(1);
    return hit;
}

// Stop playing music (Troubadour).
void CombatEntity::TroubadourEnd() {
    UnsetFlag(COMBATENT_BARD);
    gCombatP->TroubadorLV = 0;
    if (gGlobals.combatActors[index]) FreeAttachmentFromPlayer(gGlobals.combatActors[index], 2);
}

// The fighter can't move with no intelligence, willpower, dexterity or
// strength left, or when petrified.
void CombatEntity::UpdateMoveFlag() {
    u8 petrified = HasPetrifyEffect();
    if (CharStats::getModded(charSheetP->Stats, STAT_INT) == 0 || CharStats::getModded(charSheetP->Stats, STAT_WIL) == 0 ||
        CharStats::getModded(charSheetP->Stats, STAT_DEX) == 0 || CharStats::getModded(charSheetP->Stats, STAT_STR) == 0 ||
        petrified)
        UnsetFlag(COMBATENT_CANMOVE);
    else SetFlag(COMBATENT_CANMOVE);
}

// A small chance (practice / 10 %) that the Troubadour skill goes up.
void CombatEntity::TroubadourUpChance(u8 practice) {
    u8 chance = practice / 10;
    if (chance >= RollD(1, 100)) charSheetP->Skills->AddToBaseSkill(SKILL_Troubador, 1);
}

// Let the fighter's actor walk up to `moveRange` from its cell.
void CombatEntity::WalkActor() {
    playerData* actor = gGlobals.combatActors[index];
    if (actor) {
        vec3f pos;
        STACK_PAD(pos);
        Vec3Set(&pos, coord.x, actor->collision.pos.y, coord.y);
        Actor::SetCombatMove(actor, &pos, moveRange);
    }
}

// Start playing music (Troubadour skill): a roll against skill and
// intelligence; on success the party gets the music's bonus for the fight.
void CombatEntity::Troubadour() {
    CombatBlock* block = COMBAT_BLOCK;
    if (gCombatP->TroubadorLV) {
        // someone already plays
        CSprintf(TroubFail, charSheetP->name);
        for (u32 i = 0; i < MAXPARTY; i++) {
            CombatEntity* ent = gCombatP->combatEnts[i];
            if (ent && ent->Flag2()) {
                CSprintf(TroubAlready, ent->charSheetP->name);
                break;
            }
        }
        copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
        print_combat_textbox(gCombatP, gGlobals.text, 0);
        block->combatBytes[0] = CombatState_1;
    }
    // PORT (U105): a song needs its 3 Stamina to start (as shipped any Stamina did, and the rest came off Endurance;
    // the round's end then stopped it for want of the 1 a round)
    else if (CharStats::getModded(charSheetP->Stats, STAT_STAM) < Port_BattleInfoSongCost()) {
        CSprintf(TroubTired, charSheetP->name);
        copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
        print_combat_textbox(gCombatP, gGlobals.text, 0);
        block->combatBytes[0] = CombatState_1;
    }
    else {
        s32 intelligence = CharStats::getModded(charSheetP->Stats, STAT_INT);
        s16 chance = (charSheetP->Skills->getModdedSkill(SKILL_Troubador) * 5 + intelligence) * 2;
        s16 roll = RollD(1, 100);
        // how much the skill may learn: more for beginners
        u8 practice = charSheetP->Skills->getModdedSkill(SKILL_Troubador);
        if (practice >= 6) practice = 8;
        else practice = (8 - practice) * (8 - practice);
        playerData* actor = gGlobals.combatActors[index];
        if (chance < roll) {
            CSprintf(TroubFail, charSheetP->name);
            copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
            print_combat_textbox(gCombatP, gGlobals.text, 0);
            TroubadourUpChance(practice >> 1);
        }
        else {
            chance -= roll;   // (chance is reused for the margin and then the level:
                              // written this way to match the original)
            chance = (gSkillCheck(chance) < 2) ? 1 : gSkillCheck(chance);  // at least 1
            SetFlag(COMBATENT_BARD);
            UnsetFlag(COMBATENT_MEDIC);
            UnsetFlag(COMBATENT_HERBS);
            gCombatP->TroubadorLV = chance;
            Entity::DecreaseHP(charSheetP, 3);
            CSprintf(TroubStart, charSheetP->name);
            if (Port_BattleInfoOn()) {   // PORT (U104): BATTLE INFO SHOWN: "... (-3 Stamina)."
                gPortStaminaPaid = 3;
                Port_StaminaPaidText(gGlobals.text, sizeof gGlobals.text);
            }
            copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
            print_combat_textbox(gCombatP, gGlobals.text, 0);
            TroubadourUpChance(practice);
            AttachItemToPlayer(actor, 2, 0x1ABB);  // the lute
        }
        actor->ani_type = AniType_GetBuff;
        combat_byte_0x1a(actor);
    }
}

// Choose healing (`flag`: lay on hands or herbs) as this turn's action.
void CombatEntity::ChooseHealing(u16 flag) {
    if (Flag89()) {
        // already healing: switch to the other kind
        if ((flags & flag) == 0) {
            UnsetFlag(COMBATENT_MEDIC);
            UnsetFlag(COMBATENT_HERBS);
            SetFlag(flag);
        }
    }
    else {
        SetFlag(flag);
        TroubadourStop;
        Targets_Start(&gCombatP->substruct2[0], this);
    }
}

// Choose laying on hands.
void CombatEntity::ChooseLayOnHands() { ChooseHealing(COMBATENT_MEDIC); }

// Choose healing with herbs.
void CombatEntity::ChooseHerbs() { ChooseHealing(COMBATENT_HERBS); }

// Take potion `id` (inventory slot `slot`) in hand.
void CombatEntity::TakePotion(ItemID id, u8 slot) {
    itemIndex = slot;
    item = GETINDEX(id);
    if (AtkType != ATKT_Potion) {
        u8 oldType = AtkType;
        AtkType = ATKT_Potion;
        TroubadourStop;
        UnsetFlag(COMBATENT_MEDIC);
        UnsetFlag(COMBATENT_HERBS);
        ShowWeaponSheild();
        AtkTypeOther = oldType;
    }
}

// After using a potion or flask: put the weapon back in hand (a flask only
// when none of that kind is left).
void CombatEntity::ShowWeaponFlask() {
    if (Flag89()) {
        UnsetFlag(COMBATENT_MEDIC);
        UnsetFlag(COMBATENT_HERBS);
    }
    else if (AtkType == ATKT_Potion) {
        if (item < POTION_HEALING) {
            if (!PARTY->Inventory->HasItem(IDPotion(item))) {
                AtkType = ATKT_0;
                ShowWeaponSheild();
            }
        }
        else {
            AtkType = AtkTypeOther;
            ShowWeaponSheild();
        }
    }
}

u8 cannotSheild(ItemID id);

// The model (borg5) of the shield in hand, or -1.
u32 CombatEntity::GetShieldModel() {
    if (cannotSheild(charSheetP->ID)) return -1;
    ArmorInstance* shield = charSheetP->armor[1];
    if (!shield) return -1;
    u32 model = gArmorDBp->GetBorg5(shield->base.id);
    if (model == BORG5_ShieldNONE) return -1;
    return model;
}

// The model (borg5) of the weapon in hand, or -1.
s32 CombatEntity::GetWeaponModel() {
    WeaponInstance* weapon = charSheetP->weapons;
    if (!weapon) return -1;
    s32 model = Weapon_borg5_lookup(GETINDEX(weapon->base.id));
    if (model == -1) return -1;
    return model;
}

// The bows (weapon indices), ending with 0xFF.
u8 missle_ids[12];  // PORT: was extern (N64 data block). initial values from ROM 0xE1848, filled at start-up (port/data_image.h) (size from the N64 layout)

// Is the weapon in hand a bow?
u8 CombatEntity::BowEquipped() {
    WeaponInstance* weapon = charSheetP->weapons;
    if (!weapon) return false;
    u8 index = GETINDEX(weapon->base.id);
    for (u32 i = 0; missle_ids[i] != 0xFF; i++) {
        if (missle_ids[i] == index) return true;
    }
    return false;
}

// Attach model `borg5` to the actor at `node`, on `locator`.
void CombatEntity::AttachWeaponShieldModel(s32 node, s32 locator, s32 borg5) {
    if (borg5 != -1) {
        playerData* actor = gGlobals.combatActors[index];
        if (actor) {
            if (actor->borg7P) Scene::HasLocator(actor->borg7P->sceneDat, locator);
            AttachItemToPlayer(actor, node, borg5);
            ChangeAttachmentNode(actor, node, locator, NULL, 0);
        }
    }
}

// The throwing weapons (weapon indices), ending with 0xFF.
u8 throwing_ids[12];  // PORT: was extern (N64 data block). initial values from ROM 0xE1854, filled at start-up (port/data_image.h) (size from the N64 layout)

// Set throwingFlag if the fighter throws or shoots (flask, bow, throwing weapon).
// (The goto: the ROM shares the "throws" store between the bow test and the loop.)
void CombatEntity::ThrowingEquipped() {
    throwingFlag = false;
    if (AtkType == ATKT_Potion) {
        if (item < POTION_HEALING) throwingFlag = true;
    }
    else if (charSheetP->weapons) {
        if (BowEquipped()) {
        throws:
            throwingFlag = true;
        }
        else {
            u8 index = GETINDEX(charSheetP->weapons->base.id);
            for (u32 i = 0; throwing_ids[i] != 0xFF; i++) {
                if (throwing_ids[i] == index) goto throws;
            }
        }
    }
}

u8 CannotShowWeapon(ItemID id);

// Put the right weapon and shield models in the actor's hands (bows go in the
// shield hand, with an arrow in the other).
void CombatEntity::ShowWeaponSheild() {
    playerData* actor = gGlobals.combatActors[index];
    if (!actor) return;
    FreeAttachmentFromPlayer(actor, 1);
    FreeAttachmentFromPlayer(actor, 0);
    s32 weaponModel = -1;
    wepLocator = 0;
    shieldLocator = 2;
    s32 shieldModel = GetShieldModel();
    if (AtkType) {
        if (AtkType == ATKT_Potion) weaponModel = BORG5_CombatPotion;
        else if (charSheetP->weapons) {
            if (BowEquipped()) {
                shieldLocator = bowHand != 0;
                wepLocator = bowHand == 0;
                shieldModel = GetWeaponModel();
                weaponModel = BORG5_CombatArrow;
            }
            else weaponModel = GetWeaponModel();
        }
    }
    ThrowingEquipped();
    AttachWeaponShieldModel(1, shieldLocator, shieldModel);
    if (!CannotShowWeapon(charSheetP->ID)) AttachWeaponShieldModel(0, wepLocator, weaponModel);
}

// Can't entity `id` hold a shield?
u8 cannotSheild(ItemID id) {
    EntityRAM* entity = gEntityDB->entities + GETINDEX(id);
    return entity->sheildStat == -1;
}

// Is entity `id` one that shows no weapon model (monsters with natural weapons)?
u8 CannotShowWeapon(ItemID id) {
    u8 entities[] = {EntInd_Ehud,     EntInd_Gorgon,       EntInd_ChaosLt, EntInd_Harpy, EntInd_Marquis,
                     EntInd_Minotuar, EntInd_MinotuarLord, EntInd_Niesen,  0xFF};
    STACK_PAD(entities);
    u8 index = GETINDEX(id);
    for (u8 i = 0; entities[i] != 0xFF; i++) {
        if (entities[i] == index) return true;
    }
    return false;
}

// The scene (borg5) of the weapon in hand, for the attack animation; bows
// show an arrow. NULL if none.
SceneData* CombatEntity::GetWeaponScene() {
    if (CannotShowWeapon(charSheetP->ID)) return NULL;
    s32 model;
    if (AtkType == ATKT_Potion) model = BORG5_CombatPotion;
    else {
        WeaponInstance* weapon = charSheetP->weapons;
        if (!weapon) return NULL;
        u8 index = GETINDEX(weapon->base.id);
        model = Weapon_borg5_lookup(index);
        if (model == -1) return NULL;
        for (u16 i = 0; missle_ids[i] != 0xFF; i++) {
            if (missle_ids[i] == index) {
                model = BORG5_CombatArrow;
                break;
            }
        }
    }
    return BorgAnimLoadScene(model);
}

// The reach of the weapon in hand: `range` (cells), `arc` (how high a thrown
// weapon flies; 0 for a straight shot) and `angle`.
// (Written this way to match the original: the ROM keeps every case with its own float load, even
// when two weapons have the same values, while GCC 2.95 merges such cases. A barrier in each of
// those cases keeps them apart; where both values are loaded before the stores, the ROM does the
// same.)
void CombatEntity::GetWeaponRanges(float* range, float* arc, float* angle) {
    switch (AtkType) {
        case ATKT_0:
        case ATKT_1:
        case ATKT_2:
        case ATKT_4:
            // (cases in the ROM's order)
            switch (GETINDEX(charSheetP->weapons->base.id)) {
                case WeaponInd_GreatBow:
                    *range = 9.0f;
                    COMPILER_BARRIER();   // keeps this case apart, as in the ROM
                    *arc = 0.0f;
                    break;
                case WeaponInd_HunterBow:
                    *range = 8.0f;
                    COMPILER_BARRIER();   // keeps this case apart, as in the ROM
                    *arc = 0.0f;
                    break;
                case WeaponInd_LongBow:
                    *range = 8.0f;
                    COMPILER_BARRIER();   // keeps this case apart, as in the ROM
                    *arc = 0.0f;
                    break;
                case WeaponInd_ShortBow:
                    *range = 5.0f;
                    COMPILER_BARRIER();   // keeps this case apart, as in the ROM
                    *arc = 0.0f;
                    break;
                case WeaponInd_ThrowingIron:
                    *range = 8.0f;
                    *arc = 20.0f;
                    break;
                case WeaponInd_HeartseekerBow:
                    *range = 9.0f;
                    COMPILER_BARRIER();   // keeps this case apart, as in the ROM
                    *arc = 0.0f;
                    break;
                case WeaponInd_DragonFang:
                    *range = 8.0f;
                    *arc = 6.0f;
                    break;
                case WeaponInd_ThunderBow:
                    *range = 9.0f;
                    COMPILER_BARRIER();   // keeps this case apart, as in the ROM
                    *arc = 0.0f;
                    break;
                case WeaponInd_ShieldBow:
                    *range = 8.0f;
                    COMPILER_BARRIER();   // keeps this case apart, as in the ROM
                    *arc = 0.0f;
                    break;
                case WeaponInd_AccuracyBow:
                    *range = 9.9f;
                    *arc = 0.0f;
                    break;
                case WeaponInd_SpitVenom:
                    *range = 8.0f;
                    COMPILER_BARRIER();   // keeps this case apart, as in the ROM
                    *arc = 0.0f;
                    break;
                case WeaponInd_Spikes:
                    *range = 5.0f;
                    COMPILER_BARRIER();   // keeps this case apart, as in the ROM
                    *arc = 0.0f;
                    break;
                case WeaponInd_Hatchet:
                    *range = 5.0f;
                    *arc = 6.0f;
                    break;
                case WeaponInd_Javelin:
                    *range = 5.0f;
                    *arc = 0.0f;
                    *angle = 90.0f;
                    return;
                case WeaponInd_CyclopsHurlstar:
                    *range = 5.0f;
                    *arc = 12.0f;
                    break;
                case WeaponInd_PoisonDart:
                    *range = 5.0f;
                    COMPILER_BARRIER();   // keeps this case apart, as in the ROM
                    *arc = 0.0f;
                    break;
                case WeaponInd_DartDistance:
                    *range = 8.0f;
                    COMPILER_BARRIER();   // keeps this case apart, as in the ROM
                    *arc = 0.0f;
                    break;
                case WeaponInd_ThrowingKnife:
                    {
                        float r = 5.0f, a = 12.0f;   // both loaded before the stores, as in the ROM
                        COMPILER_BARRIER();   // keeps this case apart, as in the ROM
                        *range = r;
                        *arc = a;
                    }
                    break;
                default:  // melee weapons: as a flask
                    *range = 4.0f;
                    *arc = 8.0f;
                    break;
            }
            break;
        case ATKT_Potion:
            *range = 4.0f;
            *arc = 8.0f;
            break;
        default:
            return;
    }
    *angle = 0.0f;
}

// Remove all spell effects from the fighter.
void CombatEntity::ClearSpellEffects() {
    if (charSheetP->effects) {
        for (u32 i = 0; i < MAGIC_FXMAX; i++) Entity::ClearSpellEffect(charSheetP, i, this);
    }
}

// Move the fighter on the grid to where its actor stands now.
void CombatEntity::UpdatePosition() {
    playerData* actor = gGlobals.combatActors[index];
    if (actor) {
        MarkSquareFree(&gCombatP->substruct, GetCoordXU8(), GetCoordYU8(), this->size);
        coord.x = actor->collision.pos.x;
        coord.y = actor->collision.pos.z;
        MarkSquareTaken(&gCombatP->substruct, GetCoordXU8(), GetCoordYU8(), this->size);
    }
}

// Forget the target if it is gone or dead.
void CombatEntity::CheckTargetIndex() {
    s32 target = TargetIndex;
    if (target >= 0) {
        CombatEntity* ent = gCombatP->combatEnts[target];
        TargetIndex = -1;
        if (ent && !Entity::isDead(ent->charSheetP)) TargetIndex = target;
    }
}

// "<target> loses <damage> hit points".
void CombatEntity::PrintDamage(CombatEntity* target, s16 damage) {
    if (damage > 1) CSprintf(XLosesYHP, target->charSheetP->name, damage);
    else CSprintf(XLoses1HP, target->charSheetP->name);
    Port_BattleTextHit(target, damage, gGlobals.text);   // PORT (U36, Q38): BATTLE TEXT: what the hit did
    print_combat_textbox(gCombatP, gGlobals.text, 0);
}

// "<target> gains <healed> hit points".
void CombatEntity::PrintHealing(CombatEntity* target, s16 healed) {
    if (healed > 1) CSprintf(XHealsYHP, target->charSheetP->name, healed);
    else CSprintf(XHeals1HP, target->charSheetP->name);
    print_combat_textbox(gCombatP, gGlobals.text, 0);
}

// Choose the attack kind from the weapon in hand (melee, ranged, or both for
// breath/spit/spikes), and show it.
void CombatEntity::SetAktRangeMulti(s32 refresh) {
    AtkType = ATKT_0;
    WeaponInstance* weapon = charSheetP->weapons;
    if (weapon) {
        u8 type;
        if (!weapon->range) type = ATKT_1;
        else if (isBreathSpitOrSpikes(weapon)) type = ATKT_4;
        else type = ATKT_2;
        AtkType = type;
    }
    if (refresh) Targets_Start(&gCombatP->substruct2[0], this);
    ShowWeaponSheild();
}

// "<attacker> attacks <target>", "<target> avoids the attack".
void CombatEntity::PrintEvade(CombatEntity* target) {
    CSprintf(XAttacksY, charSheetP->name, target->charSheetP->name);
    copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
    CSprintf(XAvoids, target->charSheetP->name);
    Port_BattleTextMiss(gGlobals.text);   // PORT (U36, Q38): BATTLE TEXT: why
    print_combat_textbox(gCombatP, gGlobals.text, 0);
}

// "<attacker> attacks <target>", "<attacker> misses <target>".
void CombatEntity::PrintSwingAndMiss(CombatEntity* target) {
    CharSheet* chara = target->charSheetP;
    CSprintf(XAttacksY, charSheetP->name, chara->name);
    copy_string_to_combat_textbox(gCombatP, gGlobals.text, 0);
    CSprintf(XMissesY, charSheetP->name, chara->name);
    Port_BattleTextMiss(gGlobals.text);   // PORT (U36, Q38): BATTLE TEXT: why
    print_combat_textbox(gCombatP, gGlobals.text, 0);
}

// PORT: fills this file's data-block globals at start-up (generated; see port/data_image.h).
#include "port/data/combat_CombatEntity.inc"
