// PORT (stage N1, Q08): DRAW DISTANCE. See include/port/draw_distance.h.
#include "port/draw_distance.h"
#include "port/seam_weld.h"   // PORT (N7b)
#include "port/enhance.h"
#include "port/map_guard.h"
#include "port/port_log.h"
#include "globals.h"
#include "world/ZoneEngine.h"
#include "world/borgMaps.h"
#include "world/sky.h"
#include "borg/SceneData.h"
#include "borg/n64Borg.h"
#include "borg/freeQueue.h"
#include "engine/camera/Camera.h"
#include "engine/mathN64.h"
#include <vector>
#include <chrono>

u8 IsCellOutOfView(s16 row, s16 column);   // ZoneEngine.cpp (row: x, column: z, 0-2 of the 3 x 3)

namespace {

struct Level { float far, scenery; int rings; };
const Level kLevels[3] = { { 180.0f, 1.0f, 0 }, { 240.0f, 2.0f, 1 }, { 330.0f, 3.0f, 2 } };
const Level& Current() { u8 l = Port_EnhanceLevel(PORT_ENH_DRAW_DISTANCE); return kLevels[l < 3 ? l : 0]; }

struct FarCell {
    s16 x, y;         // the cell
    s16 dx, dz;       // cells from the centre (never both within -1..1)
    int sceneId, sceneId2;
    SceneData* scene;
    SceneData* scene2;
    u8 alpha;
};
std::vector<FarCell> sCells;
int sRegion = -1;
s16 sCentreX = -1, sCentreY = -1;
int sRings = 0;        // the rings the current list was made for
u32 sLoaded = 0;       // for the log

// A cell's model in place, as ZoneMoveSceneDat puts the game's neighbours (flags, fog, position).
void Place(SceneData* scene, s16 dx, s16 dz) {
    if (!scene) return;
    scene->flags = 0;
    guMtxIdentF(scene->matrixA);
    guMtxIdentF(scene->matrixB);
    Scene::SetFlag10(scene);
    Scene::SetFogFlag(scene);
    Scene::SetFlag8(scene);
    Scene::SetFlag4(scene);
    Scene::MatrixASetPos(scene, dx * gGlobals.gameVars.mapCellSize.x, 0.0f, dz * gGlobals.gameVars.mapCellSize.y);
}

// Through the game's free queue (as its cells go; emptied each frame) or at once (`now`: dropping them all, which
// could crowd the 256-entry queue).
void Free(FarCell& c, bool now = false) {
    if (c.scene) { if (now) borganim_free(c.scene); else FREEQSCENE(c.scene); c.scene = NULL; }
    if (c.scene2) { if (now) borganim_free(c.scene2); else FREEQSCENE(c.scene2); c.scene2 = NULL; }
}

bool Outdoors() { return gGlobals.sky.Type == SkyTypeOutdoor; }

// Does the game's 3 x 3 have this cell's model already (the far copy is dropped then)?
bool GameHas(const FarCell& c) {
    if (c.dx < -1 || c.dx > 1 || c.dz < -1 || c.dz > 1) return false;
    ZoneDat& z = gGlobals.gameVars.ZoneDatMtx[c.dx + 1][c.dz + 1];
    return z.sceneDat0x4 != NULL;
}

// Rebuild the list for the centre: cells within `rings` of the 3 x 3 that exist, keeping the ones already loaded.
void Rebuild() {
    int rings = Outdoors() ? Current().rings : 0;
    std::vector<FarCell> keep;
    int region = gGlobals.gameVars.mapDatA;
    u32 hidden = 0;
    ZoneDat& centre = gGlobals.gameVars.ZoneDatMtx[1][1];
    if (centre.mapPointer) hidden = centre.mapPointer->dat.byte0x1a;
    // the game's neighbour order for byte 0x1A's bits: (-1,-1), (0,-1), (1,-1), (-1,0), (1,0), (-1,1), (0,1), (1,1) as (x, z)
    static const s16 kNeighbour[8][2] = {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}};
    int reach = 1 + rings;
    for (s16 dx = -reach; dx <= reach; dx++) {
        for (s16 dz = -reach; dz <= reach; dz++) {
            s16 x = sCentreX + dx, y = sCentreY + dz;
            bool own = dx >= -1 && dx <= 1 && dz >= -1 && dz <= 1;   // the game's own 3 x 3
            if (own) {   // kept only while already loaded, until the game has its copy (no gap at the edge)
                bool loaded = false;
                for (FarCell& o : sCells) if (o.x == x && o.y == y && o.scene) loaded = true;
                if (!loaded) continue;
            }
            if (!((u32)(x - 1) < 21 && (u32)(y - 1) < 29)) continue;
            if (!Port_MapCellExists(region, x, y)) continue;
            // behind a neighbour the centre's map hides: skipped
            s16 nx = dx < 0 ? -1 : dx > 0 ? 1 : 0, nz = dz < 0 ? -1 : dz > 0 ? 1 : 0;
            bool skip = false;
            for (int i = 0; i < 8; i++)
                if (kNeighbour[i][0] == nx && kNeighbour[i][1] == nz && (hidden & (1u << i))) skip = true;
            if (skip && !own) continue;
            FarCell c = { x, y, dx, dz, (s16)gLoadedMapIndecies[x][y][0], (s16)gLoadedMapIndecies[x][y][2], NULL, NULL, 0 };
            if (c.sceneId == 0) continue;
            for (FarCell& o : sCells)
                if (o.x == x && o.y == y && o.scene) { c.scene = o.scene; c.scene2 = o.scene2; c.alpha = o.alpha; o.scene = o.scene2 = NULL; }
            Place(c.scene, dx, dz);
            Place(c.scene2, dx, dz);
            keep.push_back(c);
        }
    }
    for (FarCell& o : sCells) Free(o);   // the ones no longer wanted
    sCells.swap(keep);
    sRings = rings;
    if (rings) Port_Log("draw distance: centre (%d, %d), %zu far cells within %d ring(s)", sCentreX, sCentreY, sCells.size(), rings);
}

// Is the square of cell (dx, dz) from the centre (20 units further out) within the view: the cone of the game's
// IsCellOutOfView (half angle 42.5, a little wider here) out to the far plane?
bool InView(s16 dx, s16 dz) {
    float cx = gGlobals.gameVars.mapCellSize.x, cz = gGlobals.gameVars.mapCellSize.y;
    float left = dx * cx - 20.0f, right = left + cx + 40.0f;
    float top = dz * cz - 20.0f, bottom = top + cz + 40.0f;
    float px = gCamera.pos.x, pz = gCamera.pos.z;
    if (px >= left && px <= right && pz >= top && pz <= bottom) return true;
    float fx = gCamera.rotationXZ.x, fz = gCamera.rotationXZ.y;
    float len = _sqrtf(fx * fx + fz * fz);
    if (len < 1e-4f) return true;
    fx /= len; fz /= len;
    float far = Current().far + 40.0f;
    float half = 50.0f * 3.14159265f / 180.0f;
    float cosHalf = __cosf(half);
    // a corner inside the cone
    const float corners[4][2] = {{left, top}, {right, top}, {left, bottom}, {right, bottom}};
    for (auto& c : corners) {
        float vx = c[0] - px, vz = c[1] - pz;
        float d = _sqrtf(vx * vx + vz * vz);
        if (d <= far && (vx * fx + vz * fz) >= d * cosHalf) return true;
    }
    // one of three rays (ahead, the cone's edges) crossing the square (Liang-Barsky)
    for (int r = -1; r <= 1; r++) {
        float a = r * half;
        float rx = fx * __cosf(a) - fz * __sinf(a), rz = fx * __sinf(a) + fz * __cosf(a);
        float ex = rx * far, ez = rz * far;
        float t0 = 0.0f, t1 = 1.0f;
        bool ok = true;
        const float p[4] = {-ex, ex, -ez, ez};
        const float q[4] = {px - left, right - px, pz - top, bottom - pz};
        for (int i = 0; i < 4 && ok; i++) {
            if (p[i] == 0.0f) { if (q[i] < 0.0f) ok = false; }
            else {
                float t = q[i] / p[i];
                if (p[i] < 0.0f) { if (t > t0) t0 = t; }
                else { if (t < t1) t1 = t; }
                if (t0 > t1) ok = false;
            }
        }
        if (ok) return true;
    }
    return false;
}

}   // namespace

u8 Port_DrawDistanceLevel() { u8 l = Port_EnhanceLevel(PORT_ENH_DRAW_DISTANCE); return l < 3 ? l : 0; }
float Port_DrawDistanceFar() { return Current().far; }
float Port_DrawDistanceScenery() { return Current().scenery; }
int Port_DrawDistanceRings() { return Current().rings; }

void Port_FarCellsClear() {
    for (FarCell& c : sCells) Free(c, true);
    sCells.clear();
    sRegion = -1;
    sCentreX = sCentreY = -1;
    sRings = 0;
}

void Port_FarCellsCentre(s16 cellX, s16 cellY) {
    int region = gGlobals.gameVars.mapDatA;
    if (region != sRegion) { Port_FarCellsClear(); sRegion = region; }
    sCentreX = cellX;
    sCentreY = cellY;
    Rebuild();   // (no rings, or indoors: an empty list)
}

void Port_FarCellsTick(s16 delta) {
    if (sCentreX < 0) return;
    if (Current().rings != sRings) Rebuild();   // the setting changed mid-game (the pause menu, F2)
    if (!sCells.empty() && !Outdoors()) Rebuild();
    FarCell* next = NULL;   // the one to load this frame: in view first, else any (so a turn finds them loaded)
    for (FarCell& c : sCells) {
        if (GameHas(c)) { Free(c); continue; }
        if (c.scene) {
            if (c.alpha < 0xFF) { u16 a = c.alpha + delta * 2; c.alpha = a > 0xFF ? 0xFF : a; }
            continue;
        }
        if (c.dx >= -1 && c.dx <= 1 && c.dz >= -1 && c.dz <= 1) continue;   // the game's own cell now: it loads it
        if (!next || (!InView(next->dx, next->dz) && InView(c.dx, c.dz))) next = &c;
    }
    if (next) {
        FarCell& c = *next;
        c.scene = BorgAnimLoadScene(c.sceneId);
        if (c.sceneId2) c.scene2 = BorgAnimLoadScene(c.sceneId2);
        Place(c.scene, c.dx, c.dz);
        Place(c.scene2, c.dx, c.dz);
        c.alpha = 0;
        if (++sLoaded <= 3 || sLoaded % 50 == 0)
            Port_Log("draw distance: far cell (%d, %d) at %+d,%+d loaded (%u so far)", c.x, c.y, c.dx, c.dz, sLoaded);
    }
}

Gfx* Port_FarCellsRender(Gfx* g) {
    for (FarCell& c : sCells) {
        if (!c.scene || !InView(c.dx, c.dz)) continue;
        SetSceneColors(c.scene, c.alpha, 1, 0);
        g = BorgAnimDrawScene(g, c.scene);
        if (c.scene->borg5_char[10] != 1) {   // PORT (N7b): weld its edges to the 3 x 3's and the other far cells' once drawn
            std::vector<SceneData*> others;
            for (FarCell& o : sCells) if (o.scene) others.push_back(o.scene);
            Port_SeamWeldScene(c.scene, others.data(), (int)others.size(), c.x, c.y);
        }
    }
    return g;
}

Gfx* Port_FarCellsRenderTrans(Gfx* g) {
    for (FarCell& c : sCells) {
        if (!c.scene || !c.scene2 || !InView(c.dx, c.dz)) continue;
        SetSceneColors(c.scene2, c.alpha, 1, 0);
        g = BorgAnimDrawScene(g, c.scene2);
    }
    return g;
}

Gfx* Port_FarSceneryRender(Gfx* g, vec3f* pos) {
    if (Current().scenery <= 1.0f) return g;
    // timed: the log says every 600 frames what the pass costs (a first try dragged the frame rate to 18)
    static double total = 0, worst = 0;
    static u32 frames = 0, objects = 0;
    auto t0 = std::chrono::steady_clock::now();
    struct Timer { std::chrono::steady_clock::time_point t0; ~Timer() {
        double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        total += ms; if (ms > worst) worst = ms;
        if (++frames == 600) {
            Port_Log("draw distance: the scenery pass over %u frames: %.2f ms a frame on average, worst %.2f ms, %u objects tested a frame", frames, total / frames, worst, objects / frames);
            total = worst = 0; frames = objects = 0;
        }
    } } timer{t0};
    GlobalsSub* vars = &gGlobals.gameVars;
    u8 shown = vars->borg9DatPointer ? vars->borg9DatPointer->byte0x1b : 0;   // bit i: neighbour i drawn even out of view
    static const s16 kNeighbours[8][2] = {{0, 0}, {2, 0}, {0, 2}, {2, 2}, {1, 0}, {1, 2}, {0, 1}, {2, 1}};   // RenderZones' order
    for (int i = 0; i < 9; i++) {
        s16 row = i < 8 ? kNeighbours[i][0] : 1, column = i < 8 ? kNeighbours[i][1] : 1;
        ZoneDat* cell = &vars->ZoneDatMtx[row][column];
        if (!cell->mapPointer) continue;
        if (i < 8 && IsCellOutOfView(row, column) && !(shown & (1 << i))) continue;
        Borg9Data* map = &cell->mapPointer->dat;
        // the cell's offset from the centre, negated, as RenderZones passes it (index 0xRC: row -> x, column -> z)
        float camX = -(float)(row - 1) * vars->mapCellSize.x;
        float camZ = -(float)(column - 1) * vars->mapCellSize.y;
        // every object the cell's sections list, once (the game would format a debug line per entry per section:
        // thousands a frame over nine cells, which dragged the frame rate down on the first try)
        static std::vector<u16> all;
        static std::vector<u8> seen;
        all.clear();
        seen.assign(map->voxelObjCount, 0);
        u32 sections = (u32)map->shortA * map->shortB;
        for (u32 n = 0; n < sections; n++) {
            CollideSection* sec = &map->collideSections[n];
            for (u16 k = 0; k < sec->voxelSceneCount; k++) {
                u16 idx = sec->voxelIndecies[k];
                if (idx >= map->voxelObjCount || seen[idx]) continue;
                seen[idx] = 1;
                if (map->voxelObjs[idx].header.type == VOXEL_Scene) all.push_back(idx);
            }
        }
        if (all.empty()) continue;
        objects += (u32)all.size();
        CollideSection list = {};
        list.voxelIndecies = all.data();
        list.voxelSceneCount = (u16)all.size();
        g = RenderVoxelScenesList(g, map, pos, &list, camX, camZ);
    }
    return g;
}

void Port_DrawDistanceNoteList(u32 commands) {
    static u32 longest = 0, frames = 0;
    if (commands > longest) longest = commands;
    if (++frames == 600) {
        if (Port_DrawDistanceLevel()) Port_Log("draw distance: the longest display list of %u frames: %u commands of %u", frames, longest, (unsigned)kPortGfxListCommands);
        longest = frames = 0;
    }
}
