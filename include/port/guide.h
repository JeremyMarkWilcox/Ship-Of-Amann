// PORT (stage V, Q34): the QUEST GUIDE setting. For players who get lost: what to do next, from the story's own event
// flags. Neutral texts (no story of its own, Jeremy 2026-11-02), off by default (ORIGINAL); per game, like every
// enhancement row. V1: NEXT STEP (a "Next:" line in the journal; a short line on the map when the step changes and
// on D-pad Up). Later: + COMPASS (a mark on the compass ring), + MAPS (markers on the world map).
// The steps: 68 from the new game to the end (48 main with M30a, M30b, M33a since 2026-11-24; 20 optional: M16 Pandara is optional; research in claude/GUIDE_PLAN.md). A step is
// current while every flag it needs is set and none of its "clear" flags (its done flag among them) is. Main steps are
// gold, optional ones blue. Code: src/port/guide.cpp.
#pragma once

#include "typedefs.h"

struct PortGuideStep {
    u8 id;               // 1-46: main step Mnn; 101-118: optional step Onn
    bool main;
    const char* hint;    // <= 38 characters, the game's font (no % or ;)
    u16 needs[3];        // all set (0 ends the list)
    u16 clear[3];        // none set
    u8 until;            // (optional steps) hidden once main step `until` is current or done; 0: no limit
    s8 region;           // the target (V2, V3): the map region, its cell, the position in the cell; -1 unknown
    s8 cellX, cellY;
    float x, z;
    char sub;            // 'a', 'b': a main step put between main step `id` and the next (M30a; 2026-11-24, the story
                         // run's gaps), after `id` in the table; 0 for the rest
};
// A step's name as the docs and the story path write it: "M30", "M30a", "O07".
void Port_GuideLabel(const PortGuideStep* s, char out[8]);

bool Port_GuideOn();                        // the setting is on (NEXT STEP or more) in a game
int Port_GuideStepCount();
const PortGuideStep* Port_GuideStep(int i);
// The current steps, main ones first: up to `max` table indexes into `out`. Returns how many.
int Port_GuideCurrent(int* out, int max);
// Step `i` is current by the flags alone (the data check; no game needed, only the flag table).
bool Port_GuideStepCurrent(int i);
// The first current main step's id (1-46), or 0 (none, or the guide off): a script's `expect guide <n>`.
int Port_GuideFirstMain();
// Each controller read (src/engine/Controller.cpp): the HUD line's timer, a changed step, D-pad Up.
void Port_GuideTick(u16 buttons);
// The HUD line on the map (GameTrek.cpp, after the autosave note): the current main steps, for four seconds.
Gfx* Port_GuideDraw(Gfx* g);
// A script's `guide`: log the current steps (with V2 the bearing to each).
void Port_GuideLog();
// V2 (+ COMPASS): the setting is at + COMPASS or more.
bool Port_GuideCompassOn();
// Where step `step` (a table index) points from the player: the bearing in world units (x east, z south) to its
// target, or to the first door on the way (`door` true). False: no target or no way.
bool Port_GuidePoint(int step, float* dx, float* dz, bool* door);
// The data check: the way from region r, cell (x, y) to step `step`'s target: the cell pointed at, and whether it's a
// door on the way. False: no way. The doors in the way's table (built on the first call).
bool Port_GuideWayFrom(int step, int r, int x, int y, int* wx, int* wy, bool* door);
int Port_GuideDoorCount();
// (the data check, U14) the way to `step` from (r, x, y) exists with every door, and the first door on it the game keeps
// shut now waits on `*flag` (unset): true
bool Port_GuideWayBlocker(int step, int r, int x, int y, u16* flag);
// V3 (+ MAPS): the setting is at + MAPS.
bool Port_GuideMapsOn();
// Where step `step` (a table index) goes on the world map: an Overworld cell and the place in it (the step's own on
// the Overworld; elsewhere the Overworld door the way leaves by, or any Overworld door into its region).
bool Port_GuideMapPlace(int step, int* cellX, int* cellY, float* px, float* pz);
bool Port_GuideMapPlaceFrom(int step, int r, int x, int y, int* cellX, int* cellY, float* px, float* pz);   // (the check)
// The marks on the compass ring (GameTrek.cpp, after Compass::Draw; outdoors, where the compass is drawn).
struct vec2f;
Gfx* Port_GuideCompassDraw(Gfx* g, vec2f* dir);
// V2b: indoors, a dot on the corner map (GameTrek.cpp, after MiniMap::Render; + COMPASS and more).
Gfx* Port_GuideMinimapDraw(Gfx* g);
void Port_GuideLogMinimap();   // (a script's `guide`: where the corner map's dots go)
