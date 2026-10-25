// PORT: the display-list walker (stage A5 G1). Code: src/port/gfx_walk.cpp.
//
// Follows a frame's display list the way libultraship's Fast3D will, without drawing: segments (G_MOVEWORD
// G_MW_SEGMENT), nested and branched lists (G_DL), and Fast3D's rule that an address is segmented only when bit 0
// is set (Interpreter::SegAddr). So the game's lists can be checked on Linux, where nothing is drawn, and on
// Windows during scripted runs.
//
// What it finds (each is a failure in a scripted run, see port/script.h):
//   unmarked    an address that looks like an N64 segment address (0x01000000-0x0FFFFFFF, bit 0 clear) and isn't
//               in the game heap: Fast3D would read it as a pointer
//   unresolved  a marked address in a segment that was never set, or a list call to nothing
//   bad segment a marked address with a segment number past 15, or a segment base that is itself marked
//   unknown op  a command that is neither F3DEX2 nor one of the libultraship extensions the port uses
//   overflow    a list longer than its buffer
//   too deep    lists nested deeper than F3DEX2's 18 levels
//   runaway     more than 2,000,000 commands in one frame (a list that never ends)
// It also counts, for the log: commands per frame, depth clears (colour image = the depth buffer), colour images
// that are neither a frame buffer nor the depth buffer, texture cache invalidations, and tile loads that an
// unpatched Fast3D reads as block loads (their size equals their image's row size: the font's 4x9 glyphs on a
// 36-wide sheet), and one-row tile loads as wide as their image and not a whole 8-byte line (it read them as 0 rows:
// the 1x1 pixel the game stretches into boxes). Those draw right with our libultraship fixes
// (cmake/patch-libultraship.cmake), so they're no failure.

#pragma once

#include "typedefs.h"
#include "port/sched.h"

enum Port_GfxFinding {
    kGfxUnmarked,
    kGfxUnresolved,
    kGfxBadSegment,
    kGfxUnknownOp,
    kGfxOverflow,
    kGfxTooDeep,
    kGfxRunaway,
    kGfxFindingKinds
};

struct Port_GfxWalkStats {
    u32 frames;            // lists walked
    u64 commands;          // commands followed, in all
    u32 maxCommands;       // the most in one frame
    u32 maxListBytes;      // the longest top-level list (bytes)
    u32 depthClears;       // colour image set to the depth buffer
    u32 otherColorImages;  // colour image neither a frame buffer nor the depth buffer
    u32 invalidations;     // G_INVALTEXCACHE commands
    u32 tilesAsBlocks;     // tile loads an unpatched Fast3D would read as block loads (fixed by our patch, fix 1)
    u32 oneRowTiles;       // one-row tile loads an unpatched Fast3D would read as empty (fix 2)
    u32 shapeClashes;      // tile loads an unpatched Fast3D's cache mixes up with an earlier one of another shape (fix 3)
    u32 findings[kGfxFindingKinds];
};

// Walk one list. listBytes: its length; bufferBytes: its buffer (0: no overflow check). `context` goes into the
// log with each finding (e.g. "retrace 785, app 0, game 15").
void Port_GfxWalk(const Gfx* list, u32 listBytes, u32 bufferBytes, const char* context);
// Walk a frame as Fast3D gets it: `frame` is the port's wrapper (port/gfx_frame.h) around the task's list.
void Port_GfxWalkFrame(OSScTask* task, const Gfx* frame);
// A scheduler graphics handler that wraps the task's list and walks it (the Linux test program: nothing is drawn).
void Port_GfxWalkTask(OSScTask* task);
// Forget everything walked. logFindings: log each kind's first finding as it happens (the check mode turns it off).
void Port_GfxWalkReset(bool logFindings = true);
const Port_GfxWalkStats& Port_GfxWalkGetStats();
u32 Port_GfxWalkFindingCount();   // all findings, of every kind
// Log a summary: counts, and up to 3 examples of each kind of finding.
void Port_GfxWalkReport();
