// PORT (stage N7b): the seam weld. Code: src/port/seam_weld.cpp.
//
// Every outdoor cell is its own model, and where two cells meet, the vertices the artists meant to coincide end up
// 0.03-0.06 units apart (in the game's x16 units) after each cell's part matrices: a crack the sky shows through
// (the N64's 320 x 240 and its blur hid it). The meshes themselves are watertight (N7a's census: no T-junctions,
// no near misses inside a cell), so the fix is a weld: when a cell is first drawn (its part matrices are computed
// then), every vertex of it within kReach of a vertex of an already-drawn neighbour cell is moved, in its own
// model space, so that it lands exactly on the neighbour's (float vertices and matrices: GBI_FLOATS, N7a). The
// first cell drawn is the reference; later cells snap to it; a cell loaded again snaps to whatever is there.
// Always on (broken content is fixed outright); AMANN_NO_WELD=1 turns it off for comparisons; the log says what
// each weld moved ("seam weld: ...").
#pragma once
#include "typedefs.h"

struct SceneData;
struct ZoneDat;

// Weld `cell`'s models to the other loaded cells' (the 3 x 3), once per model; called after the cell is drawn.
void Port_SeamWeldCell(ZoneDat* cell);
// Weld one scene (a DRAW DISTANCE far cell, N1) to the 3 x 3's welded models and to the welded ones among `others`
// (the other far cells' scenes; NULLs allowed), once; called after it is drawn. x, y name the cell for the log.
void Port_SeamWeldScene(SceneData* scene, SceneData* const* others, int otherCount, int x, int y);
