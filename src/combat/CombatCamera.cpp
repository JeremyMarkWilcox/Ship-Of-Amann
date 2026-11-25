// =============================================================================
// Combat: the camera during battles
//
// processCombatCamera runs every frame of a battle. At the start it puts the
// camera behind the first fighter, looking at the nearest enemy. Then it
// follows the fighter whose turn it is (or the spell marker while a spell is
// aimed), using the camera's follow mode (Camera::Mode1). For special moments
// (set_camera_playerdata_focus) it frames two actors instead. The camera is
// kept from sinking into the ground (combat_camera_func).
//
// Used by: combat (each frame), spells and attacks (two-actor shots).
//
// ROM: 0x8DDE0-0x8E920 (Rev 1); yaml name "combat/camera"
// Data: camera_PlayerData_A/B/flag, combatCameraFlag2, FLOAT_800f1de0,
//   SHORT_800f1de4 and gCameraCombatStartFlag belong to this file; their
//   definitions wait in src/pending_globals/combat_CombatCamera.cpp.
// BUILD: combat/camera 8dde0
// =============================================================================

#include "port/mouse_menu.h"   // PORT (U46e)
#include "globals.h"
#include "combat/CombatCamera.h"
#include "combat/CombatStruct.h"
#include "engine/mathN64.h"

// Frame the two actors a and b (until clear_camera_playerdata_focus).
void set_camera_playerdata_focus(playerData* a, playerData* b) {
    camera_PlayerData_A = a;
    camera_PlayerData_B = b;
    camera_PlayerData_flag = true;
}

// Go back to the normal combat camera.
void clear_camera_playerdata_focus(void) {
    camera_PlayerData_B = NULL;
    camera_PlayerData_A = NULL;
    camera_PlayerData_flag = false;
}

// Move point a (raised a bit) 4 units further away from point b.
void camera_collision_far(vec3f* a, vec3f* b) {
    vec3f away;
    STACK_PAD(away);
    a->y += 1.5;
    Vec3Sub(&away, a, b);
    Vec3Normalize(&away);
    Vec3Scale(&away, 4.0f);
    Vec3Sum(a, a, &away);
}

// Keep the camera at least 1 unit above the ground below it. For 10 frames
// after losing the ground it keeps using the last ground height.
void combat_camera_func(Camera_struct* cam, Borg9Data* map) {
    vec3f ground;
    STACK_PAD(ground);
    vec3f above = cam->pos;
    STACK_PAD(above);
    vec3f below = cam->pos;
    STACK_PAD(below);
    above.y += 2.0f;
    below.y -= 2.0f;
    if (combatCameraFlag2) combatCameraFlag2--;
    u16 hit = CheckCollision(map, &above, &below, 0.5f, &ground, NULL, true);
    // written this way to match the original: the second test reads its own
    // copy of hit, so GCC keeps both tests (the ROM tests hit twice)
    u16 foundGround = hit;
    if (!hit && !combatCameraFlag2) return;
    // lost the ground a moment ago: keep using the last ground height
    if (!foundGround && combatCameraFlag2) ground.y = FLOAT_800f1de0;
    if (cam->pos.y - ground.y < 1.0f) cam->posTarget.y = cam->pos.y = ground.y + 1.0f;
    if (hit) {
        combatCameraFlag2 = 10;
        FLOAT_800f1de0 = ground.y;
    }
    else combatCameraFlag2 = 0;
}

// Frame camera_PlayerData_A and camera_PlayerData_B (raise the aim by `height`).
void calc_camera_playerdata_focus(Camera_struct* camera, float height) {
    vec3f posA;
    STACK_PAD(posA);
    vec3f posB;
    STACK_PAD(posB);
    vec3f dir;
    STACK_PAD(dir);
    vec3f half;
    STACK_PAD(half);
    vec3f left;
    STACK_PAD(left);
    vec3f right;
    STACK_PAD(right);

    posA = camera_PlayerData_A->collision.pos;
    posB = camera_PlayerData_B->collision.pos;
    if (camera_PlayerData_flag == 1) {
        camera_PlayerData_flag++;
        if ((s16)camera_PlayerData_A->ID == (s16)camera_PlayerData_B->ID) posA.x -= 1.0f;
        if (Vec3Dist(&posA, &posB) > 5.0f) camera_collision_far(&posA, &posB);
        else {
            // aim between them, and put the camera to the side that is nearer
            Vec3Sub(&dir, &posA, &posB);
            float dist = Vec3Normalize(&dir);
            half = dir;
            Vec3Scale(&half, dist * 0.5f);
            half.y += height;
            Vec3Sum(&posB, &posB, &half);
            Vec3Scale(&dir, 6.0f);
            Vec3Set(&left, posB.x + dir.z, posB.y + 2.0f, posB.z - dir.x);
            Vec3Set(&right, posB.x - dir.z, posB.y + 2.0f, posB.z + dir.x);
            float distLeft = Vec3Dist(&camera->pos, &left);
            float distRight = Vec3Dist(&camera->pos, &right);
            if (distLeft < distRight) posA = left;
            else posA = right;
        }
        if (Vec3Dist(&posA, &camera->pos) > 15.0f) Camera::SetPos(camera, &posA);
        else camera->posTarget = posA;
        camera->aimTarget = posB;
    }
    combat_camera_func(camera, gGlobals.gameVars.borg9DatPointer);
    Camera::Lerp(&camera->pos, &camera->posTarget, 8.0f);
    Camera::Lerp(&camera->aim, &camera->aimTarget, 4.0f);
    Camera::Orient(camera);
}

// Find the enemy nearest to `actor`; its position goes to `pos`. False if none.
u32 FindNearestEnemy(PlayerHandler* handler, playerData* actor, vec3f* pos) {
    u32 found = false;
    float nearest = 10000.0f;
    for (u16 i = 0; i < handler->max_player; i++) {
        playerData* other = &handler->combatActors[i];
        if (other->state && !other->combatAlly) {
            float dist = Vec3Dist(&actor->collision.pos, &other->collision.pos);
            if (!(dist >= nearest)) {
                *pos = other->collision.pos;
                found = true;
                nearest = dist;
            }
        }
    }
    return found;
}

// Put the camera 8 units behind `actor`, on the far side from `pos` (at once if `now`).
void CameraBehindActor(PlayerHandler* handler, playerData* actor, vec3f* pos, Camera_struct* cam, u16 now) {
    vec3f diff;
    STACK_PAD(diff);
    vec2f flat;
    STACK_PAD(flat);
    vec3f camPos;
    STACK_PAD(camPos);

    if (now) Camera::SetAim(cam, &handler->combatActors[handler->cameraFocus].collision.pos);
    Vec3Sub(&diff, &actor->collision.pos, pos);
    Vec2Set(&flat, diff.x, diff.z);
    Vec2Normalize(&flat);
    camPos = actor->collision.pos;
    camPos.x += flat.x * 8.0f;
    camPos.y += 1.5;
    camPos.z += flat.y * 8.0f;
    if (now) Camera::SetPos(cam, &camPos);
    else cam->posTarget = camPos;
}

// The combat camera, each frame.
void processCombatCamera(PlayerHandler* handler) {
    vec3f enemyPos;
    STACK_PAD(enemyPos);
    vec3f enemyPos2;
    STACK_PAD(enemyPos2);
    vec3f focus;
    STACK_PAD(focus);
    vec3f oldTarget;
    STACK_PAD(oldTarget);
    vec3f facing;
    STACK_PAD(facing);
    vec2f toTarget;
    STACK_PAD(toTarget);
    vec2f aim;
    STACK_PAD(aim);
    vec2f target;
    STACK_PAD(target);

    Camera_struct* cam = handler->camera;
    Camera::SetMode(cam, 4);
    // the first frame: behind the first fighter, looking at the nearest enemy
    if (gCameraCombatStartFlag) {
        // (written this way to match the original: one entity variable for both lookups; it decides the registers)
        CombatEntity* ent = gCombatP->current_Ent;
        playerData* first = gGlobals.combatActors[ent->index];
        if (first->combatAlly == 0) {
            ent = gCombatP->combatEnts[0];
            first = gGlobals.combatActors[ent->index];
        }
        if (FindNearestEnemy(handler, first, &enemyPos)) CameraBehindActor(handler, first, &enemyPos, cam, true);
        gCameraCombatStartFlag = false;
        SHORT_800f1de4 = -1;
    }
    if (camera_PlayerData_flag != 0) {
        playerData* focused = &handler->combatActors[handler->cameraFocus];
        calc_camera_playerdata_focus(cam, gEntityDB->GetHeightMinPoint2(focused->ent_ID) - focused->scaleRad);
    }
    else if (handler->cameraFocus != -1) {
        bool pullBack = false;
        playerData* actor = gGlobals.combatActors[gCombatP->current_Ent->index];
        if (actor && (pullBack = actor->combatAlly == 0, actor->combatAlly != 0)) {
            // a new ally's turn: look past them at the nearest enemy
            if (SHORT_800f1de4 == -1 || SHORT_800f1de4 != (s16)actor->ID) {
                SHORT_800f1de4 = actor->ID;
                if (FindNearestEnemy(handler, actor, &enemyPos2)) CameraBehindActor(handler, actor, &enemyPos2, cam, false);
            }
        }
        focus = handler->combatActors[handler->cameraFocus].collision.pos;
        oldTarget = cam->posTarget;
        u16 follow = true;
        float nearDist = 4.0f;
        float farDist = 10.0f;
        u8 state = gGlobals.combatBytes[0];
        if (state == CombatState_18 || state == CombatState_11) {
            // aiming a spell: look at the spell marker from further away
            focus.x = gCombatP->SpellMarkerPos.x;
            focus.z = gCombatP->SpellMarkerPos.y;
            pullBack = false;
            nearDist = 8.0f;
            farDist = 16.0f;
        }
        if (state == CombatState_9 && Vec3Dist(&focus, &actor->collision.pos) > 5.0f) {
            follow = false;
            pullBack = false;
            cam->posTarget = actor->collision.pos;
            camera_collision_far(&cam->posTarget, &focus);
        }
        facing.x = handler->combatActors[handler->cameraFocus].facing.x;
        facing.y = 0.0f;
        facing.z = handler->combatActors[handler->cameraFocus].facing.y;
        if (!Port_MouseBattleCameraHeld()) {   // PORT (U46e): held still while the mouse aims
            Camera::Mode1(cam, &focus, &facing, gGlobals.delta, nearDist, farDist, 0.5f, 8.0f, 2.0f, 8.0f, 16.0f,
                          32.0f, 1.0f, 0.5f, 0, follow);
            combat_camera_func(cam, gGlobals.gameVars.borg9DatPointer);
        }
        if (pullBack) {
            // an enemy's turn: keep the camera at least 4 units from where it aims
            Vec2Set(&aim, cam->aim.x, cam->aim.z);
            Vec2Set(&target, oldTarget.x, oldTarget.z);
            Vec2Sub(&toTarget, &target, &aim);
            if (Vec2Normalize(&toTarget) < 4.0f) {
                Vec2Scale(&toTarget, 4.0f);
                Vec2Sum(&target, &aim, &toTarget);
                Vec3Set(&oldTarget, target.x, oldTarget.y, target.y);
            }
            Camera::SetPos(cam, &oldTarget);
            combat_camera_func(cam, gGlobals.gameVars.borg9DatPointer);
            Camera::Orient(cam);
        }
    }
}
