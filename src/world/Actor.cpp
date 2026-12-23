// =============================================================================
// World: actors (the people and creatures that walk around the map)
//
// Every character on the map (Alaron, party members, monsters, villagers) is
// an actor (`playerData`). The player handler (PHANDLE) owns a fixed pool of
// them. This file sets them up and frees them, moves them each frame (scale
// and tint fades, animation, collision, pushing each other apart), draws them
// with their shadows and lights, and attaches items (weapons, shields, hats)
// to their hands.
//
// Used by: the zone engine (ProcessPlayers, renderPlayers), combat, dialogue,
// the wanderers and the audio keys.
//
// ROM: 0x12330-0x15A20 (Rev 1), file name in the ROM: "./src/player.cpp"
// =============================================================================
// BUILD: actor 12330

#include "globals.h"
#include "combat/CombatCamera.h"
#include "combat/Visuals.h"
#include "world/vobjects.h"
#include "port/picture.h"   // PORT (stage H3)
#include "port/sprint.h"   // PORT (stage I0): sprinting
#include "port/tools.h"    // PORT (stage T11): noclip
#include "port/port_log.h"

#define FILENAME "./src/player.cpp"

// True if the actor's model is a flying creature (they keep animating even
// when far away in combat).
u8 Actor::IsFlyingModel(playerData *p) {
    u16 flyingModels[] = {BORG7_Bat,     BORG7_Wyvern,  BORG7_Harpy,     BORG7_DryadF,   BORG7_DryadM,
                          BORG7_Pandara, BORG7_Gryphon, BORG7_Manticore, BORG7_Scorpion, 0};
    STACK_PAD(flyingModels);
    for (u16 *model = flyingModels; *model != 0;) {
        if (p->borg7 == *model++) return true;
    }
    return false;
}

// The offset of one of the 3x3 loaded map cells from the centre cell.
// `index` holds the column in its high nibble and the row in its low bits
// (0 = minus one cell, 1 = centre, 2 = plus one cell).
void MapCellOffset(u8 index, vec2f *out) {
    switch (index >> 4) {
        case 0: out->x = -gGlobals.gameVars.mapCellSize.x; break;
        case 1: out->x = 0.0f; break;
        case 2: out->x = gGlobals.gameVars.mapCellSize.x; break;
    }
    switch (index & 3) {
        case 0: out->y = -gGlobals.gameVars.mapCellSize.y; break;
        case 1: out->y = 0.0f; break;
        case 2: out->y = gGlobals.gameVars.mapCellSize.y; break;
    }
}

// The actor's position measured from the centre map cell.
void Actor::GetPosOnLoadedMap(playerData *p, vec3f *out) {
    vec2f offset;
    STACK_PAD(offset);
    Vec3Copy(&p->collision.pos, out);
    MapCellOffset(p->zoneDatByte, &offset);
    out->x += offset.x;
    out->z += offset.y;
}

// Move a 2D position from map cell `cell` into centre-cell coordinates.
void Actor::AddPosOnLoadedMap(u8 cell, vec2f *pos) {
    vec2f offset;
    STACK_PAD(offset);
    MapCellOffset(cell, &offset);
    Vec2Sum(pos, pos, &offset);
}

// Move a position from centre-cell coordinates into map cell `cell`.
void Actor::SubPosOnLoadedMap(u8 cell, vec3f *pos) {
    vec2f offset;
    STACK_PAD(offset);
    MapCellOffset(cell, &offset);
    pos->x -= offset.x;
    pos->z -= offset.y;
}

// Put the actor on the ground below it. With `nearHeight` set, only look
// 1 unit around `height`; otherwise search from +100 to -100, and if nothing
// is found, nudge the actor a little and try again (up to 4 times).
// PORT (K11b, B13): is there something to stand on below the actor's position (down to y -150)?
static bool Port_GroundBelow(playerData *p, float x, float y, float z) {
    vec3f from, to, hitPos, hitNormal;
    from.x = to.x = x;
    from.z = to.z = z;
    from.y = y + 1.0f;
    to.y = y - 150.0f;
    return ::CheckCollision(GetCollisionZone(p->zoneDatByte), &from, &to, p->collision.radius, &hitPos, &hitNormal, 1) != 0;
}
// PORT (K11b, B13): the nearest reference point of the actor's map with ground below it (placed spots: door
// targets, spawn points), or NULL.
static voxelObject *Port_NearestGroundedRefpoint(playerData *p) {
    Borg9Data *map = GetCollisionZone(p->zoneDatByte);
    if (map == NULL) return NULL;
    voxelObject *best = NULL;
    float bestDist = 1e30f;
    for (u16 i = 0; i < map->voxelObjCount; i++) {
        voxelObject *v = &map->voxelObjs[i];
        if (v->header.type != VOXEL_ReferencePoint) continue;
        float dx = v->header.pos.x - p->collision.pos.x, dz = v->header.pos.z - p->collision.pos.z;
        float d = dx * dx + dz * dz;
        if (d < bestDist && Port_GroundBelow(p, v->header.pos.x, v->header.pos.y, v->header.pos.z)) {
            bestDist = d;
            best = v;
        }
    }
    return best;
}
static bool gPortRescued;   // PORT (K11b): a rescue was done this fall (cleared when he touches ground)

// PORT FIX (2026-12-22): stuck in a corner of steep ground. Steep ground (types 1 and 2) pulls him down 0.03 more each
// frame, and in a corner of it (two slopes, or a slope and a wall) he comes to rest with that pull still on: a "fall" of
// 0.05 to 0.1 a frame, too fast to walk (ProcessActors' test, -0.048) and too slow for the rescue (-0.3). From then on the
// stick only turned him, running in place, until a save was loaded. A random player walking the Overworld was caught so
// about once an hour, at a different place each time. Now, after a quarter of a second of pushing the stick without
// getting anywhere, he walks as if he stood there, level or down but not up (steep ground stays the barrier it is); and if
// three seconds of that don't bring him out, whichever way he pushes, he is put back on the last level ground he stood on, as
// the rescue does after a bad fall. (Whichever way: someone who runs up against a hillside and keeps the stick there isn't
// stuck, he only has to turn round; he was moved all the same, once in some sixty times of holding the stick eight seconds.
// One who only ever pushes one way is put back after fifteen seconds.)
namespace {
struct PortFirmPlace {
    vec3f pos;
    int map, x, y;
    bool known;
};
PortFirmPlace sFirm[2];        // the last two level places he stood on, more than a unit apart: [0] the later one
bool sFirmOtherGame;           // they are another game's (Port_FirmPlacesForget)
vec3f sWedgeAt;                // where he is held (he shakes a little there), then where he was caught
s16 sWedgeRest, sWedgePull;    // frames of pushing the stick there, and how many of them with the pull on
s16 sWedgeTried;               // frames of trying to walk out
s16 sWedgeWay[8];              // and of those, the frames facing each of eight ways
s16 sWedgeStood;               // frames in a row without the pull
bool sWedged;
vec3f sWedgeLast;              // the last place he was caught at, and the lowest of that row of them (a few steps apart)
f32 sWedgeLow;
vec3f sRescuedFrom;            // the last rescue, and how many there were around it
int sRescues;
vec3f sFallSpot;               // where the last fall's rescue put him, and how many in a row put him about there without a
int sFalls;                    // second of not falling in between
s16 sFallStood;

// Put him on level ground he stood on (not where he is caught). Without any known, or caught around here a third time: on the
// nearest place he walked before (the game notes one every ten units, the last 15), eight units off at least; and without
// one (a save made while he was caught) on the nearest reference point (a place the game itself puts people).
void Port_WedgeRescue(playerData *p) {
    const int map = gGlobals.gameVars.mapDatA, x = gGlobals.gameVars.mapShort1, y = gGlobals.gameVars.mapShort2;
    sRescues = Vec3Dist(&sRescuedFrom, &p->collision.pos) < 10.0f ? sRescues + 1 : 1;
    sRescuedFrom = p->collision.pos;
    const PortFirmPlace *to = NULL;
    for (int i = 0; i < 2 && !to && sRescues < 3; i++) {
        PortFirmPlace *f = &sFirm[i];
        if (!f->known || f->map != map) continue;
        if (f->x == x && f->y == y && (Vec3Dist(&f->pos, &p->collision.pos) < 1.5f || !Port_GroundBelow(p, f->pos.x, f->pos.y, f->pos.z)))
            continue;
        to = f;
    }
    PortFirmPlace walked;
    if (!to) {
        const vec2f &cell = gGlobals.gameVars.mapCellSize;
        f32 best = 0.0f;
        for (u16 i = 0; i < 15; i++) {
            const mapFloatDat &m = gGlobals.gameVars.MapFloatDats[i];
            if (m.mapDatA != map) continue;
            vec3f at = m.playerVec3;
            at.x += cell.x * (m.MapShort1 - x);
            at.z += cell.y * (m.MapShort2 - y);
            const f32 dist = Vec3Dist(&at, &p->collision.pos);
            if (dist < 8.0f || (to && dist >= best)) continue;
            if (m.MapShort1 == x && m.MapShort2 == y && !Port_GroundBelow(p, at.x, at.y, at.z)) continue;   // (they are noted in a fall too)
            best = dist;
            walked = {m.playerVec3, map, m.MapShort1, m.MapShort2, true};
            to = &walked;
        }
    }
    vec3f spot;
    if (to) spot = to->pos;
    else {
        voxelObject *ref = Port_NearestGroundedRefpoint(p);
        if (!ref) return;
        spot = ref->header.pos;
        spot.y += 1.0f;
    }
    Port_Log("rescue: caught at (%.1f, %.1f, %.1f) of cell (%d, %d): back to (%.1f, %.1f, %.1f)%s", p->collision.pos.x, p->collision.pos.y,
             p->collision.pos.z, x, y, spot.x, spot.y, spot.z, !to ? ", a reference point" : to->x != x || to->y != y ? " of another cell, loaded" : "");
    Vec3Set(&p->collision.vel, 0.0f, 0.0f, 0.0f);
    if (to && (to->x != x || to->y != y)) set_teleport_obj_loadgame((s16)map, (s16)to->x, (s16)to->y, &spot);
    else p->collision.pos = spot;
}

// He falls, and the rescue is due: is it the third in a row that would put him on about the same place?
bool Port_FallsAgain() {
    sFalls = Vec3Dist(&sFallSpot, &player_coords[1]) < 3.0f ? sFalls + 1 : 1;
    sFallSpot = player_coords[1];
    return sFalls >= 3;
}

// Has he tried to get out on every side? A third of a second each way (a run gets clear of the place in a quarter), and no
// three of the eight ways next to each other left out: pushing up, left and right only leaves the way back.
bool Port_WedgeTriedAround() {
    for (int i = 0; i < 8; i++)
        if (sWedgeWay[i] < 20 && sWedgeWay[(i + 1) % 8] < 20 && sWedgeWay[(i + 2) % 8] < 20) return false;
    return true;
}

// Each frame for Alaron, once his sphere has moved: true while he may walk although the pull is on.
bool Port_WedgeWalk(playerData *p, s16 delta, bool world) {
    vec3f *pos = &p->collision.pos;
    const bool steep = (u16)(p->Ground_type - 1) < 2, touching = p->collision.hits != 0;
    const bool pull = p->collision.vel.y <= -0.048f;
    sFallStood = pull ? 0 : sFallStood + delta;
    if (sFallStood > 60) sFalls = sFallStood = 0;
    const bool pushed = p->ani_type == AniType_Walk || p->ani_type == AniType_Run || p->ani_type == AniType_Sneak;
    if (world && touching && !steep && p->collision.vel.y > -0.01f &&
        (!sFirm[0].known || sFirm[0].map != gGlobals.gameVars.mapDatA || sFirm[0].x != gGlobals.gameVars.mapShort1 ||
         sFirm[0].y != gGlobals.gameVars.mapShort2 || Vec3Dist(&sFirm[0].pos, pos) > 1.0f)) {
        sFirm[1] = sFirm[0];
        sFirm[0] = {*pos, gGlobals.gameVars.mapDatA, gGlobals.gameVars.mapShort1, gGlobals.gameVars.mapShort2, true};
    }
    if (!sWedged) {
        if (Vec3Dist(&sWedgeAt, pos) > 0.3f) {   // (he gets somewhere, or falls freely)
            sWedgeAt = *pos;
            sWedgeRest = sWedgePull = 0;
            return false;
        }
        if (!pushed) return false;
        sWedgeRest += delta;
        if (pull) sWedgePull += delta;
        if (sWedgeRest < 15) return false;
        if (sWedgePull * 3 < sWedgeRest) {   // (a wall, on ground he can stand on)
            sWedgeRest = sWedgePull = 0;
            return false;
        }
        sWedged = true;
        sWedgeTried = sWedgeStood = 0;
        for (s16 &way : sWedgeWay) way = 0;
        if (Vec3Dist(&sWedgeLast, pos) > 6.0f || pos->y < sWedgeLow) sWedgeLow = pos->y;
        sWedgeLast = *pos;
        Port_Log("stuck at (%.2f, %.2f, %.2f) of cell (%d, %d), falling %.3f at rest: he may walk", pos->x, pos->y, pos->z,
                 gGlobals.gameVars.mapShort1, gGlobals.gameVars.mapShort2, p->collision.vel.y);
    }
    sWedgeStood = pull ? 0 : sWedgeStood + delta;
    if (pushed && sWedgeTried < 30000) {
        sWedgeTried += delta;
        const f32 x = p->facing.x, z = p->facing.y, ax = x < 0.0f ? -x : x, az = z < 0.0f ? -z : z;
        // (the eight ways: along an axis when that one is more than 2.4 times the other, else between two)
        sWedgeWay[az > 2.4f * ax ? (z > 0.0f ? 0 : 4) : ax > 2.4f * az ? (x > 0.0f ? 2 : 6) : x > 0.0f ? (z > 0.0f ? 1 : 3) : z > 0.0f ? 7 : 5] += delta;
    }
    const bool out = Vec3Dist(&sWedgeAt, pos) > 1.5f || sWedgeStood > 20;
    if (out || (sWedgeTried >= 180 && Port_WedgeTriedAround()) || sWedgeTried >= 900) {   // (one way only: after fifteen seconds)
        if (!out && world) Port_WedgeRescue(p);
        sWedged = false;
        sWedgeRest = sWedgePull = 0;
        return false;
    }
    return pos->y < sWedgeLow + 0.5f;
}
} // namespace

// PORT FIX: a save was loaded, or a new game begins: the level places are the game's before it. (A save made while he was
// stuck, loaded after playing on elsewhere: he was put where the other game had been.) They go as he is made for its map.
void Port_FirmPlacesForget() {
    sFirmOtherGame = true;
}

u8 Actor::CheckCollision(playerData *p, float height, s16 nearHeight, u16 attempt) {
    vec3f from;
    STACK_PAD(from);
    vec3f to;
    STACK_PAD(to);
    vec3f hitPos;
    STACK_PAD(hitPos);
    vec3f hitNormal;
    STACK_PAD(hitNormal);
    from = p->collision.pos;
    to = p->collision.pos;
    if (nearHeight) {
        from.y = height + 1.0;
        to.y = height - 1.0;
    } else {
        from.y = 100.0f;
        to.y = -100.0f;
    }
    if (::CheckCollision(GetCollisionZone(p->zoneDatByte), &from, &to, p->collision.radius, &hitPos, &hitNormal, 1)) {
        p->collision.pos.x = hitPos.x + hitNormal.x * p->collision.radius;
        p->collision.pos.y = hitPos.y + 0.01 + hitNormal.y * p->collision.radius;
        p->collision.pos.z = hitPos.z + hitNormal.z * p->collision.radius;
        return true;
    }
    if (nearHeight) return CheckCollision(p, 0.0f, 0, attempt + 1);
    if (attempt >= 4) return false;  // give up
    float angle = RAND.GetFloat0ToX(6.283186f);
    float dist = RAND.GetFloat0ToX(0.25f);
    p->collision.pos.x += (__sinf(angle) + 1.0f) * 0.5f * dist;
    p->collision.pos.z += (__cosf(angle) + 1.0f) * 0.5f * dist;
    return CheckCollision(p, 0.0f, 0, attempt + 1);
}

// Reset an actor slot to its defaults (Alaron's entity, no model, standing).
void Actor::Init(playerData *p, s16 id) {
    CLEAR(p);
    p->shadowAlpha = 0xff;
    p->ID = id;
    p->borg7 = -1;
    p->nextBorg7 = -1;
    p->prevFinishedAniType = 1;
    p->ani_type = 0;
    p->lastAniType = 0;
    p->finishedAniType = 0;
    p->zoneDatByte = ZoneCenter;
    p->flags = 0;
    p->scale = 1.0f;
    p->facing.y = 1.0f;
    p->facing.x = 1.0f;
    MemsetController(&p->controller);
    ClearInputMoveFlags(p);
    UnsetFlag(p, ACTOR_2);
    Vec3Set(&p->vec3_0x48, 0.0f, 0.0f, 1.0f);
    Vec3Copy(&p->vec3_0x48, &p->vec3_0x3c);
    set_collisionSphere(&p->collision, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
    collisionTypeA *colA = &p->colTypeA;
    init_collisionTypeA(colA);
    SpeedProperty *speed = &p->colTypeB;
    set_CollisionTypeB(speed);
    p->envprop.colA = colA;
    p->collision.envProps = &p->envprop;
    p->envprop.Speed = speed;
    p->collision.envProps->colA->friction = 0.0f;
    p->collision.envProps->colA->bounce = 1.0f;
    p->collision.envProps->colA->skin = 0.0f;
    p->collision.envProps->colA->unusedC = 0.0f;
    p->collision.envProps->colA->unused10 = 0.0f;
    speed->gravity.y = -0.003f;
    p->collision.link = p;
    p->ent_ID = entityList[EntInd_Alaron] + (DB_ENTITY << 8);  // (added, not or-ed)
    p->Ent_index = EntInd_Alaron;
    p->voxelReach = 100.0f;
    Vec3Set(&p->CombatTint, 1.0f, 1.0f, 1.0f);
    p->tintScale = 0.0f;
    p->tintScaleMod = 0.0f;
    p->isDying = false;
}

// Set up the player handler with a pool of `maxPlayers` actors, the shadow
// texture and the audio keys.
void InitPlayerHandler(Camera_struct *cam, s16 maxPlayers, s32 shadowTexture) {
    PlayerHandler *handler = &PHANDLE;
    if (handler->initFlag) CRASH("InitPlayerHandler", "Player Handler is already Initialized.");
    if (maxPlayers > PLAYER_ABS_MAXPLAYERS) CRASH("InitPlayerHandler", "Too Many Players..\nover PLAYER_ABS_MAXPLAYERS");
    CLEAR(handler);
    handler->initFlag = true;
    handler->max_player = maxPlayers;
    if (handler->max_player) {
        ALLOCS(handler->combatActors, handler->max_player * sizeof(playerData), 351);
        N64memset(handler->combatActors, 0, handler->max_player * sizeof(playerData));
    } else
        handler->combatActors = NULL;
    handler->cameraFocus = -1;
    handler->camera = cam;
    handler->playerCount = 0;
    handler->float_0x68 = 50.0f;
    handler->shadowDist = 50.0f;
    for (s16 i = 0; i < handler->max_player; i++) {
        handler->freeSlots[i] = i;
        Actor::Init(&handler->combatActors[i], i);
    }
    if (shadowTexture) handler->shadowTexture = (Borg1Header *)getBorgItem(shadowTexture);
    handler->audiokey = load_audiokey();
}

// Free every actor, the textures and the audio keys.
void FreePlayerHandler() {
    PlayerHandler *handler = &PHANDLE;
    if (handler->initFlag == 0) CRASH("FreePlayerHandler", "Player Handler Not Initialized!");
    handler->initFlag = 0;
    Actor::remove_flagged_playerdata();
    if (handler->shadowTexture) FREEQB1(handler->shadowTexture);
    if (handler->shadowTexture2) FREEQB1(handler->shadowTexture2);
    Audiokey_free(handler->audiokey);
    handler->audiokey = NULL;
    if (handler->combatActors) HFREE(handler->combatActors, 415);
}

// Draw the actor's round shadow on the ground below it. It shrinks and fades
// the higher the actor is above the ground.
Gfx *Actor::CalculateShadow(playerData *p, Gfx *g, float lift, u8 alpha) {
    vec3f hitPos;
    STACK_PAD(hitPos);
    vec3f hitNormal;
    STACK_PAD(hitNormal);
    vec3f from;
    STACK_PAD(from);
    vec3f to;
    STACK_PAD(to);
    vec3f mapPos;
    STACK_PAD(mapPos);
    vec2f scale;
    STACK_PAD(scale);
    from = p->collision.pos;
    from.y += 0.05;
    to = from;
    to.y -= 3.0f;
    float radius = p->scaleRad;
    GetPosOnLoadedMap(p, &mapPos);
    if (!::CheckCollision(GetCollisionZone(p->zoneDatByte), &from, &to, 0.5f, &hitPos, &hitNormal, 1)) {
        p->shadowObj.pos.x = mapPos.x;
        p->shadowObj.pos.z = mapPos.z;
        return PlaneObj_Render(g, &p->shadowObj, &p->shadowObj.pos, &p->shadowObj.rot, &p->shadowObj.scale);
    }
    hitPos.x = mapPos.x + hitNormal.x * lift;
    hitPos.y += hitNormal.y * lift;
    hitPos.z = mapPos.z + hitNormal.z * lift;
    float fade = Vec3Dist(&mapPos, &hitPos) - radius;  // height above the ground
    fade = (3.0f - fade) / 3.0f;
    if (fade > 1.0f) fade = 1.0f;
    float size = (radius + radius) * fade;
    float darkness = fade * 160.0f;
    scale.y = size;
    scale.x = size;
    p->shadowObj.vertCols[3].R = 0;
    p->shadowObj.vertCols[2].R = 0;
    p->shadowObj.vertCols[1].R = 0;
    p->shadowObj.vertCols[0].R = 0;
    p->shadowObj.vertCols[3].G = 0;
    p->shadowObj.vertCols[2].G = 0;
    p->shadowObj.vertCols[1].G = 0;
    p->shadowObj.vertCols[0].G = 0;
    p->shadowObj.vertCols[3].B = 0;
    p->shadowObj.vertCols[2].B = 0;
    p->shadowObj.vertCols[1].B = 0;
    p->shadowObj.vertCols[0].B = 0;
    u32 a = darkness * (float)((float)alpha / 255.0);
    p->shadowObj.vertCols[3].A = a;
    p->shadowObj.vertCols[2].A = a;
    p->shadowObj.vertCols[1].A = a;
    p->shadowObj.vertCols[0].A = a;
    p->shadowObj.UScale = 1;
    return PlaneObj_Render(g, &p->shadowObj, &hitPos, &hitNormal, &scale);
}

// The shadow's alpha: fades out over the last 2 units of the shadow distance,
// and never above the actor's own shadow alpha.
u8 PlayerShadowAlpha(PlayerHandler *handler, playerData *p, float dist, u8 alpha) {
    if (handler->shadowDist - 2.0f < dist) alpha = (handler->shadowDist - dist) * 0.5f * 255.0f;
    u8 ret = p->shadowAlpha;
    if (alpha < ret) ret = alpha;
    return ret;
}

// Draw the shadows of all actors near the camera.
Gfx *renderPlayerShadows(PlayerHandler *handler, Gfx *g) {
    vec3f pos;
    STACK_PAD(pos);
    if (handler->shadowTexture) {
        g = PlaneObj_SetupGfx(g, 10);
        g = PrepareTexture(g, handler->shadowTexture, Graphics::GetBufferChoice());
        g = loadTextureImage(g, handler->shadowTexture, NULL);
        for (s16 i = 0; i < handler->max_player; i++) {
            playerData *p = &handler->combatActors[i];
            if (p->state) {
                Actor::GetPosOnLoadedMap(p, &pos);
                float dist = Vec3Dist(&handler->camera->aim, &pos);
                if (dist < handler->shadowDist) {
                    p->shadowObj.borg1p = handler->shadowTexture;
                    if (p->isAlaron)
                        g = Actor::CalculateShadow(p, g, 0.0f, PlayerShadowAlpha(handler, p, dist, 0x80));
                    else {
                        // other actors' shadows fade out within 10 units of the camera's aim
                        float aimDist = Vec3Dist(&p->collision.pos, &handler->camera->aim);
                        if (aimDist < 10.0f)
                            g = Actor::CalculateShadow(p, g, 0.0f,
                                                       PlayerShadowAlpha(handler, p, dist, 0x80) * (1.0f - aimDist / 10.0f));
                    }
                }
            }
        }
    }
    return g;
}

// Stop and free one of the actor's two sound slots.
void playerdata_remove_dcm(playerData *p, u16 slot) {
    DCMSub2 *sound = &p->dcmDat[slot];
    if (sound->borg12) {
        DCM::Remove(sound->id, sound->index);
        FREEQB12(sound->borg12);
        sound->id = 0;
        sound->index = 0;
    }
}

// Stop and free both of the actor's sound slots.
void playerdata_remove_both_dcm(playerData *p) {
    for (u16 i = 0; i < 2; i++) playerdata_remove_dcm(p, i);
}

// Load a sound for the actor into its next sound slot. Type 0 picks a random
// sound of an audio key entry; types 1 and 2 load sound `index` of their table.
DCMSub2 *AllocPlayerAudio(playerData *p, audioKeyEntryB *entry, u16 type, u16 index) {
    u16 pick = 0;
    Borg12Header *sound = NULL;
    if (index == 0 && entry) pick = RAND.randAudio(entry->arrLen);
    switch (type) {
        case 0: sound = loadBorg12(u32_ARRAY_800eec98[entry->arr[pick]]); break;
        case 1: sound = loadBorg12(u32_ARRAY_800eee18[index]); break;
        case 2: sound = loadBorg12(u32_ARRAY_800ef010[index]); break;
        default: CRASH("AllocPlayerAudio", "Invalid Audio Type");
    }
    p->dcmDatIndex = (p->dcmDatIndex + 1) % 2;
    playerdata_remove_dcm(p, p->dcmDatIndex);
    p->dcmDat[p->dcmDatIndex].borg12 = sound;
    return &p->dcmDat[p->dcmDatIndex];
}

// True if the actor is petrified and stands still (its animation is frozen).
u8 IsFrozen(playerData *p) {
    if (!p->petrified) return false;
    // PORT (the battle tour, BT-03): not until the animation it is in has finished. A hold spell (Frozen Doom, Web of
    // Starlight, Wall of Bones) holds its target as the hit lands; the N64 ran 2-3 ticks a frame, so the target's
    // reaction started before the next frame's reset to standing and played out. At one tick a frame the reset came
    // first, the target counted as held mid-reaction, its last animation never came back to 0, and FinishAttack waited
    // for it for ever: the battle hung.
    if (p->lastAniType != 0) return false;
    if (p->ani_type != 0) return false;
    return p->startAniType == 0;
}

// Move every actor one frame: camera, scale and tint fades, death fade-out,
// loading or freeing the models of far actors, input and movement, collision,
// animation, and keeping actors apart.
void ProcessPlayers(PlayerHandler *handler, s16 delta) {
    vec3f facing;
    STACK_PAD(facing);
    vec3f mapPos;
    STACK_PAD(mapPos);
    vec2f camPos;
    STACK_PAD(camPos);
    vec2f camAim;
    STACK_PAD(camAim);
    vec2f posXZ;
    STACK_PAD(posXZ);
    vec3f oldPos;
    STACK_PAD(oldPos);
    vec3f focus;
    STACK_PAD(focus);
    vec2f focusDir;
    STACK_PAD(focusDir);
    vec3f below;
    STACK_PAD(below);
    float overlap;
    s16 i;
    playerData *p;

    // (declared in this order: the compiler gives them stack slots in the ROM's order)
    vec3f *aim;
    u16 moved = 0;
    collisionSphere *sphere;

    ProcessPlayersTally = 0;
    for (i = 0; i < handler->max_player; i++) {
        p = &handler->combatActors[i];
        if (p->state && (p->flags & ACTOR_800)) Camera::AddPosToList(&p->collision.pos);
    }
    switch (gGlobals.gameVars.gamemodeType) {
    case GameMode_Trek:
        if (handler->cameraFocus != -1) {
            // written this way to match the original: the actor's offset is added to the pool's
            // address (offset first), not the other way round as &combatActors[i] would
            playerData *target = (playerData *)(handler->cameraFocus * sizeof(playerData) + (uintptr_t)handler->combatActors);   // PORT: uintptr_t (was a 32-bit cast of a pointer)
            facing.x = target->facing.x;
            facing.y = 0.0f;
            facing.z = target->facing.y;
            if (Port_CameraFree()) {   // PORT (U81): followed from the camera's own side, not behind the facing
                float cx = handler->camera->pos.x - handler->camera->aim.x, cz = handler->camera->pos.z - handler->camera->aim.z;
                float cl = _sqrtf(cx * cx + cz * cz);
                if (cl > 0.01f) facing.x = cx / cl, facing.z = cz / cl;
                // (U82) turned round him, away from something in the view's way (as Port_CameraViewPos looked: x' =
                // x cos - z sin, z' = x sin + z cos)
                float turn = Port_CameraAvoidTurn() * delta * 0.017453f;   // (degrees to radians)
                if (turn != 0.0f && handler->camera->holdCamera == 0) {
                    float c = __cosf(turn), sn = __sinf(turn), fx = facing.x;
                    facing.x = fx * c - facing.z * sn;
                    facing.z = fx * sn + facing.z * c;
                }
            }
            Camera::ProcessGameCamera(handler->camera, &target->collision.pos, &facing, delta, 1);
        } else if (gGlobals.gameVars.camPtrArraySize) {
            // no actor to follow: aim at the middle of the listed positions
            float range = Camera::CreateFocusFromMultiple(&focus, &focusDir, gGlobals.gameVars.camPtrArray,
                                                          gGlobals.gameVars.camPtrArraySize, 75.0f);
            handler->camera->distance = range;
            if (range < 5.0f) handler->camera->distance = 5.0f;
            facing.x = focusDir.x;
            facing.y = 0.0f;
            facing.z = focusDir.y;
            handler->camera->snapCount = 1;
            Camera::SetRestPoint(handler->camera, &focus);
            Camera::ProcessGameCamera(handler->camera, &focus, &facing, delta, 0);
            handler->camera->distance = handler->camera->distanceDefault;
        }
        break;
    case GameMode_Combat:
        processCombatCamera(handler);
        break;
    }
    Vec2Set(&camPos, gCamera.pos.x, gCamera.pos.z);
    Vec2Set(&camAim, gCamera.aim.x, gCamera.aim.z);
    gGlobals.gameVars.camPtrArraySize = 0;
    aim = &handler->camera->aim;
    for (i = 0; i < handler->max_player; i++) {
        p = &handler->combatActors[i];
        oldPos = p->collision.pos;
        if (p->borg7 == BORG7_Cradawgh) {
            Gsprintf("Scale: %3.2f\nScaleRad: %3.2f\nSphere Rad: %3.2f\n", p->scale, p->scaleRad, p->collision.radius);
            N64PRINT(gGlobals.text);
        }
        if (p->state == 0 && !(p->flags & ACTOR_100)) continue;

        // grow or shrink towards the target scale
        if (p->scaleChange != 0.0f) {
            float change = p->scaleChange;
            float scale = p->scale + change * delta;
            ProcessPlayersTally++;
            p->scale = scale;
            if ((change > 0.0f && p->scaleTo <= scale) || (change < 0.0f && scale <= p->scaleTo)) {
                p->scaleChange = 0.0f;
                p->scale = p->scaleTo;
            }
            p->scaleRad = p->scale * p->collision.radius;
        }

        // light from the sky, blended towards the combat tint
        p->skyTint.x = gSkyColor.R / 255.0f * 0.5;
        p->skyTint.y = gSkyColor.G / 255.0f * 0.5;
        p->skyTint.z = gSkyColor.B / 255.0f * 0.5;
        if (p->tintScaleMod != 0.0f || p->tintScale != 0.0f) {
            p->tintScale += p->tintScaleMod * delta;
            if (p->tintScale > 1.0f) {
                p->tintScale = 1.0f;
                p->tintScaleMod = 0.0f;
            }
            if (p->tintScale < 0.0f) {
                p->tintScale = 0.0f;
                p->tintScaleMod = 0.0f;
            }
            float t = p->tintScale;
            p->skyTint.x += (p->CombatTint.x - p->skyTint.x) * t;
            p->skyTint.y += (p->CombatTint.y - p->skyTint.y) * t;
            p->skyTint.z += (p->CombatTint.z - p->skyTint.z) * t;
            Vec3Scale(&p->skyTint, gGlobals.brightness);
            CIEL(p->skyTint.x, 1.0f);
            CIEL(p->skyTint.y, 1.0f);
            CIEL(p->skyTint.z, 1.0f);
            FLOOR(p->skyTint.x, 0.0f);
            FLOOR(p->skyTint.y, 0.0f);
            FLOOR(p->skyTint.z, 0.0f);
        }

        // a dying actor fades out over its last second, then is freed
        if (p->deathTimer > 0 && (p->flags & ACTOR_100)) {
            p->deathTimer -= delta;
            if (p->deathTimer <= 0) {
                p->shadowAlpha = 0;
                p->flags = 0;
                Actor::FreePlayer(p);
            }
            if (p->deathTimer < 60) p->shadowAlpha = p->deathTimer / 60.0f * 255.0f;
        }
        if (p->state == 0) continue;

        // far from the camera: free the model (keep it with the Expansion Pak)
        Actor::GetPosOnLoadedMap(p, &mapPos);
        Borg9Data *map = GetCollisionZone(p->zoneDatByte);
        float camDist = Vec3Dist(aim, &mapPos);
        if (handler->float_0x68 < camDist) {
            if (gGlobals.gameVars.gamemodeType != GameMode_Combat) {
                if (!gExpPakFlag || handler->float_0x68 * 3.0f < camDist) {
                    if (p->borg7P) {
                        u32 model = p->borg7;
                        Actor::FreePlayerActor(p);
                        p->borg7 = model;
                    }
                }
            }
        } else if (p->borg7P == NULL)
            Actor::ChangeAppearance(p, p->borg7);
        if (handler->float_0x68 < camDist) continue;
        if (p->borg7P == NULL) continue;

        if (p->flags & ACTOR_2) {
            moved++;
            Actor::MoveTo(p);
            Actor::Move(p, &p->controller.contAidyn);
            p->controller.contAidyn.pressed = 0;
        }
        if (p->nextBorg7 != -1) {
            Actor::ChangeAppearance(p, p->nextBorg7);
            p->nextBorg7 = -1;
        }
        float oldY = p->collision.pos.y;
        // PORT (stage T11): noclip: the player's sphere moves past the walls and keeps its height (port/tools.h)
        bool noclip = p->isAlaron && (p->flags & ACTOR_ISPLAYER) && Port_ToolsNoclip();
        if (noclip) {
            p->collision.flags |= CSPHERE_NoVoxels;
            p->collision.vel.y = 0.0f;
        }
        ProcessCollisionSphere(map, &p->collision, delta);
        if (noclip) {
            p->collision.flags &= ~CSPHERE_NoVoxels;
            p->collision.pos.y = oldY;
            p->collision.vel.y = 0.0f;
            p->collision.hits = 1;   // (as if standing: no fall, the walk animates)
        }
        if (p->isAlaron && !noclip) {
            // remember Alaron's last two safe spots, to rescue him after a bad fall
            if (p->collision.hits) gPortRescued = false;   // PORT (K11b): on the ground again
            if (p->collision.hits && 1.0f < Vec3Dist(&player_coords[0], &p->collision.pos)) {
                player_coords[1] = player_coords[0];
                map_shorts[1][0] = map_shorts[0][0];
                map_shorts[1][1] = map_shorts[0][1];
                player_coords[0] = p->collision.pos;
                map_shorts[0][0] = gGlobals.gameVars.mapShort1;
                map_shorts[0][1] = gGlobals.gameVars.mapShort2;
            }
            if (p->isAlaron && (u16)(p->Ground_type - 1) < 2) {
                below = p->collision.pos;
                below.y -= 0.05;
                if (processPlayers_sub(map, &p->collision.pos, &below, 0.5f, NULL, NULL)) {
                    if (p->collision.pos.y < oldY) p->collision.pos.y = oldY;
                }
            }
        }
        Scene::MatrixASetPos(p->borg7P->sceneDat, mapPos.x, mapPos.y - p->collision.radius, mapPos.z);
        Scene::MatrixAAlign(p->borg7P->sceneDat, p->facing.x, 0.0f, p->facing.y, 0.0f);
        if (p->collision.hits == 0) p->Ground_type = 0;
        if ((u16)(p->Ground_type - 1) < 2) p->collision.vel.y -= 0.03;
        // PORT FIX: (Port_WedgeWalk, above: caught in a corner of steep ground; `world`: the player walking the map)
        const bool portWedge = p->isAlaron && !noclip &&
                               Port_WedgeWalk(p, delta, (p->flags & ACTOR_ISPLAYER) && gGlobals.gameVars.gamemodeType != GameMode_Combat);
        Vec2Set(&posXZ, p->collision.pos.x, p->collision.pos.z);
        three_vec2_proximities(&camPos, &camAim, &posXZ);

        // animate (idle actors far away in combat, and petrified ones, stand still)
        if (!((p->ani_type == 0 && p->finishedAniType == 0 && p->prevFinishedAniType == 0 && !(camDist < 13.0f) &&
               gGlobals.gameVars.gamemodeType == GameMode_Combat) ||
              IsFrozen(p)) ||
            (Actor::IsFlyingModel(p) && !p->petrified)) {
            // PORT (stage I0): sprinting: the player's walk or run in the world takes a longer step (port/sprint.h)
            // (U96: and RUN SPEED's faster run; called every frame on the map so the factor falls to 1 at a stop)
            float portStep = 1.0f;
            if ((p->flags & ACTOR_ISPLAYER) && p->isAlaron && gGlobals.gameVars.gamemodeType != GameMode_Combat)
                portStep = Port_SprintStep(delta, p->ani_type == AniType_Run ? 2 : p->ani_type == AniType_Walk ? 1 : 0);
            for (s16 t = 0; t < delta; t++) {
                if (p->flags & ACTOR_100) continue;
                Borg7_SetAnimation(p->borg7P, p->ani_type);
                bool finished = p->borg7P->sceneDat->aniTime == p->borg7P->current->b6->dat->aniLength - 1;
                bool atEnd = finished;
                u16 hitFrame;
                if ((u16)(p->lastAniType - 14) >= 2)
                    hitFrame = p->borg7P->current->b6->dat->aniLength * gEntityDB->GetFloatA(p->ent_ID);
                else
                    hitFrame = p->borg7P->current->b6->dat->aniLength * gEntityDB->RetPoint4(p->ent_ID);
                bool atHitFrame = p->borg7P->sceneDat->aniTime == hitFrame;
                bool attacking = (u16)(p->lastAniType - 12) < 7;
                // (last resort, no code: one more use of t raises its allocation priority, so the
                // frame counter gets $s3 before the two flags, as in the ROM)
                if (p->ani_type == AniType_Dying && p->lastAniType != p->ani_type && finished) atEnd = false;
                if (p->lastAniType == AniType_Dying && p->ani_type != AniType_Dying) p->isDying = true;
                if (!((p->ani_type == AniType_Dying || p->isDying) && atEnd))
                    finished = Borg7_TickOnce(p->borg7P) != 0;
                if (p->borg7P->sceneDat->aniTime == 1) p->startAniType = p->ani_type;
                if (finished || (atHitFrame && attacking)) p->lastAniType = p->ani_type;
                if (finished) {
                    p->prevFinishedAniType = p->finishedAniType;
                    p->finishedAniType = p->ani_type;
                }
                if (-0.048 < p->collision.vel.y || !p->isAlaron || portWedge) {
                    if (p->ani_type != 0 || p->finishedAniType != 0) {
                        // walk with the animation's own step
                        overlap = -p->borg7P->moved.z * p->scale * portStep;   // PORT (stage I0): the sprint's stride
                        p->collision.pos.x += p->facing.x * overlap;
                        p->collision.pos.z += p->facing.y * overlap;
                    }
                } else {
                    // Alaron is falling too fast: put him back on his last safe spot
                    Vec3Set(&p->collision.vel, 0.0f, p->collision.vel.y, 0.0f);
                    // PORT (K11b, B13): once per fall (the ROM rescued again while he fell from the spot, which
                    // can be in the air: his spawn point; at the world's edge that never ended); a spot in
                    // another cell through the load-game teleport (the ROM only changed the cell numbers); a
                    // spot with nothing below: the map's nearest reference point that has ground.
                    // PORT FIX: a third fall in a row from about the same spot (the rim of a hollow pillar in the room under the
                    // trapdoor of Ehud's Tower: he touched it, slid in and was put on it again, for good): level ground instead,
                    // as for one stuck
                    if (p->collision.vel.y < -0.3 && !gPortRescued && (p->flags & ACTOR_ISPLAYER) && gGlobals.gameVars.gamemodeType != GameMode_Combat &&
                        Port_FallsAgain()) {
                        gPortRescued = true;
                        Port_WedgeRescue(p);
                    } else if (p->collision.vel.y < -0.3 && !gPortRescued) {
                        gPortRescued = true;
                        Vec3Set(&p->collision.vel, 0.0f, 0.0f, 0.0f);
                        vec3f spot = player_coords[1];
                        if (map_shorts[1][0] != gGlobals.gameVars.mapShort1 || map_shorts[1][1] != gGlobals.gameVars.mapShort2) {
                            Port_Log("rescue: falling: back to the safe spot (%.1f, %.1f, %.1f) of cell (%d, %d), loaded", spot.x,
                                     spot.y, spot.z, map_shorts[1][0], map_shorts[1][1]);
                            set_teleport_obj_loadgame(gGlobals.gameVars.mapDatA, map_shorts[1][0], map_shorts[1][1], &spot);
                        } else {
                            if (!Port_GroundBelow(p, spot.x, spot.y, spot.z)) {
                                voxelObject *ref = Port_NearestGroundedRefpoint(p);
                                if (ref) {
                                    spot = ref->header.pos;
                                    spot.y += 1.0f;
                                }
                            }
                            Port_Log("rescue: falling: back to (%.1f, %.1f, %.1f)", spot.x, spot.y, spot.z);
                            p->collision.pos = spot;
                        }
                    } else if (p->collision.vel.y < -0.6 && (p->flags & ACTOR_ISPLAYER) && gGlobals.gameVars.gamemodeType != GameMode_Combat) {
                        // PORT FIX: falling on, 60 units below that spot (it was the ledge he had slipped off: in the room
                        // under the trapdoor of Ehud's Tower he slid from it into a hollow pillar, and fell for good): the
                        // last level ground he stood on, then farther ones, as for one stuck
                        Port_WedgeRescue(p);
                    }
                }
                player_audiokey(p, p->startAniType, p->borg7P->sceneDat->aniTime, p->borg7P->current->b6->dat->aniLength);
            }
        }

        // keep actors 0.05 units inside their map cell
        if (!p->combatAlly) {
            float cellW = gGlobals.gameVars.mapCellSize.x;
            float cellH = gGlobals.gameVars.mapCellSize.y;
            FLOOR(p->collision.pos.x, 0.05);
            FLOOR(p->collision.pos.z, 0.05);
            CIEL(p->collision.pos.x, cellW - 0.05);
            CIEL(p->collision.pos.z, cellH - 0.05);
        }
        if (p->flags & ACTOR_4) edit_playerdat_combat_pos(p, &p->combat_vec3, p->combatMoveSpeed);
        if (p->flags & ACTOR_400) continue;

        // push actors apart, and find the nearest one
        // (written this way to match the original: sphere is set here, not before the
        // collision call, and the loop reads handler->combatActors each time)
        sphere = &p->collision;
        p->index = -1;
        p->nearestDist = 1000000.0f;
        bool bumped = false;
        for (s16 j = 0; j < handler->max_player; j++) {
            u16 k = j;
            // (offset first, as for target above)
            playerData *other = (playerData *)(k * sizeof(playerData) + (uintptr_t)handler->combatActors);   // PORT: uintptr_t (was a 32-bit cast of a pointer)
            if (other->state == 0) continue;
            if (other->ID == p->ID) continue;
            if (other->flags & ACTOR_400) continue;
            if (other->zoneDatByte != p->zoneDatByte) continue;
            float dy = other->collision.pos.y - p->collision.pos.y;
            if (3.0f < (0.0f < dy ? dy : -dy)) continue;  // more than 3 units apart in height
            float radius = p->collision.radius;
            float otherRadius = handler->combatActors[k].collision.radius;
            if (SpheresTouchFlat(sphere, p->scale, &handler->combatActors[k].collision, handler->combatActors[k].scale, &overlap)) {
                if (bumped)
                    p->collision.pos = oldPos;
                else {
                    bumped = true;
                    j = 0;
                }
            }
            p->collision.radius = radius;
            handler->combatActors[k].collision.radius = otherRadius;
            if (overlap < p->nearestDist) {
                p->nearestDist = overlap;
                p->index = k;
            }
        }
    }
    if (moved == 0) {
        handler->counter += delta;
        if (handler->counter >= 30) DialogReturnControl();
    } else
        handler->counter = 0;
}

// Fade the actor's tint to the colour (r, g, b) over `time` frames.
void FadeTintTo(playerData *p, float time, float r, float g, float b) {
    Vec3Set(&p->CombatTint, r, g, b);
    p->tintScaleMod = 1.0 / time;
}

// Fade the actor's tint back out over `time` frames.
void FadeTintOut(playerData *p, float time) {
    p->tintScaleMod = -(1.0 / time);
}

u16 light_count;  // PORT: was extern (N64 data block). zero in the ROM too (0xE0990)

// Light a part of an actor: sky light, the sun and the moon, and the dynamic
// lights around it.
void some_player_render_sub(playerData *p, SceneData *scene, vec3f *pos, u8 alpha, s16 delta) {
    light_count = 0;
    SetSceneColors(scene, alpha, 0, 0);
    Scene::SetModelTint(scene, 0xff, 0xff, 0xff, alpha);
    Scene::SetLightColors(scene, p->skyTint.x * 255.0f, p->skyTint.y * 255.0f, p->skyTint.z * 255.0f, gSkyColor.A);
    if (gGlobals.sky.Type == SkyTypeOutdoor) {
        Scene::addLight(scene, 0xff, gGlobals.SunPos.x, gGlobals.SunPos.y, gGlobals.SunPos.z, gSunColor.R, gSunColor.G,
                        gSunColor.B, 0xff, light_count++);
        float moonY = gGlobals.MoonPos.y;
        if (0.0f < moonY) {
            // the moon gives a blue light (the higher, the brighter)
            u8 green = moonY * 200.0f * gGlobals.brightness * p->tintScale;
            u8 blue = moonY * 200.0f * gGlobals.brightness * p->tintScale;
            Scene::addLight(scene, 0xff, gGlobals.MoonPos.x, moonY, gGlobals.MoonPos.z, 0, green, blue, 0xff,
                            light_count++);
        }
    }
    passto_InitLight_2(&gGlobals.gameVars.DynamicLights, scene, &p->collision.pos, delta);
    light_init_func(p, scene, delta);
}

// Light a map object: full bright objects only get the world colour, the
// others get the world colour as light plus the sun. (`delta` is unused, but
// the original's caller, RenderVoxelScenes, passes it.)
void set_sun_light(SceneData *scene, u16 flag, voxelObject *obj, u8 alpha, s16 delta) {
    light_count = 0;
    SetSceneColors(scene, alpha, 0, 0);
    if (flag & SceneObj_Fullbright) {
        Scene::SetModelTint(scene, gMainColor.R * gGlobals.brightness, gMainColor.G * gGlobals.brightness,
                            gMainColor.B * gGlobals.brightness, alpha);
    } else {
        Scene::SetModelTint(scene, 0xff, 0xff, 0xff, alpha);
        Scene::SetLightColors(scene, gMainColor.R * gGlobals.brightness, gMainColor.G * gGlobals.brightness,
                              gMainColor.B * gGlobals.brightness, gSkyColor.A);
        if (gGlobals.sky.Type == SkyTypeOutdoor) {
            Scene::addLight(scene, 0xff, gGlobals.SunPos.x, gGlobals.SunPos.y, gGlobals.SunPos.z, gSunColor.R,
                            gSunColor.G, gSunColor.B, 0xff, light_count++);
        }
    }
}

// Draw every visible actor with its attached items (and Alaron's head).
// `water` picks the allies (true) or everyone else; with `water` set, `trans`
// picks the see-through actors (true) or the solid ones.
Gfx *renderPlayers(PlayerHandler *handler, Gfx *g, s16 delta, s16 water, s16 trans) {
    vec3f mapPos;
    STACK_PAD(mapPos);
    vec3f headPos;
    STACK_PAD(headPos);
    vec3f headRot;
    STACK_PAD(headRot);
    vec2f camPos;
    STACK_PAD(camPos);
    vec2f camAim;
    STACK_PAD(camAim);
    vec2f posXZ;
    STACK_PAD(posXZ);
    MtxF_t locatorMtx;
    vec3f locatorPos;
    STACK_PAD(locatorPos);
    vec3f locatorRot;
    STACK_PAD(locatorRot);
    float viewCos = Port_PictureViewCos(__cosf(0.7417525f), 0.7417525f);   // PORT (stage H3): wider in a wide window
    Vec2Set(&camPos, gCamera.pos.x, gCamera.pos.z);
    Vec2Set(&camAim, gCamera.aim.x, gCamera.aim.z);
    for (s16 i = 0; i < handler->max_player; i++) {
        playerData *p = &handler->combatActors[i];
        if (p->state == 0 || p->borg7P == NULL) continue;
        if (water) {
            if (!p->combatAlly) continue;
        } else if (p->combatAlly)
            continue;
        Actor::GetPosOnLoadedMap(p, &mapPos);
        mapPos.y -= p->collision.radius;
        Vec2Set(&posXZ, mapPos.x, mapPos.z);
        float view = three_vec2_proximities(&camPos, &camAim, &posXZ);
        if ((p->ani_type == p->finishedAniType) != p->prevFinishedAniType && view <= viewCos) continue;
        float range = 5.0f;
        if (p->borg7 == BORG7_Exponto) range = 100.0f;
        if (range < Vec2Dist(&posXZ, &camAim) && view <= viewCos) continue;
        float dist = Vec3Dist(&handler->camera->aim, &mapPos);
        if (!(dist < handler->shadowDist)) continue;
        u8 a = PlayerShadowAlpha(handler, p, dist, 0xff);
        if (water) {
            // solid actors in the solid pass, see-through ones in the other
            if (!((a == 0xff && trans == 0) || (a != 0xff && trans != 0))) continue;
        }

        some_player_render_sub(p, p->borg7P->sceneDat, &mapPos, a, delta);
        Scene::MatrixANormalizeScale(p->borg7P->sceneDat, p->scale, p->scale, p->scale);
        Scene::MatrixASetPos(p->borg7P->sceneDat, mapPos.x, mapPos.y, mapPos.z);
        if (!dialoug_active || !(p->flags & ACTOR_2000)) g = Borg7_Render(g, p->borg7P);
        for (s16 j = 0; j < 3; j++) {
            // the items in the actor's hands (and on its head)
            attachmentNode *node = &p->attachmentNodes[j];
            if (node->borg5 && p->borg7P) {
                if (!node->sceneDat) {
                    node->sceneDat = BorgAnimLoadScene(node->borg5);
                    Scene::SetFlag40(node->sceneDat);
                    Scene::SetFlag4(node->sceneDat);
                    Scene::SetFogFlag(node->sceneDat);
                    Scene::SetLightData(node->sceneDat);
                    Scene::SceneSetMaxDynamicDirLights(node->sceneDat, 4);
                }
                if (Scene::HasLocator(p->borg7P->sceneDat, node->index) &&
                    Scene::SceneGetLocatorMtx(p->borg7P->sceneDat, &locatorMtx, node->index)) {
                    Scene::SceneGetLocatorPos(p->borg7P->sceneDat, &locatorPos, node->index);
                    Scene::SceneGetLocatorAlign(p->borg7P->sceneDat, &locatorRot, node->index);
                    some_player_render_sub(p, node->sceneDat, &locatorPos, a, delta);
                    Scene::SetModelTint(node->sceneDat, gMainColor.R * gGlobals.brightness,
                                        gMainColor.G * gGlobals.brightness, gMainColor.B * gGlobals.brightness, a);
                    Scene::CopyMatrixA(node->sceneDat, &locatorMtx);
                    if (_bigw_flag) Scene::ScaleBodyPart(node->sceneDat, 2.0f, 2.0f, 2.0f);
                    if (j == 2) Scene::MatrixATranslate(node->sceneDat, 0.0f, 1.0f, 0.0f);
                    g = BorgAnimDrawScene(g, node->sceneDat);
                }
            }
        }
        if (p->SceneDat && p->isAlaron) {
            // Alaron's head is a separate model that turns to look around
            if (_flea_flag) {
                p->scale = 0.25f;
                p->scaleRad = p->collision.radius * 0.25f;
            } else {
                p->scale = 1.0f;
                p->scaleRad = p->collision.radius;
            }
            some_player_render_sub(p, p->SceneDat, &mapPos, a, delta);
            if (Scene::SceneGetLocatorPos(p->borg7P->sceneDat, &headPos, 3) &&
                Scene::SceneGetLocatorAlign(p->borg7P->sceneDat, &headRot, 3)) {
                Vec3Copy(&headRot, &p->vec3_0x3c);
                if (p->voxelReach < 100.0f) {
                    // look at the object in reach
                    Vec3Sub(&p->vec3_0x3c, &headPos, &p->voxelCoords);
                    Vec3Normalize(&p->vec3_0x3c);
                }
                Vec3TurnTowardXZ(&p->vec3_0x48, &p->vec3_0x3c, (float)(delta * 3) * 0.017453f);
                p->vec3_0x48.y += (p->vec3_0x3c.y - p->vec3_0x48.y) / 10.0f;
                Vec3TurnTowardXZ(&headRot, &p->vec3_0x48, 80 * dtor);  // at most 80 degrees
                Scene::MatrixASetPos(p->SceneDat, headPos.x, headPos.y, headPos.z);
                Scene::MatrixAAlign(p->SceneDat, headRot.x, headRot.y, headRot.z, 0.0f);
                Scene::ScaleBodyPart(p->SceneDat, p->scale, p->scale, p->scale);
                if (_balloon_flag) Scene::ScaleBodyPart(p->SceneDat, 2.0f, 2.0f, 2.0f);  // big head cheat
                if (!dialoug_active || !(p->flags & ACTOR_2000)) g = BorgAnimDrawScene(g, p->SceneDat);
            }
        }
    }
    return g;
}

// Step a combat actor towards its combat position (at most its move speed).
void edit_playerdat_combat_pos(playerData *p, vec3f *target, float unused) {
    vec3f delta;
    STACK_PAD(delta);
    Vec3Sub(&delta, &p->collision.pos, target);
    if (p->combatMoveSpeed <= Vec3Length(&delta)) {
        Vec3Normalize(&delta);
        p->collision.pos.x = p->combat_vec3.x + delta.x * p->combatMoveSpeed;
        p->collision.pos.z = p->combat_vec3.z + delta.z * p->combatMoveSpeed;
    }
}

// Take a free actor from the pool and place it at (x, y, z) with model `borg7`.
playerData *Actor::AllocPlayer(float radius, float x, float y, float z, u32 borg7) {
    PlayerHandler *handler = &PHANDLE;
    if (handler->playerCount >= handler->max_player) CRASH("AllocPlayer", "Too Many Players");
    playerData *p = &handler->combatActors[handler->freeSlots[handler->playerCount++]];
    Init(p, p->ID);
    p->collision.radius = radius;
    p->combatRadius = radius;
    p->collision.pos.x = x;
    p->collision.pos.y = y;
    p->collision.pos.z = z;
    p->state = 1;  // (after the position: this order gives the ROM's float registers)
    p->borg7 = borg7;
    p->scaleRad = radius * p->scale;
    if (borg7 == BORG7_Alaron) {
        if (sFirmOtherGame) sFirm[0].known = sFirm[1].known = sFirmOtherGame = false;   // PORT FIX: (above)
        // Alaron's start is his first safe spot
        player_coords[0] = player_coords[1] = p->collision.pos;
        map_shorts[1][0] = gGlobals.gameVars.mapShort1;
        map_shorts[0][0] = gGlobals.gameVars.mapShort1;
        map_shorts[1][1] = gGlobals.gameVars.mapShort2;
        map_shorts[0][1] = gGlobals.gameVars.mapShort2;
    }
    return p;
}

// Give an actor back to the pool.
void Actor::FreePlayer(playerData *p) {
    PlayerHandler *handler = &PHANDLE;
    if (handler->playerCount <= 0) CRASH("FreePlayer", "Invalid Free");
    handler->freeSlots[--handler->playerCount] = p->ID;
    FreePlayerActor(p);
    playerdata_remove_both_dcm(p);
    p->state = 0;
    p->collision.flags |= CSPHERE_Intangible;
}

// Give every actor back to the pool.
void Actor::remove_flagged_playerdata() {
    PlayerHandler *handler = &PHANDLE;
    for (s16 i = 0; i < handler->max_player; i++) {
        playerData *p = &handler->combatActors[i];
        if (p->state) Actor::FreePlayer(p);
    }
}

// Load model `newBorg7` for the actor (plus the separate head for Alaron).
void Actor::ChangeAppearance(playerData *p, u32 newBorg7) {
    if ((newBorg7 != p->borg7 || p->borg7P == NULL) && NoExpPak_memCheck(MEMCHECK_Borg7)) {
        if (newBorg7 == BORG7_Alaron)
            p->isAlaron = true;
        else
            p->isAlaron = false;
        if (p->borg7 != -1 && p->borg7P) FREEQB7(p->borg7P);
        if (p->SceneDat == NULL && p->isAlaron) {
            p->SceneDat = BorgAnimLoadScene(some_borg5);
            Scene::SetFlag40(p->SceneDat);
            Scene::SetFlag4(p->SceneDat);
            Scene::SetFogFlag(p->SceneDat);
            Scene::SetModelTint(p->SceneDat, COLOR_WHITE);
            Scene::SetLightData(p->SceneDat);
            Scene::SceneSetMaxDynamicDirLights(p->SceneDat, 4);
        }
        p->borg7P = loadBorg7(newBorg7, &gGlobals.gameVars.particleHead);
        p->borg7 = newBorg7;
        Scene::SetParticleHead(p->borg7P->sceneDat, &gGlobals.gameVars.particleHead);
        Scene::SetFlag40(p->borg7P->sceneDat);
        Scene::SetFlag4(p->borg7P->sceneDat);
        Scene::SetFogFlag(p->borg7P->sceneDat);
        Scene::SetModelTint(p->borg7P->sceneDat, COLOR_WHITE);
        Scene::SetLightData(p->borg7P->sceneDat);
        Scene::SceneSetMaxDynamicDirLights(p->borg7P->sceneDat, 4);
    }
}

// Free the actor's model, head and attached items (the slot stays in use).
void Actor::FreePlayerActor(playerData *p) {
    if (p->borg7 != -1) {
        CombatAttackVisuals::FreePlayer(p);
        if (p->borg7P) {
            Particle::UnsetSceneEmmiter(&gGlobals.gameVars.particleHead, p->borg7P->sceneDat);
            FREEQB7(p->borg7P);
        }
        if (p->SceneDat) FREEQSCENE(p->SceneDat);
        p->borg7 = -1;
        EmptyHands(p);
    } else
        CRASH("FreePlayerActor", "No Actor To Free!");
}

// Set actor flags.
void Actor::SetFlag(playerData *p, u16 flags) {
    p->flags |= flags;
}

// Clear actor flags.
void Actor::UnsetFlag(playerData *p, u16 flags) {
    p->flags &= ~flags;
}

// Unused: let the actor turn freely again.
void UnlockFacing(playerData *p) {
    Actor::UnsetFlag(p, ACTOR_40);
}

// Unused: turn the actor away from `pos` and keep it facing that way.
void FaceAwayFrom(playerData *p, vec3f *pos) {
    vec3f dist;
    STACK_PAD(dist);
    vec2f dir;
    STACK_PAD(dir);
    Vec3Sub(&dist, &p->collision.pos, pos);
    dir.x = dist.x;
    dir.y = dist.z;
    Vec2Normalize(&dir);
    Actor::SetFacing(p, dir.x, dir.y);
    Actor::SetFlag(p, ACTOR_40);
}

// Start the actor's death: it fades out over 2 seconds.
void Actor::DeathFlag(playerData *p) {
    SetFlag(p, ACTOR_100);
    p->deathTimer = 120;
}

// Free the model of one attached item (the item stays attached).
void FreeItemModel(attachmentNode *node) {
    if (node->borg5 && node->sceneDat) AllocFreeQueueItem(&gGlobals.QueueA, (void **)&node->sceneDat, QueueType_Scene, 1);
}

// Free the models of all attached items.
void Actor::EmptyHands(playerData *p) {
    for (u16 i = 0; i < 3; i++) FreeItemModel(&p->attachmentNodes[i]);
}

// Attach item model `borg5` at position `pos` (0, 1 or 2) of the actor.
void AttachItemToPlayer(playerData *p, u16 pos, u32 borg5) {
    u16 locators[] = {0, 2, 3};  // the model's locator for each position
    STACK_PAD(locators);
    attachmentNode *node = &p->attachmentNodes[pos];
    FreeItemModel(node);
    node->borg5 = borg5;
    node->index = locators[pos];
}

// Remove the item at position `pos` of the actor.
void FreeAttachmentFromPlayer(playerData *p, u16 pos) {
    attachmentNode *node = &p->attachmentNodes[pos];
    FreeItemModel(node);
    node->borg5 = 0;
}

// Move the item at position `pos` to locator `node` (0-7) of the model.
void ChangeAttachmentNode(playerData *p, u16 pos, u16 node, char *file, u16 line) {
    if (node > 7) {
        Gsprintf("InvalidNode. Node (%d) > 7\nCalled from %d, %s", node, line, file);
        CRASH("ChangeAttachmentNode", gGlobals.text);
    }
    attachmentNode *n = &p->attachmentNodes[pos];
    n->index = node;
}

// Unused: turn fog on for the actor's model.
void SetModelFog(playerData *p) {
    if (p->borg7P) Scene::SetFogFlag(p->borg7P->sceneDat);
}

// Unused: turn fog off for the actor's model.
void UnsetModelFog(playerData *p) {
    if (p->borg7P) Scene::UnsetFogFlag(p->borg7P->sceneDat);
}

// Unused: grow or shrink the actor to `scale` over `time` frames.
void ScaleOverTime(playerData *p, float scale, float time) {
    if (!p->canScale && p->scaleChange == 0.0f) p->targetScale = p->scale;
    p->scaleChange = 0.0f;
    p->canScale = true;
    p->scaleTo = scale;
    if (time <= p->scaleChange)
        p->scale = scale;
    else
        p->scaleChange = (scale - p->scale) / time;
}

// Unused: scale the actor back to its normal size over `time` frames.
void ScaleBackOverTime(playerData *p, float time) {
    if (p->canScale) {
        float normal = p->targetScale;
        p->scaleChange = 0.0f;
        p->canScale = false;
        p->scaleTo = normal;
        if (time <= p->scaleChange)
            p->scale = normal;
        else
            p->scaleChange = (normal - p->scale) / time;
    }
}

// Make every actor visible again (clear ACTOR_2000).
void ShowAllActors() {
    PlayerHandler *handler = &PHANDLE;
    for (u16 i = 0; i < handler->max_player; i++) Actor::UnsetFlag(&handler->combatActors[i], ACTOR_2000);
}

// Free the actor's model and sounds, but remember which model it had.
void UnloadModel(playerData *p) {
    if (p->state) {
        u32 model = p->borg7;
        Actor::FreePlayerActor(p);
        p->borg7 = model;
        playerdata_remove_both_dcm(p);
    }
}

// Free the models and sounds of all actors.
void FreeAllActors() {
    PlayerHandler *handler = &PHANDLE;
    for (u16 i = 0; i < handler->max_player; i++) UnloadModel(&handler->combatActors[i]);
}
