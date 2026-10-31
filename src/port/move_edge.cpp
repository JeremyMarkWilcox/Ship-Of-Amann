// PORT (stage N8, Q17): MOVEMENT EDGE. See include/port/move_edge.h.

#include "globals.h"
#include "port/move_edge.h"
#include "port/enhance.h"
#include "port/port_log.h"
#include "combat/markers.h"
#include "engine/PlaneObj.h"
#include "engine/particle.h"
#include "engine/graphics.h"

namespace {

constexpr int kBandMaxPoints = 256;        // samples around the ring
constexpr float kBandStep = 0.5f;          // units of the ring per sample
constexpr float kBandHalfWidth = 0.06f;    // the line is 0.12 wide
constexpr float kBandLift = 0.05f;         // above the ground (along its normal; CombatMarkers::SetMarker's radius)
constexpr u8 kBandAlpha = 150;
constexpr u8 kBandR = 255, kBandG = 255, kBandB = 255;

struct BandPoint { vec3f inner, outer; };

BandPoint sPoints[kBandMaxPoints + 1];     // the last repeats the first (closes the ring)
int sPointCount = 0;
Vtx sVerts[2][2 * (kBandMaxPoints + 1)];   // double-buffered, like PlaneObj's
Mtx sIdentity[2];

constexpr float kTwoPi = 6.2831853f;

}  // namespace

int Port_MoveEdgeCount(float ringRadius, int gameCount) {
    if (!Port_Enhanced(PORT_ENH_MOVE_EDGE)) return gameCount;
    if (Port_EnhanceLevel(PORT_ENH_MOVE_EDGE) != 1) return gameCount;   // RING keeps the game's pennants
    int count = (int)(kTwoPi * ringRadius / kPortMarkerSpacing + 0.999f);
    if (count < gameCount) count = gameCount;
    if (count > PORT_MARKER_MAX) count = PORT_MARKER_MAX;
    Port_Log("move edge: %d pennants on a ring of radius %.2f (as shipped %d)", count, ringRadius, gameCount);
    return count;
}

void Port_MoveEdgeBandClear() { sPointCount = 0; }

void Port_MoveEdgeBandCreate(CombatEntity* ent, Borg9Data* mapDat) {
    sPointCount = 0;
    if (Port_EnhanceLevel(PORT_ENH_MOVE_EDGE) != 2) return;
    float radius = (float)ent->moveRange;
    if (radius <= 0.0f) return;
    playerData* actor = gGlobals.combatActors[ent->index];
    if (actor == NULL) return;
    int n = (int)(kTwoPi * radius / kBandStep + 0.999f);
    if (n < 24) n = 24;
    if (n > kBandMaxPoints) n = kBandMaxPoints;
    float cx = ent->GetCoord2X();
    float cz = ent->GetCoord2Y();
    float floorY = actor->collision.pos.y;
    bool grounded[kBandMaxPoints];
    int missed = 0;
    for (int i = 0; i < n; i++) {
        float a = kTwoPi * (float)i / (float)n;
        float dx = __sinf(a), dz = __cosf(a);
        vec3f pos;
        pos.x = cx + dx * radius;
        pos.z = cz + dz * radius;
        pos.y = floorY;
        grounded[i] = CombatMarkers::SetMarker(mapDat, &pos, kBandLift, 0) != 0;
        if (!grounded[i]) { pos.y = floorY + kBandLift; missed++; }
        // the line's two sides, at the sample's height
        sPoints[i].inner.x = cx + dx * (radius - kBandHalfWidth);
        sPoints[i].inner.z = cz + dz * (radius - kBandHalfWidth);
        sPoints[i].inner.y = pos.y;
        sPoints[i].outer.x = cx + dx * (radius + kBandHalfWidth);
        sPoints[i].outer.z = cz + dz * (radius + kBandHalfWidth);
        sPoints[i].outer.y = pos.y;
    }
    // a sample without ground: halfway between its neighbours (as the pennants do)
    for (int i = 0; i < n; i++) {
        if (grounded[i]) continue;
        float a = sPoints[(i + n - 1) % n].inner.y, b = sPoints[(i + 1) % n].inner.y;
        sPoints[i].inner.y = sPoints[i].outer.y = a + (b - a) * 0.5f;
    }
    sPoints[n] = sPoints[0];
    sPointCount = n;
    Port_Log("move edge: %s: range %d, line of %d points (%d without ground) around (%.1f, %.1f)",
             ent->charSheetP ? ent->charSheetP->name : "?", (int)ent->moveRange, n, missed, cx, cz);
}

Gfx* Port_MoveEdgeBandRender(Gfx* g) {
    if (sPointCount == 0) return g;
    u8 fb = Graphics::GetBufferChoice();
    Vtx* verts = sVerts[fb];
    u8 alpha = (u8)(kBandAlpha * gGlobals.brightness);
    u8 r = (u8)(kBandR * gGlobals.brightness), gr = (u8)(kBandG * gGlobals.brightness), b = (u8)(kBandB * gGlobals.brightness);
    int pairs = sPointCount + 1;
    for (int i = 0; i < pairs; i++) {
        SetVtx(&verts[2 * i].v, sPoints[i].inner.x, sPoints[i].inner.y, sPoints[i].inner.z, 0, 0, 0, r, gr, b, alpha);
        SetVtx(&verts[2 * i + 1].v, sPoints[i].outer.x, sPoints[i].outer.y, sPoints[i].outer.z, 0, 0, 0, r, gr, b, alpha);
    }
    guTranslate(&sIdentity[fb], 0.0f, 0.0f, 0.0f);
    g = PlaneObj_SetupGfx(g, 1);   // depth-tested, the plane objects' blend (the damage numbers' settings)
    gDPPipeSync(g++);
    gDPSetCombine(g++, 0xFFFFFF, 0xFFFE793C);   // shade only, no texture (as an untextured plane object)
    gSPTexture(g++, 0, 0, 0, 0, 0);
    gSPMatrix(g++, &sIdentity[fb], G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH);
    // 32 vertices at a time (16 pairs: 15 quads), the last pair carried into the next load
    for (int start = 0; start + 1 < pairs; start += 15) {
        int m = pairs - start;
        if (m > 16) m = 16;
        gSPVertex(g++, &verts[2 * start], 2 * m, 0);
        for (int j = 0; j + 1 < m; j++) {
            int v = 2 * j;
            gSP2Triangles(g++, v, v + 1, v + 2, 0, v + 1, v + 3, v + 2, 0);
        }
    }
    return g;
}
