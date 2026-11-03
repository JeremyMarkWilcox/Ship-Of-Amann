// PORT (stage V, Q34): the QUEST GUIDE setting. For players who get lost: what to do next, from the story's own event
// flags. Neutral texts (no story of its own, Jeremy 2026-11-02), off by default (ORIGINAL); per game, like every
// enhancement row. V1: NEXT STEP (a "Next:" line in the journal; a short line on the map when the step changes and
// on D-pad Up). Later: + COMPASS (a mark on the compass ring), + MAPS (markers on the world map).
// The steps: 64 from the new game to the end (45 main, 19 optional: M16 Pandara is optional; research in claude/GUIDE_PLAN.md). A step is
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
};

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
// A script's `guide`: log the current steps.
void Port_GuideLog();
