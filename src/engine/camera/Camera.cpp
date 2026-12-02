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
#include "port/port_log.h"
#include "port/sprint.h"     // (U96) the follow's pace
#include <stdlib.h>
#include <stdio.h>
#include <string>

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

// PORT (B89; U35f replaces U35b/U35c/U35e; U79 the smoothing): where the picture is drawn from while walking. The
// game's rooms framed themselves with fixed room cameras; with them off while walking (port/pad.h) the follow camera
// is the player's and in a small room turns out through the walls. The camera itself is left to the game (moving it
// fought the game's follow every frame: the view jittered); only the view point changes: on the line from the aim to
// the camera, at an eased distance (the arm).
// Indoors (every map but the Overworld, also its open-air cells: U35g, B90) the arm stops 0.3 before the nearest wall
// on the camera's line and 1.0 past the nearest on two lines beside it, 0.2 to either side (the view's edges; a post
// across the line that ends within 1.6 of it on both sides doesn't count, U79b; every triangle, also flag
// 0x200's; not out over no floor, through a door's opening), and the closer it comes the higher it rises (to 0.5 at
// 0.6, never steeper than 55 degrees: U79c) to look down over the player's head, not through a ceiling.
// U79 (Jeremy 2026-11-30: "the camera pulling from objects ... pretty much impossible in the castle", "the trees ...
// really jerk the camera around"): U35f also looked along lines turned 12.5 and 25 degrees either way; a pillar or a
// table off to the side then pulled the view from 4.9 to 1.5 in six frames with the camera's own line clear (measured
// in Gwernia Castle's (7, 5)); those lines are gone (the two beside the line keep its edges off the walls). And the arm
// now moves at most 0.15 a frame in and 0.08 out (eased within that), so nothing snaps; it may come in faster (0.4 a
// frame; 1.2 at first: U79b, it still snapped round pillars) only when a wall crosses the camera's own line.
// On the Overworld the arm follows the game's own distance the
// same way: its follow camera stops dead at a tree's trunk and jumps back out (5.2 to 7.1 in one frame, measured at
// (11, 8)); the view now glides instead. In battle, a scene's camera or off the map: the camera's own place, as shipped.
// (U89) the last 10 seconds of the view's numbers, written into every F11 report (camera.txt): a camera that misbehaves
// is reported right after, so the report holds what it did (Jeremy's report 2026-12-01-182410, a spin in a small room
// not seen again on Linux; AMANN_CAMERA_LOG needs the environment, which didn't reach the game)
struct CamRec {
    u32 n;
    float aim[3], pos[3], view[3], full, centre, clear, arm, away, turn;
    s16 edge;
    u8 indoors, between;
    u8 held, mode;   // (U90) cam->holdCamera, cam->camera_mode
    float yaw;       // (U90) cam->yaw
};
static CamRec sCamRecs[600];
static u32 sCamRecCount = 0;
std::string Port_CameraRecentText() {
    std::string out = "# The view's last frames (Port_CameraViewPos, oldest first): aim (Alaron) x y z; the game's camera x y z; "
                      "full: their distance; centre / clear: how far the view may go (its own line / with the edge lines); "
                      "arm: the eased distance; edge: frames held by the edge lines only; away: Alaron running off; turn: "
                      "the avoiding turn (degrees a frame); between: something between; view: where it is drawn from; held: the camera "
                      "held (the stick or the mouse; 2 held); yaw: the turn since the hold began; mode: the game's camera mode\n";
    u32 have = sCamRecCount < 600 ? sCamRecCount : 600;
    char line[400];
    for (u32 i = sCamRecCount - have; i < sCamRecCount; i++) {
        const CamRec& r = sCamRecs[i % 600];
        snprintf(line, sizeof line, "%u%s aim %.3f %.3f %.3f cam %.3f %.3f %.3f full %.2f centre %.2f clear %.2f arm %.3f "
                 "edge %d away %.3f turn %.2f between %d view %.3f %.3f %.3f held %d yaw %.1f mode %d\n", r.n,
                 r.indoors ? "" : " (outdoors)", r.aim[0], r.aim[1], r.aim[2], r.pos[0], r.pos[1], r.pos[2], r.full,
                 r.centre, r.clear, r.arm, r.edge, r.away, r.turn, r.between, r.view[0], r.view[1], r.view[2], r.held,
                 r.yaw, r.mode);
        out += line;
    }
    return out;
}
static float sAvoidTurn = 0.0f;   // (U82) degrees a frame the free camera turns round an obstacle (+: towards +angle)
void Port_CameraViewPos(Camera_struct* cam, float delta, vec3f* out) {
    static float arm = -1.0f;    // the eased distance from the aim to the view point (-1: start again)
    static float lift = 0.0f;
    static vec3f lastAim;
    static vec3f off;            // (U86) the view point as drawn, from the aim (flat)
    static int edgeFrames = 0;   // (U86) frames in a row that only the view's edge lines have been short
    static const bool camLog = getenv("AMANN_CAMERA_LOG") != nullptr;
    *out = cam->pos;
    float dx = cam->pos.x - cam->aim.x, dy = cam->pos.y - cam->aim.y, dz = cam->pos.z - cam->aim.z;
    float full = _sqrtf(dx * dx + dy * dy + dz * dz);
    if (gGlobals.gameStateA != GameStateA_1 || !cam->borg_9 || full < 0.35f || gGlobals.scene.scriptcamera.counter1 != 0) {
        arm = -1.0f;
        lift = 0.0f;
        return;
    }
    bool indoors = (s16)gGlobals.gameVars.mapDatA != MAPA_Overworld;
    if (arm >= 0.0f && Vec3Dist(&lastAim, &cam->aim) > 3.0f) arm = -1.0f;   // a door, a warp: start again
    // (U86) how far the aim moved away from the camera since the last frame (the player running off)
    float away = arm < 0.0f || full < 0.001f ? 0.0f :
        ((cam->aim.x - lastAim.x) * -dx + (cam->aim.z - lastAim.z) * -dz) / full;
    if (away < 0.0f) away = 0.0f;
    lastAim = cam->aim;
    float clear = full, centre = full;   // how far the view may go; on the camera's own line
    bool between = false;
    // U91 (Jeremy's report 2026-12-02-142343: "the 'tree walls' around Alaron here should not be excluded because in the
    // opening shot it looks right through them"): the walls stop the view on the Overworld too (its forest walls,
    // cliffs, the ground of a hill behind), kept 1.2 from them (the Overworld's near plane is 1.0: closer, the wall
    // itself is cut away and seen through); no floor test there (open ground everywhere) and no turning round them
    const float margin = indoors ? 0.3f : 1.2f;
    {
        // (U84, Jeremy 2026-12-01: "I think I want the camera to go through the non-wall objects ... better than the
        // bouncing it still does near the crates and the table with flasks": an upright shape whose top is under 0.3
        // above the aim (Alaron's head) is something standing on the floor, not a wall: it doesn't stop the view)
        float wallTop = cam->aim.y + 0.3f;
        float fx = -dz, fz = dx, fl = _sqrtf(fx * fx + fz * fz);   // across the line, flat
        if (fl > 0.001f) fx /= fl, fz /= fl;
        else fx = 1.0f, fz = 0.0f;
        // how far a line beside the camera's own (offset o across it) runs before a wall, less 0.3; and not out over
        // no floor (a door's opening: beyond it the map has nothing to draw)
        auto reach = [&](float o) {
            vec3f from = {cam->aim.x + fx * o, cam->aim.y, cam->aim.z + fz * o};
            vec3f to = {cam->pos.x + fx * o, cam->pos.y, cam->pos.z + fz * o};
            float d = Port_CollisionNearestTall(cam->borg_9, &from, &to, wallTop) * full;
            for (float step = 0.2f; indoors && step < d; step += 0.2f) {
                float f = step / full;
                vec3f p = {from.x + (to.x - from.x) * f, from.y + (to.y - from.y) * f, from.z + (to.z - from.z) * f};
                // (U83: down to 3 below the aim, not 3 below the point: the line rises to a camera that rides 2 or more
                // over Alaron's head, so 3 below its far part found no floor in an ordinary room and pulled the view in;
                // measured in Gwernia Castle's (15, 7): the view held at 3.1 of 5.2 with nothing in its way)
                vec3f below = {p.x, (p.y < cam->aim.y ? p.y : cam->aim.y) - 3.0f, p.z};
                if (Port_CollisionNearest(cam->borg_9, &p, &below) >= 1.0f) return step - margin;
            }
            return !indoors && d >= full - 0.001f ? full : d - margin;   // (U91: outdoors, nothing hit: the whole way)
        };
        centre = reach(0.0f);
        // (a line 0.2 to either side: only the view's edge would touch a wall there; one beside the line lets the view
        // 1.0 past it; 0.5 before U79c: the walls beside the line drew the view in close)
        float edge = reach(-0.2f), edge2 = reach(0.2f);
        if (edge2 < edge) edge = edge2;
        clear = centre < edge + 1.0f ? centre : edge + 1.0f;
        // U79b (Jeremy's report 2026-11-30-175806: "going around pillars like these it still snaps the camera harshly"):
        // something across the camera's own line that ends on both sides within 1.6 of it (a line beside it, 0.6, 1.1 or
        // 1.6 across, on each side, runs on past it by 1) is a pillar or a post, not a wall: the view stays out, behind it,
        // for the moment the post hides the player (a doorway's jamb or a wall's end has wall on one side: it still counts)
        if (centre < full - 0.5f) {
            float side[2] = {-1.0f, -1.0f};   // each side's farthest line among the three
            for (int sgn = 0; sgn < 2; sgn++)
                for (int k = 0; k < 3; k++) {
                    float d = reach((sgn ? 1.0f : -1.0f) * (0.6f + 0.5f * k));
                    if (d > side[sgn]) side[sgn] = d;
                }
            if (side[0] > centre + 1.0f && side[1] > centre + 1.0f)
                clear = centre = side[0] < side[1] ? side[0] : side[1];
        }
        // U82 (Jeremy's report 2026-11-30-210059: "the camera is still pulling around as you move around with objects
        // around ... It is pretty agressive still"): the free camera (U81) comes to rest behind a statue or a table as
        // Alaron walks on, and the view then dives in to him (measured in Gwernia Castle's (15, 9): 4 to 0.5 and back
        // out in two seconds behind object 14). Still blocked: look 25 and 50 degrees round him either way; the side
        // that runs farther clear (by 1 or more) turns the camera that way, gently (Port_CameraAvoidTurn, used by
        // Actor.cpp), so it slides round the thing instead of diving in
        float turnWant = 0.0f;
        // (U83: only for something really between the camera and him: a line back from the camera meets it too, and the
        // camera itself is over the room's floor; the view limited by a lack of floor, or a camera out past the room's
        // own wall, turns nothing)
        vec3f backTo = cam->aim;
        vec3f camFloor = {cam->pos.x, cam->aim.y - 3.0f, cam->pos.z};
        between = indoors && clear < full - 0.5f && Port_CollisionNearestTall(cam->borg_9, &cam->pos, &backTo, wallTop) < 1.0f &&
                       Port_CollisionNearest(cam->borg_9, &cam->pos, &camFloor) < 1.0f;
        if (between) {
            float best[2] = {0.0f, 0.0f};
            for (int sgn = 0; sgn < 2; sgn++)
                for (int k = 1; k <= 2; k++) {
                    float ang = (sgn ? 1.0f : -1.0f) * 25.0f * k * DTOR_F, c = __cosf(ang), sn = __sinf(ang);
                    vec3f to = {cam->aim.x + dx * c - dz * sn, cam->pos.y, cam->aim.z + dx * sn + dz * c};
                    float d = Port_CollisionNearestTall(cam->borg_9, &cam->aim, &to, wallTop) * full - 0.3f;
                    if (d > best[sgn]) best[sgn] = d;
                }
            int sgn = best[1] > best[0] ? 1 : 0;
            if (best[sgn] > clear + 1.0f) turnWant = (sgn ? 1.0f : -1.0f) * 1.5f;
        }
        sAvoidTurn += (turnWant - sAvoidTurn) * 0.1f;
        if (clear < margin) clear = margin;
        if (centre < margin) centre = margin;
    }
    if (delta > 4.0f) delta = 4.0f;
    // U86 (Jeremy's report 2026-12-01-171153, running past the castle's slanted wall in (15, 7): the camera snaps
    // sideways, holds and then rushes out, and pulls in, "all 1 2 3"): (3) a view held in only by its edge lines (the
    // camera's own line is clear) comes in slowly, and only once that has lasted 4 frames; a wall across the camera's
    // own line still brings it in at once; (2) going out, the arm grows by at most a third of the player's running
    // away (standing, 0.04 a frame), so the view keeps moving with him and drifts out, instead of standing still while he runs
    // off and then rushing after him; (1) below, the view's direction from him turns at most 4 degrees a frame (more
    // for a big jump, a fifth of it): a jump of the game's camera glides, the camera stick (3 a frame) is unchanged
    bool edgeOnly = clear < arm && centre > clear + 0.1f && centre >= arm - 0.05f;
    edgeFrames = edgeOnly ? edgeFrames + 1 : 0;
    bool fresh = arm < 0.0f;   // (a start, a door, a warp: no glide from the last place)
    if (arm < 0.0f) arm = clear;
    else {
        float k = (clear < arm ? (edgeOnly ? 0.04f : 0.15f) : 0.06f) * delta;   // in sooner (a wall coming), out slowly
        if (k > 1.0f) k = 1.0f;
        float move = (clear - arm) * k;
        float maxIn = (arm > centre + 0.3f ? 0.4f : 0.15f) * delta;   // (U79b: 1.2 snapped)
        if (edgeOnly) maxIn = edgeFrames < 4 ? 0.0f : 0.04f * delta;
        float maxOut = away > 0.005f ? 0.005f * delta + away / 3.0f : 0.04f * delta;   // (running off: a third of it)
        if (maxOut > 0.08f * delta) maxOut = 0.08f * delta;
        if (move < -maxIn) move = -maxIn;
        if (move > maxOut) move = maxOut;
        arm += move;
    }
    float r = arm / full;
    out->x = cam->aim.x + dx * r;
    out->y = cam->aim.y + dy * r;
    out->z = cam->aim.z + dz * r;
    {   // (U86, 1) the direction glides
        float wx = out->x - cam->aim.x, wz = out->z - cam->aim.z, wl = _sqrtf(wx * wx + wz * wz);
        float ol = _sqrtf(off.x * off.x + off.z * off.z);
        if (!fresh && wl > 0.001f && ol > 0.001f) {
            float ax = off.x / ol, az = off.z / ol, bx = wx / wl, bz = wz / wl;
            float chord = _sqrtf((ax - bx) * (ax - bx) + (az - bz) * (az - bz));
            float ang = chord * (1.0f + chord * chord / 24.0f);   // (the angle between them, near enough)
            float limit = 4.0f * DTOR_F * delta * 0.5f;
            if (limit < 4.0f * DTOR_F) limit = 4.0f * DTOR_F;
            if (ang * 0.2f > limit) limit = ang * 0.2f;
            if (ang > limit) {
                float sgn = ax * bz - az * bx >= 0.0f ? 1.0f : -1.0f;
                float c = __cosf(limit * sgn), s = __sinf(limit * sgn);
                float nx = ax * c - az * s, nz = ax * s + az * c;
                out->x = cam->aim.x + nx * wl;
                out->z = cam->aim.z + nz * wl;
            }
        }
        off.x = out->x - cam->aim.x;
        off.z = out->z - cam->aim.z;
    }
    {   // (U89) the report's record
        CamRec& r = sCamRecs[sCamRecCount % 600];
        r.n = sCamRecCount++;
        r.aim[0] = cam->aim.x, r.aim[1] = cam->aim.y, r.aim[2] = cam->aim.z;
        r.pos[0] = cam->pos.x, r.pos[1] = cam->pos.y, r.pos[2] = cam->pos.z;
        r.view[0] = out->x, r.view[1] = out->y, r.view[2] = out->z;
        r.full = full, r.centre = centre, r.clear = clear, r.arm = arm, r.away = away, r.turn = sAvoidTurn;
        r.edge = (s16)(edgeFrames > 32767 ? 32767 : edgeFrames);
        r.indoors = indoors, r.between = between;
        r.held = (u8)cam->holdCamera, r.mode = (u8)cam->camera_mode, r.yaw = cam->yaw;
    }
    if (camLog)
        Port_Log("camera: aim %.3f %.3f %.3f full %.2f centre %.2f clear %.2f arm %.2f edge %d away %.3f turn %.2f view %.3f %.3f %.3f cam %.3f %.3f %.3f target %.3f %.3f mode %d held %d yaw %.1f gap %.3f pace %.2f",
                 cam->aim.x, cam->aim.y, cam->aim.z, full, centre, clear, arm, edgeFrames, away, sAvoidTurn, out->x,
                 out->y, out->z, cam->pos.x, cam->pos.y, cam->pos.z, cam->posTarget.x, cam->posTarget.z, (int)cam->camera_mode, (int)cam->holdCamera, cam->yaw,
                 _sqrtf((cam->aimTarget.x - cam->aim.x) * (cam->aimTarget.x - cam->aim.x) +
                        (cam->aimTarget.z - cam->aim.z) * (cam->aimTarget.z - cam->aim.z)), Port_SprintCameraPace());
    if (!indoors) {
        lift = 0.0f;
        return;
    }
    // over the head: by the eased ground distance (nothing at 1.2 and beyond, 0.5 at 0.6), under any ceiling, and never
    // so high that the view looks down more steeply than 55 degrees (U79c, Jeremy's report 2026-11-30-182103: "The
    // camera still zooms in on him too much. Sometimes almost straight down": it rose 1.3 at 0.6, U35c)
    float ground = _sqrtf(dx * dx + dz * dz) * r;
    float t = (1.2f - ground) / 0.6f;
    float want = t <= 0.0f ? 0.0f : t >= 1.0f ? 0.5f : t * 0.5f;
    float steepest = ground * 1.43f - dy * r;   // (tan 55: the height over the aim at most 1.43 x the ground distance)
    if (want > steepest) want = steepest < 0.0f ? 0.0f : steepest;
    if (want > 0.0f) {
        vec3f up = {out->x, out->y + want + 0.3f, out->z};
        float room = Port_CollisionNearest(cam->borg_9, out, &up) * (want + 0.3f) - 0.3f;
        if (room < want) want = room < 0.0f ? 0.0f : room;
    }
    float k = 0.15f * delta;
    if (k > 1.0f) k = 1.0f;
    lift += (want - lift) * k;
    out->y += lift;
}

float Port_CameraAvoidTurn() { return Port_CameraFree() ? sAvoidTurn : 0.0f; }   // (U82) see Camera.h

bool Port_CameraFree() {   // (U81) see Camera.h
    return gGlobals.gameStateA == GameStateA_1 && gGlobals.gameVars.gamemodeType == GameMode_Trek &&
           gGlobals.scene.scriptcamera.counter1 == 0;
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
    // PORT (U96): at a faster pace than the game's own (the sprint, RUN SPEED FASTER) the follow catches up as many
    // times faster, so it trails him by the gap it does at the game's own run (1 in a battle: port/sprint.h)
    const float pace = Port_SprintCameraPace();
    aimSpeed /= pace; posSpeed /= pace; aimMaxStep *= pace; posMaxStep *= pace;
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
    // PORT (U81): not while the camera is free (the view point comes in to the player instead: Port_CameraViewPos)
    if (keepDistance && cam->wallTimer == 0 && !Port_CameraFree() && Vec3Dist(&cam->pos, &cam->posTarget) < 1.0f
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
    const float pace = Port_SprintCameraPace();   // PORT (U96): as Mode1's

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
        AdjustAim(&cam->aim, &cam->aimTarget, 16.0f / pace, steps, 0.25f * pace);
        HeldCamera(cam, dir, steps, cam->distance, 0.0f, 5.0f);
        return;
    }
    cam->aimTarget.x = aim->x;
    cam->aimTarget.y = aim->y + cam->camHeight;
    cam->aimTarget.z = aim->z;
    AdjustAim(&cam->aim, &cam->aimTarget, 12.0f / pace, steps, 5.0f);
    Vec3Sub(&diff, &cam->aimTarget, &cam->restPoint);
    float distance = Vec3Length(&diff);
    if (cam->restRadius < distance) cam->leftRest = 1;
    if (distance > 0.25) {
        if (!Port_CameraFree()) ResetAngles(cam);   // PORT (U81): a free camera keeps its tilt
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
        if (toTarget < 0.5 && --cam->snapCount <= 0 && !Port_CameraFree()) ResetAngles(cam);   // PORT (U81)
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
    AdjustAim(&cam->pos, &cam->posTarget, 16.0f / pace, steps, 5.0f);
    if (cam->snapCount < 2 && checkWalls) {
        if (CheckCollision(cam->borg_9, &cam->pos, &cam->aim, 0.25f, NULL, NULL, 0))
            cam->canSeeAim = false;
        else
            cam->canSeeAim = true;
    }
    if (CheckCollision(cam->borg_9, &oldPos, &cam->pos, 0.25f, NULL, NULL, 1) && cam->snapCount == 1
        && cam->canSeeAim && !Port_CameraFree()) {   // PORT (U81)
        ResetAngles(cam);
    }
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

    static float sHeldYaw = 0.0f;   // PORT (U90)
    if (cam->holdCamera == 1) {
        cam->holdCamera = 2;
        cam->posTarget = cam->pos;
        sHeldYaw = 0.0f;   // (the yaw starts from 0 with each hold, ActorMove.cpp)
    }
    if (cam->holdCamera == 3) {
        cam->holdCamera = 0;
        cam->posTarget = cam->pos;
        sHeldYaw = cam->yaw;   // (U90: let go, the yaw back to 0: no turn this frame)
    }
    Vec3Sub(&diff, &cam->pos, &cam->aim);
    diff.y = 0.0f;
    float dist = Vec3Normalize(&diff);
    for (u16 i = 0; i < steps; i++) dist = dist - (dist - distance) * (1.0 / 32);
    if (Port_CameraFree() && (diff.x * diff.x + diff.z * diff.z) > 0.0001f) {
        // PORT (U90, Jeremy's reports 2026-12-01-182410 and -183632: "Camera spins quickly to the sides when movign
        // straight accross the room", "in the middle of the room"): held, the game turns the camera from the point it
        // stood at when the hold began (posTarget) by the yaw since; that point stays where it was in the room while
        // Alaron walks on, and the mouse holds the camera all the time it walks (port/pad.h: still, it holds it where
        // it is), so walking past that point swung the camera round him (measured in the report's camera.txt: the
        // game's camera 37 degrees a frame, 180 in 12 frames, as Alaron passed). Free, the camera turns from where it
        // is now by the yaw added this frame, as the free follow (U81) keeps its own side
        // (U94, Jeremy's report 2026-12-02-163630: "When running down the castle ramp it will spin you back towards
        // the castle": the game sets the yaw back to 0 when Alaron crosses into the next cell (GiveCameraToPlayer, and
        // ResetAngles); turned by the difference, the camera swung back by the whole turn so far (137 degrees in one
        // frame in its camera.txt, at the ramp's cell edge). A yaw set back to 0, or a jump no hand makes in a frame
        // (over 45 degrees: the stick and the mouse give at most 21), is a reset: no turn)
        float turned = cam->yaw - sHeldYaw;
        if ((cam->yaw == 0.0f && sHeldYaw != 0.0f) || turned > 45.0f || turned < -45.0f) turned = 0.0f;
        Vec2Set(&away, diff.x, diff.z);
        Vec2Normalize(&away);
        Vec2Rot(&away, turned);
        sHeldYaw = cam->yaw;
    } else {
        Vec3Sub(&diff, &cam->posTarget, &cam->aim);
        Vec2Set(&away, diff.x, diff.z);
        Vec2Normalize(&away);
        Vec2Rot(&away, cam->yaw);
    }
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
