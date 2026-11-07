// =============================================================================
// Engine: the game camera
//
// The camera has a position (pos) and a point it looks at (aim), and for
// both a target it slides towards (posTarget, aimTarget). Every frame
// ProcessGameCamera moves it in the current mode:
// - mode 0, the normal follow camera: the aim follows the player, the
//   camera keeps behind and above it at a set distance and angle, and avoids
//   walls;
// - mode 1, a free follow camera with its own distance limits;
// - mode 2 goes back to the previous mode, mode 3 holds still.
// holdCamera freezes the follow logic (for example while the player turns the
// camera); then HeldCamera keeps it at its distance and height around the aim.
// Orient works out the camera's direction (rotation, rotationXZ) afterwards.
// CreateFocusFromMultiple finds a point and distance from which several
// things (e.g. combat entities) can all be seen.
//
// Used by: the zone engine and game loop (gGlobals.gameVars.camera), combat.
//
// ROM: 0xA7060-0xA8680 (Rev 1); yaml name "camera"
// BUILD: camera a7060
// All 18 functions match.
// =============================================================================

#include "engine/camera/Camera.h"
#include "globals.h"
#include "lib/stringN64.h"
#include "engine/crash.h"

// Degrees to radians, as a float (mathN64.h's dtor is a double).
#define DTOR_F 0.017453f

// Put the camera at `pos` (now and as its target).
void Camera::SetPos(Camera_struct* cam, vec3f* pos) {
    Vec3Copy(pos, &cam->pos);
    Vec3Copy(pos, &cam->posTarget);
}

// Aim the camera at `pos` (now and as its target).
void Camera::SetAim(Camera_struct* cam, vec3f* pos) {
    Vec3Copy(pos, &cam->aim);
    Vec3Copy(pos, &cam->aimTarget);
}

// Set up a camera at `pos` on map `map`, in `mode`.
void Camera::Init(Camera_struct* cam, Borg9Data* map, vec3f* pos, u16 mode) {
    float zero = 0.0f;
    CLEAR(cam);
    cam->leftRest = 1;
    cam->restRadius = 3;
    cam->snapCount = 0;
    cam->aim.z = zero;
    cam->aim.y = zero;
    cam->aim.x = zero;
    cam->aimTarget.x = zero;
    cam->aimTarget.y = zero;
    cam->aimTarget.z = zero;
    cam->restPoint.x = zero;
    cam->restPoint.y = zero;
    cam->restPoint.z = zero;
    SetPos(cam, pos);
    cam->rotationXZ.y = zero;
    cam->rotation.z = zero;
    cam->rotation.y = zero;
    cam->pitchMin = zero;
    cam->canSeeAim = true;
    cam->wallTimer = 0;
    cam->camera_mode_prev = mode;
    cam->camera_mode = mode;
    cam->borg_9 = map;
    cam->rotationXZ.x = 1.0f;
    cam->rotation.x = 1.0f;
    cam->distance = 5.0f;
    cam->distanceDefault = 5.0f;
    cam->camHeight = 1.05f;
    cam->distanceMin = 3.0f;
    cam->pitchDefault = 15.0f;
    cam->pitch = 15.0f;
    cam->pitchMax = 45.0f;
    init_collisionTypeA(&cam->colTypeA);
    set_CollisionTypeB(&cam->colTypeB);
}

// Work out the camera's direction from its position and aim.
void Camera::Orient(Camera_struct* cam) {
    Vec3Sub(&cam->rotation, &cam->aim, &cam->pos);
    Vec2Set(&cam->rotationXZ, cam->rotation.x, cam->rotation.z);
    Vec3Normalize(&cam->rotation);
    Vec2Normalize(&cam->rotationXZ);
}

// Move `v` 1/f of the way towards `target`.
void Camera::Lerp(vec3f* v, vec3f* target, float f) {
    v->x = v->x - (v->x - target->x) / f;
    v->y = v->y - (v->y - target->y) / f;
    v->z = v->z - (v->z - target->z) / f;
}

// Move `pos` towards `target`, `steps` times: each step goes 1/speed of the
// way, but at most maxStep.
void Camera::AdjustAim(vec3f* pos, vec3f* target, float speed, s16 steps, float maxStep) {
    vec3f step;
    STACK_PAD(step);
    s16 i = 0;
    while (i < steps) {
        i++;  // (counted at the start, like the original)
        Vec3Sub(&step, pos, target);
        Vec3Scale(&step, 1.0 / speed);
        float length = Vec3Normalize(&step);
        if (maxStep < length) length = maxStep;
        Vec3Scale(&step, length);
        Vec3Sub(pos, pos, &step);
    }
}

// Remember `pos` (raised to the camera's height) as the point the camera rests at.
void Camera::SetRestPoint(Camera_struct* cam, vec3f* pos) {
    cam->restPoint.x = pos->x;
    cam->restPoint.y = pos->y + cam->camHeight;
    cam->restPoint.z = pos->z;
    cam->leftRest = 0;
}

// Reset the camera's angles to the defaults (if allowed).
void Camera::ResetAngles(Camera_struct* cam) {
    cam->snapCount = 0;
    if (cam->canSeeAim) {
        cam->yaw = 0.0f;
        cam->pitch = cam->pitchDefault;
    }
}

// Work out where the camera wants to be: `distance` behind the aim,
// raised by the angle `pitch` (kept between pitchMin and pitchMax).
void Camera::GetFollowPos(Camera_struct* cam, vec3f* out) {
    FLOOR(cam->pitch, cam->pitchMin);
    CIEL(cam->pitch, cam->pitchMax);
    out->x = cam->aim.x - cam->rotationXZ.x * cam->distance;
    out->y = cam->aim.y + __sinf((180.0f - cam->pitch) * DTOR_F) * cam->distance;
    out->z = cam->aim.z - cam->rotationXZ.y * cam->distance;
}

// Like GetFollowPos, but in direction `dir` turned by the angle yaw.
void Camera::GetTurnedFollowPos(Camera_struct* cam, vec3f* out, vec3f* dir) {
    float sine = __sinf(cam->yaw * DTOR_F);
    float cosine = __cosf(cam->yaw * DTOR_F);
    float x = cosine * dir->x + sine * dir->z;
    out->x = x;
    out->z = cosine * dir->z - sine * dir->x;
    out->x = cam->aim.x + x * cam->distance;
    out->y = cam->aim.y + __sinf((180.0f - cam->pitch) * DTOR_F) * cam->distance;
    out->z = cam->aim.z + out->z * cam->distance;
}

// PORT (U35b, B89): indoors (a sky that isn't the outdoor one) the camera kept out of the walls. The game's rooms framed themselves with fixed
// room cameras; with them off while walking (port/pad.h) the follow camera is the player's, and its own wall test only
// slides it 1/8 of the way a frame (HeldCamera) or tests only its last step (Mode0, Mode1), so a turn swung it out through
// a small room's wall (the camera tour: a black strip of the void beyond, the room seen through a wall, or nothing).
// Here the line from the aim to the camera is tested against every triangle (also those the camera's test skips,
// flag 0x200) and the camera is put just inside the first wall it crosses, again until the line is clear (4 tries).
// U35c: 0.6 inside (at 0.3 the wall stood nearer than the near clip: a black edge of the void in ~16 tour shots); and
// close to the player (a wall at his back) the view rises to look down over his head (Port_CameraViewLift).
static float sPortViewLiftTarget = 0.0f;   // U35c: how high the view should rise now (0 outdoors, in battle...)
static bool Port_CameraKeepInside(Camera_struct* cam) {
    // (indoors the camera is mode 0 too; the map only: a battle frames its fighters as shipped)
    if (gGlobals.sky.Type == SkyTypeOutdoor || gGlobals.gameStateA != GameStateA_1 || !cam->borg_9) {
        sPortViewLiftTarget = 0.0f;
        return false;
    }
    static vec3f sLastInside;          // U35e: the camera's last spot inside the room
    static bool sLastInsideOk = false;
    bool moved = false;
    for (int i = 0; i < 4; i++) {
        vec3f hit, normal;
        if (!CheckCollision(cam->borg_9, &cam->aim, &cam->pos, 0.25f, &hit, &normal, 0)) break;
        // 0.6 inside the wall; U35e: where the player stands closer to it than that (a door's arrival spot), 0.3
        // (the near plane is 0.2 indoors since U35d). Never nearer the aim than the margin (a wall touching the
        // player's own sphere: SceneSetCameraLookAt stops the game when the camera and its aim meet).
        bool placed = false;
        for (float margin = 0.6f; margin > 0.2f && !placed; margin -= 0.3f) {
            vec3f to = {hit.x + normal.x * margin, hit.y + normal.y * margin, hit.z + normal.z * margin};
            float dx = to.x - cam->aim.x, dz = to.z - cam->aim.z;
            if (dx * dx + dz * dz < margin * margin) continue;
            cam->pos = to;
            moved = placed = true;
        }
        if (!placed) break;
    }
    // U35e: still outside (no room behind the player): back to the last spot inside the room, if it still is (the
    // stick's turn stops at that wall instead of going through it, until the player steps away)
    vec3f hit, normal;
    if (!CheckCollision(cam->borg_9, &cam->aim, &cam->pos, 0.25f, &hit, &normal, 0)) {
        sLastInside = cam->pos;
        sLastInsideOk = true;
    } else if (sLastInsideOk) {
        float dx = sLastInside.x - cam->aim.x, dz = sLastInside.z - cam->aim.z;
        if (dx * dx + dz * dz >= 0.3f * 0.3f &&
            !CheckCollision(cam->borg_9, &cam->aim, &sLastInside, 0.25f, &hit, &normal, 0)) {
            cam->pos = sLastInside;
            moved = true;
        }
    }
    // U35c: the closer the camera stands to the player (on the ground), the higher the view: nothing at 1.8 and
    // beyond, 1.3 above at 0.6 (the closest it gets)
    float dx = cam->pos.x - cam->aim.x, dz = cam->pos.z - cam->aim.z;
    float d = _sqrtf(dx * dx + dz * dz);
    float t = (1.8f - d) / 1.2f;
    sPortViewLiftTarget = t <= 0.0f ? 0.0f : t >= 1.0f ? 1.3f : t * 1.3f;
    return moved;
}

// U35c: the height added to the camera's position for the view this frame (ZoneEngine's SceneSetCameraLookAt; the
// camera's own position, its follow and wall logic, are untouched). Eased towards the target, about a fifth of a
// second to settle, so a wall at the player's back raises the view smoothly; and not up through a ceiling.
float Port_CameraViewLift(Camera_struct* cam, float delta) {
    static float lift = 0.0f;
    float k = 0.08f * delta;
    if (k > 1.0f) k = 1.0f;
    lift += (sPortViewLiftTarget - lift) * k;
    if (lift < 0.01f) return lift = 0.0f, 0.0f;
    if (cam->borg_9 && gGlobals.sky.Type != SkyTypeOutdoor) {
        vec3f up = {cam->pos.x, cam->pos.y + lift + 0.3f, cam->pos.z}, hit, normal;
        if (CheckCollision(cam->borg_9, &cam->pos, &up, 0.1f, &hit, &normal, 0)) {
            float room = hit.y - cam->pos.y - 0.3f;
            if (room < 0.0f) room = 0.0f;
            if (room < lift) return room;
        }
    }
    return lift;
}

// Camera mode 1: follow `aim` at a distance between minDist and maxDist.
void Camera::Mode1(Camera_struct* cam, vec3f* aim, vec3f* dir, s16 steps, float minDist,
                   float maxDist, float minHeight, float maxHeight, float height, float wallDist,
                   float aimSpeed, float posSpeed, float aimMaxStep, float posMaxStep,
                   u16 turn, u16 keepDistance) {
    vec2f aim2D;
    STACK_PAD(aim2D);
    vec2f pos2D;
    STACK_PAD(pos2D);
    vec2f away;
    STACK_PAD(away);
    vec3f hit;
    STACK_PAD(hit);
    vec3f normal;
    STACK_PAD(normal);
    vec3f oldPos;
    STACK_PAD(oldPos);
    vec3f flat;
    STACK_PAD(flat);
    vec3f tryPos;
    STACK_PAD(tryPos);
    vec3f wallHit;
    STACK_PAD(wallHit);

    oldPos = cam->pos;
    Vec3Copy(aim, &cam->aimTarget);
    cam->aimTarget.y += cam->camHeight;
    AdjustAim(&cam->aim, &cam->aimTarget, aimSpeed, steps, aimMaxStep);
    if (cam->holdCamera) {
        HeldCamera(cam, dir, steps, wallDist, minHeight, maxHeight);
        return;
    }
    if (keepDistance) cam->posTarget.y = cam->aimTarget.y + height;
    AdjustAim(&cam->pos, &cam->posTarget, posSpeed, steps, posMaxStep);
    // keep the target position between minDist and maxDist from the aim
    Vec2Set(&aim2D, cam->aimTarget.x, cam->aimTarget.z);
    Vec2Set(&pos2D, cam->posTarget.x, cam->posTarget.z);
    Vec2Sub(&away, &pos2D, &aim2D);
    float distance = Vec2Normalize(&away);
    // PORT (D-01, the door tour): straight above or below the aim the push below has no direction (a door whose
    // camera point is its arrival point: the Chaos Isle tower's ladder "fromL2"); out behind the player then
    if (distance < 0.01f) {
        Vec2Set(&away, -dir->x, -dir->z);
        if (Vec2Normalize(&away) < 0.01f) Vec2Set(&away, 0.0f, -1.0f);
    }
    if (keepDistance) {
        if (distance < minDist)
            Vec3Set(&cam->posTarget, aim2D.x + minDist * away.x, cam->posTarget.y,
                    aim2D.y + minDist * away.y);
        if (maxDist < distance)
            Vec3Set(&cam->posTarget, aim2D.x + maxDist * away.x, cam->posTarget.y,
                    aim2D.y + maxDist * away.y);
    }
    // not closer than minDist on the ground
    Vec3Sub(&flat, &cam->pos, &cam->aim);
    flat.y = 0.0f;
    float flatLength = Vec3Normalize(&flat);
    if (flatLength < 0.01f) {   // PORT (D-01): the same: out behind the player (the ROM's camera climbed through its
        // aim at the same x and z, and the game stopped: "SceneSetCameraLookAt: Focus, and Camera at same Spot!")
        Vec3Set(&flat, -dir->x, 0.0f, -dir->z);
        if (Vec3Normalize(&flat) < 0.01f) Vec3Set(&flat, 0.0f, 0.0f, -1.0f);
    }
    if (flatLength < minDist) {
        cam->pos.x = cam->aim.x + flat.x * minDist;
        cam->pos.z = cam->aim.z + flat.z * minDist;
    }
    // stop in front of walls
    if (CheckCollision(cam->borg_9, &oldPos, &cam->pos, 0.25f, &hit, &normal, 1)) {
        Vec3Scale(&normal, 0.25f);
        Vec3Sum(&hit, &hit, &normal);
        cam->pos = hit;
    }
    if (turn) {
        Vec3Sub(&cam->pos, &cam->pos, &cam->aim);
        Vec3Sub(&cam->posTarget, &cam->posTarget, &cam->aim);
        Vec3TurnTowardXZ(&cam->pos, &cam->posTarget, steps * DTOR_F);
        Vec3Sum(&cam->pos, &cam->pos, &cam->aim);
        Vec3Sum(&cam->posTarget, &cam->posTarget, &cam->aim);
    }
    if (cam->wallTimer) {
        cam->wallTimer -= steps;
        if (cam->wallTimer < 0) cam->wallTimer = 0;
    }
    // stuck behind a wall: try a new place behind the player (then wait 300 frames)
    if (keepDistance && cam->wallTimer == 0 && Vec3Dist(&cam->pos, &cam->posTarget) < 1.0f
        && CheckCollision(cam->borg_9, &cam->aim, &cam->posTarget, 0.25f, NULL, NULL, 1)) {
        cam->wallTimer = 300;
        Vec2Set(&away, dir->x, dir->z);
        Vec2Normalize(&away);
        Vec3Set(&tryPos, aim2D.x + wallDist * away.x, cam->posTarget.y, aim2D.y + wallDist * away.y);
        if (!CheckCollision(cam->borg_9, &cam->aim, &tryPos, 0.25f, &wallHit, NULL, 1))
            Vec3Copy(&tryPos, &cam->posTarget);
        else
            Vec3Copy(&wallHit, &cam->posTarget);
    }
    if (Port_CameraKeepInside(cam)) cam->posTarget = cam->pos;   // PORT (U35b, B89)
    Orient(cam);
}

// Camera mode 0: the normal follow camera (aim at `aim`, look along `dir`).
void Camera::Mode0(Camera_struct* cam, vec3f* aim, vec3f* dir, s16 steps, u16 checkWalls) {
    vec3f target;
    STACK_PAD(target);
    vec3f diff;
    STACK_PAD(diff);
    vec3f oldPos;
    STACK_PAD(oldPos);
    float turnSpeed = 0.0f;  // never changed in the game (the turn code below never runs)

    oldPos = cam->pos;
    if (cam->distanceTimer) {
        cam->distanceTimer -= steps;
        if (cam->distanceTimer <= 0) {
            cam->distanceTimer = 0;
            cam->distance = cam->distanceDefault;
        }
    }
    if (cam->holdCamera) {
        if (cam->holdCamera != 2) cam->pitch = 0.0f;
        Vec3Copy(aim, &cam->aimTarget);
        cam->aimTarget.y += cam->camHeight;
        AdjustAim(&cam->aim, &cam->aimTarget, 16.0f, steps, 0.25f);
        HeldCamera(cam, dir, steps, cam->distance, 0.0f, 5.0f);
        return;
    }
    cam->aimTarget.x = aim->x;
    cam->aimTarget.y = aim->y + cam->camHeight;
    cam->aimTarget.z = aim->z;
    AdjustAim(&cam->aim, &cam->aimTarget, 12.0f, steps, 5.0f);
    Vec3Sub(&diff, &cam->aimTarget, &cam->restPoint);
    float distance = Vec3Length(&diff);
    if (cam->restRadius < distance) cam->leftRest = 1;
    if (distance > 0.25) {
        ResetAngles(cam);
        cam->leftRest = 0;
    }
    Orient(cam);
    GetFollowPos(cam, &cam->posTarget);
    GetTurnedFollowPos(cam, &target, dir);
    float speed;
    if (cam->leftRest) {
        speed = 16.0f;
    } else {
        speed = (cam->restRadius - distance) / cam->restRadius * 128.0f + 16.0f;
        if (speed < 16.0f) speed = 16.0f;
    }
    if (cam->snapCount) {
        float toTarget = Vec3Dist(&cam->posTarget, &target);
        speed = 5.0f;
        if (toTarget < 0.5 && --cam->snapCount <= 0) ResetAngles(cam);
    }
    AdjustAim(&cam->posTarget, &target, speed, steps, 5.0f);
    // not closer than distanceMin on the ground
    Vec3Sub(&diff, &cam->pos, &cam->aim);
    diff.y = 0.0f;
    if (Vec3Normalize(&diff) < cam->distanceMin) {
        cam->pos.x = cam->aim.x + diff.x * cam->distanceMin;
        cam->pos.z = cam->aim.z + diff.z * cam->distanceMin;
    }
    if (turnSpeed > 0.0f) {
        Vec3Sub(&cam->pos, &cam->pos, &cam->aim);
        Vec3Sub(&cam->posTarget, &cam->posTarget, &cam->aim);
        Vec3TurnTowardXZ(&cam->pos, &cam->posTarget, turnSpeed * steps);
        Vec3Sum(&cam->pos, &cam->pos, &cam->aim);
        Vec3Sum(&cam->posTarget, &cam->posTarget, &cam->aim);
    }
    AdjustAim(&cam->pos, &cam->posTarget, 16.0f, steps, 5.0f);
    if (cam->snapCount < 2 && checkWalls) {
        if (CheckCollision(cam->borg_9, &cam->pos, &cam->aim, 0.25f, NULL, NULL, 0))
            cam->canSeeAim = false;
        else
            cam->canSeeAim = true;
    }
    if (CheckCollision(cam->borg_9, &oldPos, &cam->pos, 0.25f, NULL, NULL, 1) && cam->snapCount == 1
        && cam->canSeeAim) {
        ResetAngles(cam);
    }
    Port_CameraKeepInside(cam);   // PORT (U35b, B89): indoors, never through a wall
    Orient(cam);
}

// Held camera: keep `distance` from the aim (turned by yaw) and a height
// between aim.y + minHeight and aim.y + maxHeight.
void Camera::HeldCamera(Camera_struct* cam, vec3f* dir, s16 steps, float distance,
                          float minHeight, float maxHeight) {
    vec3f diff;
    STACK_PAD(diff);
    vec2f aim2D;
    STACK_PAD(aim2D);
    vec2f pos2D;
    STACK_PAD(pos2D);
    vec3f hit;
    STACK_PAD(hit);
    vec3f normal;
    STACK_PAD(normal);
    vec2f away;
    STACK_PAD(away);
    vec2f hit2D;
    STACK_PAD(hit2D);

    if (cam->holdCamera == 1) {
        cam->holdCamera = 2;
        cam->posTarget = cam->pos;
    }
    if (cam->holdCamera == 3) {
        cam->holdCamera = 0;
        cam->posTarget = cam->pos;
    }
    Vec3Sub(&diff, &cam->pos, &cam->aim);
    diff.y = 0.0f;
    float dist = Vec3Normalize(&diff);
    for (u16 i = 0; i < steps; i++) dist = dist - (dist - distance) * (1.0 / 32);
    Vec3Sub(&diff, &cam->posTarget, &cam->aim);
    Vec2Set(&away, diff.x, diff.z);
    Vec2Normalize(&away);
    Vec2Rot(&away, cam->yaw);
    Vec2Scale(&away, dist);
    Vec3Set(&cam->pos, away.x + cam->aim.x, cam->posTarget.y, away.y + cam->aim.z);
    // a wall in the way: move closer
    if (CheckCollision(cam->borg_9, &cam->aim, &cam->pos, 0.25f, &hit, &normal, 1)) {
        Vec3Scale(&normal, -0.25f);
        Vec3Sum(&hit, &hit, &normal);
        Vec3Sub(&diff, &hit, &cam->aim);
        Vec2Set(&hit2D, diff.x, diff.z);
        dist = dist - (dist - Vec2Length(&hit2D)) * 0.125;
        Vec2Normalize(&away);
        Vec2Scale(&away, dist);
        Vec3Set(&cam->pos, away.x + cam->aim.x, cam->posTarget.y, away.y + cam->aim.z);
    }
    Port_CameraKeepInside(cam);   // PORT (U35b, B89): indoors, never through a wall
    // at least 0.5 away from the aim
    Vec2Set(&aim2D, cam->aim.x, cam->aim.z);
    Vec2Set(&pos2D, cam->pos.x, cam->pos.z);
    Vec2Sub(&away, &pos2D, &aim2D);
    if (Vec2Normalize(&away) < 0.5)
        Vec3Set(&cam->pos, aim2D.x + away.x * 0.5, cam->pos.y, aim2D.y + away.y * 0.5);
    // height
    float y = cam->pos.y + cam->pitch / 10.0f;
    float low = cam->aim.y + minHeight;
    cam->pos.y = y;
    if (y < low) {
        cam->pos.y = low;
        cam->pitch = (low - cam->posTarget.y) * 10.0f;
    }
    float high = cam->aim.y + maxHeight;
    if (high < cam->pos.y) {
        cam->pos.y = high;
        cam->pitch = (high - cam->posTarget.y) * 10.0f;
    }
    Orient(cam);
}

// Camera mode 2 does nothing before going back to the previous mode.
void NOOP_800b134c(Camera_struct* cam) {
}

// Change the camera mode (remembering the old one).
void Camera::SetMode(Camera_struct* cam, u16 mode) {
    if (cam->camera_mode != mode) {
        cam->camera_mode_prev = cam->camera_mode;
        cam->camera_mode = mode;
    }
}

// Go back to the previous camera mode.
void Camera::RevertMode(Camera_struct* cam) {
    cam->camera_mode = cam->camera_mode_prev;
}

// Move the camera for this frame in its current mode.
void Camera::ProcessGameCamera(Camera_struct* cam, vec3f* aim, vec3f* dir, s16 steps, u16 checkWalls) {
    switch (cam->camera_mode) {
        default:  // (written first: the ROM has this block before the others)
            CRASH("ProcessGameCamera", "Unknown Mode");
            break;
        case 0:
            Mode0(cam, aim, dir, steps, checkWalls);
            break;
        case 1:
            Mode1(cam, aim, dir, steps, 2.0f, 4.0f, 0.5f, 2.5f, 1.5f, 3.0f, 16.0f, 32.0f, 0.25f, 0.1f,
                  1, 1);
            break;
        case 2:
            NOOP_800b134c(cam);
            RevertMode(cam);
            break;
        case 3:
            break;
    }
}

// Find the middle point between the two things farthest from the centre of
// `points`, the direction to look from (outDir), and return how far away the
// camera must be to see them with the view angle `angle` (degrees).
float Camera::CreateFocusFromMultiple(vec3f* out, vec2f* outDir, vec3f** points, s16 count,
                                      float angle) {
    vec3f center;
    STACK_PAD(center);

    if (count < 2) CRASH("../src/camera.cpp", "numFoci < 2");
    angle -= 8.0f;
    angle *= 0.5f;
    if ((s32)(angle * 100.0f) % 9000 == 0) angle += 1.0f;  // no exact multiple of 90 degrees
    Vec3Set(&center, 0.0f, 0.0f, 0.0f);
    float n = count;
    s16 i;
    for (i = 0; i < count; i++) Vec3Sum(&center, &center, points[i]);
    Vec3Scale(&center, 1.0 / n);
    float dist;  // (one variable for every distance below, like the original)
    // the farthest (first) and second farthest (second) from the centre
    s16 first = 0;
    s16 second = 0;
    float firstDist = 0.0f;
    float secondDist = 0.0f;
    for (i = 0; i < count; i++) {
        dist = Vec3Dist(&center, points[i]);
        if (firstDist < dist) {
            second = first;
            secondDist = firstDist;
            first = i;
            firstDist = dist;
        } else if (secondDist < dist) {
            second = i;
            secondDist = dist;
        }
    }
    Vec3Sum(out, points[first], points[second]);
    Vec3Scale(out, 0.5f);
    Vec3Sub(&center, out, points[first]);
    outDir->x = center.z > 0.0f ? -center.z : center.z;
    outDir->y = center.x > 0.0f ? center.x : -center.x;
    Vec2Normalize(outDir);
    dist = Vec3Dist(out, points[first]) + 4.0f;
    // the half view angle in radians
    // (written this way to match the original: firstDist reused for it; a separate
    // value would take other float registers)
    firstDist = angle * DTOR_F;
    return dist / (__sinf(firstDist) / __cosf(firstDist));
}
