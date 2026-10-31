// PORT (stage N7b): the seam weld. See include/port/seam_weld.h.
#include "globals.h"
#include "port/seam_weld.h"
#include "port/port_log.h"
#include "borg/SceneData.h"
#include "borg/borg5.h"
#include "borg/borg2.h"
#include "world/ZoneEngine.h"
#include "engine/mathN64.h"   // _sqrtf (no <cmath> beside the game headers)
#include <cstdlib>
#include <cstring>
#include <vector>
#include <unordered_map>

namespace {

constexpr float kReach = 0.25f;      // a vertex this close to a neighbour's is the same vertex (the gaps seen: 0.03-0.06)
constexpr float kSame = 1.0e-4f;     // already coincident
constexpr u8 kWeldedMark = 1;        // SceneData::borg5_char[10] (spare; the scene is cleared when made)

struct Piece {
    Borg2Data* dat;
    float m[4][4];        // the draw's matrix for its vertices (row vectors: world = v * m)
    float inv[3][3];      // the inverse of the 3 x 3 part
    bool usable;
};

struct WorldVertex { float x, y, z; };

// The pieces of a scene with the matrix each is drawn with (as BorgAnimDrawSceneRaw builds it: the part's world
// matrix, the 3 x 3 scaled by the piece's scale, the translation x16). A piece drawn under two parts, or a
// billboard part, is left alone.
void ScenePieces(SceneData* scene, std::vector<Piece>* out) {
    Borg5Data* b5 = &scene->borg5->dat;
    out->assign(b5->borg2Count, Piece{ nullptr, {}, {}, false });
    std::vector<int> partOf(b5->borg2Count, -1);
    int b2Index = -1;
    int partIndex = -1;
    u16* ins = b5->instructions;
    for (u32 n = 0; n < b5->instructionCount; n++, ins++) {
        int op = (s16)*ins >> 8;
        u32 arg = *ins & 0xFF;
        if (op == B5INST_LOADVERTS) b2Index = (int)arg;
        else if (op == B5INST_MATRIX) partIndex = (int)arg;
        else if (op == B5INST_B2DLIST && b2Index >= 0 && partIndex >= 0 && (u32)b2Index < b5->borg2Count) {
            Piece& p = (*out)[b2Index];
            if (partOf[b2Index] == -1) {
                partOf[b2Index] = partIndex;
                Borg5Transform* part = b5->transforms + partIndex;
                p.dat = b5->borg2p[b2Index]->dat;
                p.usable = !(part->flag & 0x200);
                memcpy(p.m, &part->matrices->mfs[1], sizeof p.m);
                float scale = p.dat->scale;
                for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) p.m[r][c] *= scale;
                p.m[3][0] *= 16.0f; p.m[3][1] *= 16.0f; p.m[3][2] *= 16.0f;
                // the 3 x 3 inverse
                const float (*a)[4] = p.m;
                float det = a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1]) - a[0][1] * (a[1][0] * a[2][2] - a[1][2] * a[2][0]) +
                            a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0]);
                if (det > -1.0e-12f && det < 1.0e-12f) p.usable = false;
                else {
                    float d = 1.0f / det;
                    p.inv[0][0] = (a[1][1] * a[2][2] - a[1][2] * a[2][1]) * d;
                    p.inv[0][1] = (a[0][2] * a[2][1] - a[0][1] * a[2][2]) * d;
                    p.inv[0][2] = (a[0][1] * a[1][2] - a[0][2] * a[1][1]) * d;
                    p.inv[1][0] = (a[1][2] * a[2][0] - a[1][0] * a[2][2]) * d;
                    p.inv[1][1] = (a[0][0] * a[2][2] - a[0][2] * a[2][0]) * d;
                    p.inv[1][2] = (a[0][2] * a[1][0] - a[0][0] * a[1][2]) * d;
                    p.inv[2][0] = (a[1][0] * a[2][1] - a[1][1] * a[2][0]) * d;
                    p.inv[2][1] = (a[0][1] * a[2][0] - a[0][0] * a[2][1]) * d;
                    p.inv[2][2] = (a[0][0] * a[1][1] - a[0][1] * a[1][0]) * d;
                }
            } else if (partOf[b2Index] != partIndex) p.usable = false;
        }
    }
}

inline WorldVertex ToWorld(const Piece& p, const Vtx& v) {
    float x = v.v.ob[0], y = v.v.ob[1], z = v.v.ob[2];
    return { p.m[0][0] * x + p.m[1][0] * y + p.m[2][0] * z + p.m[3][0],
             p.m[0][1] * x + p.m[1][1] * y + p.m[2][1] * z + p.m[3][1],
             p.m[0][2] * x + p.m[1][2] * y + p.m[2][2] * z + p.m[3][2] };
}

// Both vertex lists of a piece: vertlist up to vertlist2, then vertcount from vertlist2.
template <class F> void EachVertex(Piece& p, F f) {
    Vtx* a = p.dat->vertlist;
    Vtx* b = p.dat->vertlist2;
    if (a && b && b > a) for (Vtx* v = a; v < b; v++) f(*v);
    if (b) for (u32 i = 0; i < p.dat->vertcount; i++) f(b[i]);
}

struct Grid {
    std::unordered_map<long long, std::vector<WorldVertex>> cells;
    static long long Key(float x, float y, float z) {
        long long gx = (long long)(x / kReach) + (1 << 20), gy = (long long)(y / kReach) + (1 << 20), gz = (long long)(z / kReach) + (1 << 20);
        return (gx << 42) ^ (gy << 21) ^ gz;
    }
    void Add(const WorldVertex& w) { cells[Key(w.x, w.y, w.z)].push_back(w); }
    // the nearest vertex within kReach (its squared distance in *d2), or false
    bool Nearest(const WorldVertex& w, WorldVertex* out, float* d2) const {
        bool found = false;
        float best = kReach * kReach;
        for (int dx = -1; dx <= 1; dx++) for (int dy = -1; dy <= 1; dy++) for (int dz = -1; dz <= 1; dz++) {
            auto it = cells.find(Key(w.x + dx * kReach, w.y + dy * kReach, w.z + dz * kReach));
            if (it == cells.end()) continue;
            for (const WorldVertex& c : it->second) {
                float ex = c.x - w.x, ey = c.y - w.y, ez = c.z - w.z;
                float d = ex * ex + ey * ey + ez * ez;
                if (d < best) { best = d; *out = c; found = true; }
            }
        }
        *d2 = best;
        return found;
    }
};

bool gOff = false, gOffChecked = false;

void WeldScene(SceneData* scene, const std::vector<SceneData*>& references, const char* what, int cellX, int cellZ) {
    std::vector<Piece> pieces;
    ScenePieces(scene, &pieces);
    Grid grid;
    u32 referenceVertices = 0;
    for (SceneData* ref : references) {
        std::vector<Piece> refPieces;
        ScenePieces(ref, &refPieces);
        for (Piece& p : refPieces) {
            if (!p.usable) continue;
            EachVertex(p, [&](Vtx& v) { grid.Add(ToWorld(p, v)); referenceVertices++; });
        }
    }
    u32 moved = 0, vertices = 0;
    float farthest = 0.0f, residual = 0.0f;
    for (Piece& p : pieces) {
        if (!p.usable) continue;
        EachVertex(p, [&](Vtx& v) {
            vertices++;
            WorldVertex w = ToWorld(p, v), target;
            float d2;
            if (!grid.Nearest(w, &target, &d2) || d2 < kSame * kSame) return;
            // back into the piece's model space: v = (target - t) * inv
            float rx = target.x - p.m[3][0], ry = target.y - p.m[3][1], rz = target.z - p.m[3][2];
            v.v.ob[0] = rx * p.inv[0][0] + ry * p.inv[1][0] + rz * p.inv[2][0];
            v.v.ob[1] = rx * p.inv[0][1] + ry * p.inv[1][1] + rz * p.inv[2][1];
            v.v.ob[2] = rx * p.inv[0][2] + ry * p.inv[1][2] + rz * p.inv[2][2];
            moved++;
            if (d2 > farthest) farthest = d2;
            WorldVertex after = ToWorld(p, v);
            float ex = after.x - target.x, ey = after.y - target.y, ez = after.z - target.z;
            float r2 = ex * ex + ey * ey + ez * ez;
            if (r2 > residual) residual = r2;
        });
    }
    if (references.empty())
        Port_Log("seam weld: cell (%d, %d) %s: the first drawn (%u vertices): the reference", cellX, cellZ, what, vertices);
    else
        Port_Log("seam weld: cell (%d, %d) %s: %u of %u vertices moved onto %zu neighbour models' (%u vertices); farthest %.3f, left %.5f",
                 cellX, cellZ, what, moved, vertices, references.size(), referenceVertices, _sqrtf(farthest), _sqrtf(residual));
}

bool WeldOff() {
    if (!gOffChecked) {
        gOffChecked = true;
        gOff = getenv("AMANN_NO_WELD") != nullptr;
        if (gOff) Port_Log("seam weld: off (AMANN_NO_WELD)");
    }
    return gOff;
}

} // namespace

void Port_SeamWeldScene(SceneData* scene, SceneData* const* others, int otherCount, int x, int y) {
    if (WeldOff() || !scene || scene->borg5_char[10] == kWeldedMark) return;
    std::vector<SceneData*> references;
    for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) {
        ZoneDat* cell = &gGlobals.gameVars.ZoneDatMtx[r][c];
        SceneData* candidates[2] = { cell->sceneDat0x4, cell->SceneDat0x14 };
        for (SceneData* o : candidates)
            if (o && o != scene && o->borg5_char[10] == kWeldedMark) references.push_back(o);
    }
    for (int i = 0; i < otherCount; i++)
        if (others[i] && others[i] != scene && others[i]->borg5_char[10] == kWeldedMark) references.push_back(others[i]);
    WeldScene(scene, references, "far model", x, y);
    scene->borg5_char[10] = kWeldedMark;
}

void Port_SeamWeldCell(ZoneDat* cell) {
    if (WeldOff()) return;
    SceneData* scenes[2] = { cell->sceneDat0x4, cell->SceneDat0x14 };
    for (int s = 0; s < 2; s++) {
        SceneData* scene = scenes[s];
        if (!scene || scene->borg5_char[10] == kWeldedMark) continue;   // (drawn just now: its matrices are computed)
        // the other loaded cells' models already drawn (their matrices computed and their own welds done)
        std::vector<SceneData*> references;
        int cellX = -1, cellZ = -1;
        for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) {
            ZoneDat* other = &gGlobals.gameVars.ZoneDatMtx[r][c];
            if (other == cell) { cellX = r; cellZ = c; }
            SceneData* candidates[2] = { other->sceneDat0x4, other->SceneDat0x14 };
            for (SceneData* o : candidates)
                if (o && o != scene && o->borg5_char[10] == kWeldedMark) references.push_back(o);
        }
        WeldScene(scene, references, s == 0 ? "model" : "second model", cellX, cellZ);
        scene->borg5_char[10] = kWeldedMark;
    }
}
