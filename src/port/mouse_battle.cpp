// PORT (U46e, the mouse's second round): choosing a battle target with the mouse (port/mouse_menu.h). While the
// player chooses whom a one-target spell or a throw / shot is for (combat states 10, 18; a melee attack's, 9, since
// U113 only by the stick, the D-pad or the keys, the left click striking as A), every fighter
// who may be chosen is a target on the screen: a click on one chooses it (the cursor, the attacker facing it and, for
// a throw, the marker; the camera stays put, so the fighters don't slide under the pointer), a click on the one chosen
// confirms it (A) (U78: pointing alone chose it before).
// While an area spell is aimed (state 11) the whole screen is a target: the marker follows the point of the ground
// under the pointer, held within the spell's range as the stick holds it, and a click casts. Once the stick or the keys
// have moved the marker a click casts where they left it, wherever the pointer rests, until the pointer moves again
// (2026-12-22, as a held menu's click: before, the click took the marker back to the pointer and cast there).
//
// Where a fighter is on the screen: the zone engine's camera (handleZoneEngineFrame hands over the view point, the aim
// and the field of view each frame: Port_MouseBattleCamera) and the camera's own projection (guPerspective's: the
// field of view up and down, 4:3), in the game's 320 x 240 screen; a fighter is the box from its feet to its head
// (the entity's height) and as wide as half that (at least its collision sphere).
#include "port/mouse_menu.h"
#include "port/port_log.h"
#include "globals.h"
#include <cstdlib>
#include "borg/SceneData.h"
#include "combat/CombatStruct.h"
#include "combat/CombatEntity.h"
#include "combat/substructB.h"
#include "combat/substructA.h"
#include "gameclasses/entity.h"
#include "gameclasses/PlayerData.h"
#include "engine/mathN64.h"   // (_sqrtf, __sinf, __cosf: <cmath> clashes with the game's own)

extern u32 CombatPlayerTurnFlag;   // (src/combat/Controls.cpp: the player's turn)

namespace {

bool sCamOk = false;
SceneData* sScene = nullptr;   // (this frame's camera scene: AMANN_MOUSE_LOG compares with its own matrices)
float sEye[3], sRight[3], sUp[3], sFwd[3];   // the camera's place and axes (forward: towards the aim)
float sCot = 0.0f, sAspect = 4.0f / 3.0f;
// The mouse moved the aim: the battle camera holds still (it follows the marker and the attacker's facing: it would
// slide the fighters away under the pointer) until the choice ends or the pad steps it
bool sAimHeld = false;
// (2026-12-22) The stick or the keys moved an area spell's marker last, and where the pointer rested then: a click's
// small shake doesn't take the marker back
bool sKeysAim = false, sKeysNew = false;
float sKeysX = 0.0f, sKeysY = 0.0f;
u8 AimState() { return gCombatP && gCombatP->current_Ent ? gGlobals.combatBytes[0] : 0; }
bool Aiming(u8 s) { return s == CombatState_9 || s == CombatState_10 || s == CombatState_11 || s == CombatState_18; }

float Dot(const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
void Normalize(float* v) {
    float l = _sqrtf(Dot(v, v));
    if (l > 0.0f) v[0] /= l, v[1] /= l, v[2] /= l;
}

CombatEntity* Ent(u32 i) {
    return gCombatP && i < gCombatP->EntCount ? ((CombatEntity**)&gCombatP->combatEnts)[i] : nullptr;
}
playerData* ActorOf(u32 i) {
    CombatEntity* e = Ent(i);
    return e && e->index < 14 ? gGlobals.combatActors[e->index] : nullptr;
}

// The list the state chooses from (nullptr: not choosing, or a spell for more than one)
CombatSubstructB* ChoosingList(u8* state);

// The list the mouse chooses from: a one-target spell (10) or a shot or throw (18). Not a melee attack (9): its
// targets are only the fighters beside the attacker, chosen with the stick, the D-pad or the keys, and a left click
// strikes the one chosen, as A (U113, Jeremy 2026-12-12: clicking a fighter right beside Alaron "feels very off")
CombatSubstructB* MouseList(u8* state) {
    CombatSubstructB* l = ChoosingList(state);
    return l && *state != CombatState_9 ? l : nullptr;
}

CombatSubstructB* ChoosingList(u8* state) {
    if (!gCombatP || !gCombatP->current_Ent || !CombatPlayerTurnFlag) return nullptr;
    *state = gGlobals.combatBytes[0];
    if (*state == CombatState_9 || *state == CombatState_18) return gCombatP->substruct2;
    if (*state == CombatState_10) {
        CombatSubstructB* l = gCombatP->substruct2 + 1;
        return l->maxChosen < 2 ? l : nullptr;
    }
    return nullptr;
}

}  // namespace

void Port_MouseBattleCamera(SceneData* scene, const vec3f* eye, const vec3f* aim) {
    float fov = 45.0f, aspect = 4.0f / 3.0f;
    if (scene && scene->borg5 && scene->borg5->dat.borg3P) {
        fov = scene->borg5->dat.borg3P->dat.fovy;
        aspect = scene->borg5->dat.borg3P->dat.aspect;
    }
    sEye[0] = eye->x, sEye[1] = eye->y, sEye[2] = eye->z;
    sFwd[0] = aim->x - eye->x, sFwd[1] = aim->y - eye->y, sFwd[2] = aim->z - eye->z;
    Normalize(sFwd);
    const float up[3] = {0.0f, 1.0f, 0.0f};
    sRight[0] = sFwd[1] * up[2] - sFwd[2] * up[1];
    sRight[1] = sFwd[2] * up[0] - sFwd[0] * up[2];
    sRight[2] = sFwd[0] * up[1] - sFwd[1] * up[0];
    Normalize(sRight);
    sUp[0] = sRight[1] * sFwd[2] - sRight[2] * sFwd[1];
    sUp[1] = sRight[2] * sFwd[0] - sRight[0] * sFwd[2];
    sUp[2] = sRight[0] * sFwd[1] - sRight[1] * sFwd[0];
    float half = fov * 0.5f * 3.14159265f / 180.0f;
    sCot = __cosf(half) / __sinf(half);
    sAspect = aspect > 0.0f ? aspect : 4.0f / 3.0f;
    sCamOk = true;
    sScene = scene;
}

bool Port_MouseProject(float x, float y, float z, float* sx, float* sy) {
    if (!sCamOk) return false;
    float d[3] = {x - sEye[0], y - sEye[1], z - sEye[2]};
    float depth = Dot(d, sFwd);
    if (depth < 0.1f) return false;   // (behind the camera)
    float nx = Dot(d, sRight) * sCot / sAspect / depth, ny = Dot(d, sUp) * sCot / depth;
    *sx = SCREEN_WIDTH / 2.0f + nx * (SCREEN_WIDTH / 2.0f);
    *sy = SCREEN_HEIGHT / 2.0f - ny * (SCREEN_HEIGHT / 2.0f);
    return true;
}

bool Port_MouseGroundAt(float sx, float sy, float groundY, float* gx, float* gz) {
    if (!sCamOk) return false;
    float nx = (sx - SCREEN_WIDTH / 2.0f) / (SCREEN_WIDTH / 2.0f), ny = (SCREEN_HEIGHT / 2.0f - sy) / (SCREEN_HEIGHT / 2.0f);
    float dir[3];
    for (int k = 0; k < 3; k++) dir[k] = sFwd[k] + sRight[k] * nx * sAspect / sCot + sUp[k] * ny / sCot;
    if (dir[1] > -0.0001f) return false;   // (the ray doesn't reach the ground: the sky)
    float t = (groundY - sEye[1]) / dir[1];
    if (t <= 0.0f) return false;
    *gx = sEye[0] + dir[0] * t;
    *gz = sEye[2] + dir[2] * t;
    return true;
}

bool Port_MouseBattleCameraHeld() {
    if (sAimHeld && !Aiming(AimState())) sAimHeld = false;
    return sAimHeld;
}
void Port_MouseBattleAimByPad() {
    sAimHeld = false;
    if (AimState() == CombatState_11) sKeysAim = sKeysNew = true;
}
bool Port_MouseBattleKeysAim(float x, float y, bool placed) {
    if (AimState() != CombatState_11) sKeysAim = false;
    if (sKeysNew || placed) sKeysX = x, sKeysY = y;   // (placed: B133, the program moved the pointer, not the player)
    sKeysNew = false;
    if (x - sKeysX >= 4.0f || sKeysX - x >= 4.0f || y - sKeysY >= 4.0f || sKeysY - y >= 4.0f) sKeysAim = false;
    return sKeysAim;
}
int Port_MouseBattleMarker() {
    if (gGlobals.gameStateA != GameStateA_Combat || !AimState()) return -1;
    return (int)(gCombatP->SpellMarkerPos.x + 0.5f) * 100 + (int)(gCombatP->SpellMarkerPos.y + 0.5f);
}

int Port_MouseBattleCursor() {
    u8 state = 0;
    CombatSubstructB* list = ChoosingList(&state);
    return list ? list->cursor : -1;
}

void Port_MouseBattleTargets() {
    u8 state = 0;
    CombatSubstructB* list = MouseList(&state);
    if (list) {
        for (u32 i = 0; i < gCombatP->EntCount && i < 18; i++) {
            if (!list->canTarget[i]) continue;
            CombatEntity* e = Ent(i);
            playerData* a = ActorOf(i);
            if (!e || !a || !e->charSheetP) continue;
            float foot = a->collision.pos.y - a->collision.radius;
            float height = gEntityDB->GetHeight(e->charSheetP->ID);
            if (height < 0.5f) height = 0.5f;
            float fx, fy, hx, hy;
            if (!Port_MouseProject(a->collision.pos.x, foot, a->collision.pos.z, &fx, &fy) ||
                !Port_MouseProject(a->collision.pos.x, foot + height, a->collision.pos.z, &hx, &hy))
                continue;
            float tall = fy - hy;
            if (tall < 12.0f) hy = fy - 12.0f, tall = 12.0f;   // (a rat: still easy to point at)
            float sideX, sideY, half = tall * 0.25f < 8.0f ? 8.0f : tall * 0.25f;
            // (at least its collision sphere across)
            if (Port_MouseProject(a->collision.pos.x + sRight[0] * a->collision.radius, foot,
                                  a->collision.pos.z + sRight[2] * a->collision.radius, &sideX, &sideY) &&
                (sideX - fx > half || fx - sideX > half))
                half = sideX > fx ? sideX - fx : fx - sideX;
            float cx = (fx + hx) / 2.0f;
            static const bool kLog = getenv("AMANN_MOUSE_LOG") != nullptr;
            static u32 logCount = 0;
            if (kLog && sScene && (logCount++ % 240) == 0) {   // (the game's own view and projection, compared)
                float v[4] = {a->collision.pos.x * 16.0f, foot * 16.0f, a->collision.pos.z * 16.0f, 1.0f}, m[4] = {0}, c[4] = {0};
                for (int col = 0; col < 4; col++)
                    for (int k = 0; k < 4; k++) m[col] += v[k] * sScene->matrixD[k][col];
                for (int col = 0; col < 4; col++)
                    for (int k = 0; k < 4; k++) c[col] += m[k] * sScene->matrixE[k][col];
                float gx = c[3] != 0.0f ? 160.0f + c[0] / c[3] * 160.0f : -1, gy = c[3] != 0.0f ? 120.0f - c[1] / c[3] * 120.0f : -1;
                Port_Log("mouse: fighter %u's feet at (%.1f, %.1f); the scene's matrices say (%.1f, %.1f)", i, fx, fy, gx, gy);
            }
            Port_MouseTarget(PORT_MOUSE_BATTLE_FIGHTER, nullptr, (int)i, cx - half, hy, cx + half, fy);
        }
        return;
    }
    if (gCombatP && gCombatP->current_Ent && CombatPlayerTurnFlag && gGlobals.combatBytes[0] == CombatState_11)
        Port_MouseTarget(PORT_MOUSE_BATTLE_GROUND, nullptr, 0, -1000.0f, -1000.0f, 1000.0f, 1000.0f);
}

u16 Port_MouseBattleApply(u8 kind, int index, float x, float y, bool click) {
    const u16 kA = 0x8000;
    if (kind == PORT_MOUSE_BATTLE_FIGHTER) {
        u8 state = 0;
        CombatSubstructB* list = MouseList(&state);
        if (!list || index < 0 || index >= 18 || !list->canTarget[index]) return 0;
        // (U78, Jeremy 2026-11-28: pointing and clicking "feel redundant rather than selecting with a click and attacking
        // with the next like usual": pointing no longer aims; a click on a fighter aims at it, a click on the one aimed at
        // confirms, as A)
        if (!click) return 0;
        if (list->cursor == (u8)index) return kA;
        if (Targets_SetCursor(list, index)) {
            CombatEntity* me = gCombatP->current_Ent;
            CombatEntity* target = Ent((u32)index);
            playerData* mine = me && me->index < 14 ? gGlobals.combatActors[me->index] : nullptr;
            if (mine && target && target != me) {   // (as stepping turns the attacker, without the camera)
                float dx = me->GetCoordX() - target->GetCoordX(), dy = me->GetCoordY() - target->GetCoordY();
                float l = _sqrtf(dx * dx + dy * dy);
                if (l > 0.0f) Actor::SetFacing(mine, dx / l, dy / l);
            }
            if (state == CombatState_18) Targets_MarkActor(list, list->cursor);
            sAimHeld = true;
            Port_Log("battle: the mouse's target -> fighter %d", index);
        }
        return 0;
    }
    if (kind == PORT_MOUSE_BATTLE_GROUND) {
        CombatEntity* me = gCombatP ? gCombatP->current_Ent : nullptr;
        playerData* mine = me && me->index < 14 ? gGlobals.combatActors[me->index] : nullptr;
        if (!mine || !me->charSheetP) return 0;
        if (click && sKeysAim) {   // (2026-12-22)
            Port_Log("battle: the click casts where the keys left the marker, (%.1f, %.1f)", gCombatP->SpellMarkerPos.x,
                     gCombatP->SpellMarkerPos.y);
            return kA;
        }
        float gx, gz;
        float foot = mine->collision.pos.y - mine->collision.radius;
        if (!Port_MouseGroundAt(x, y, foot, &gx, &gz)) return click ? kA : 0;
        SpellInstance* spell = Entity::GetSpell(me->charSheetP);
        float range = spell ? (float)(u8)(spell->range * Entity::CheckSpellWizard(me->charSheetP, spell)) : 0.0f;
        float dx = gx - mine->collision.pos.x, dz = gz - mine->collision.pos.z, d = _sqrtf(dx * dx + dz * dz);
        // (as the stick's: inside the battle's grid, then within the range from the caster)
        float maxX = get_byte_A_min1(&gCombatP->substruct), maxZ = get_combatSubstruct_byte_B_min1(&gCombatP->substruct);
        gx = gx < 0.0f ? 0.0f : gx > maxX ? maxX : gx;
        gz = gz < 0.0f ? 0.0f : gz > maxZ ? maxZ : gz;
        dx = gx - mine->collision.pos.x, dz = gz - mine->collision.pos.z, d = _sqrtf(dx * dx + dz * dz);
        if (d > range && d > 0.0f) gx = mine->collision.pos.x + dx / d * range, gz = mine->collision.pos.z + dz / d * range;
        gCombatP->SpellMarkerPos.x = gx;
        gCombatP->SpellMarkerPos.y = gz;
        Targets_Start(gCombatP->substruct2 + 1, me);
        sAimHeld = true;
        return click ? kA : 0;
    }
    return 0;
}
