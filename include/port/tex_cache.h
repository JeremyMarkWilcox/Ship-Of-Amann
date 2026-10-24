// PORT: keeping Fast3D's texture cache honest (stage A5 G5). Code: src/port/tex_cache.cpp.
//
// Fast3D keeps every texture it has uploaded, keyed by the address of its pixels (and of its palette), not by their
// content. The game changes what is at an address in two ways, and Fast3D would go on drawing the old picture:
//   - memory is freed and used again for something else (a Borg file freed and another loaded in its place, on map
//     changes and when menus close): the game heap reports every free (N64HeapFree -> Port_TexMemFreed);
//   - pixels are written in place (moving textures, moveBitmap16/32; G6 the pause and save pictures):
//     Port_TexMemChanged.
// The ranges are queued; before each frame is drawn the program (port/gfx_draw.cpp) takes them
// (Port_TexTakeRanges) and drops every cached texture whose pixels or palette lie in one. Only while a program
// takes them: the check mode and the Linux test program only count.
// A debug switch clears the whole cache every frame (the frame wrapper sends G_INVALTEXCACHE 0, port/gfx_frame.h):
// if a scene looks different with it, a writer is missing here.

#pragma once

#include <cstddef>
#include <vector>
#include "typedefs.h"

void Port_TexMemFreed(const void* p, size_t bytes);
void Port_TexMemChanged(const void* p, size_t bytes);

struct Port_TexRange {
    uintptr_t start, end;   // [start, end)
};
void Port_TexSetTaken(bool taken);   // the program takes the ranges (else they are only counted)
// The ranges queued since the last call, sorted and merged.
std::vector<Port_TexRange> Port_TexTakeRanges();
bool Port_TexInRanges(const std::vector<Port_TexRange>& ranges, uintptr_t addr);

void Port_TexSetClearEveryFrame(bool on);   // the debug switch
bool Port_TexClearEveryFrame();

struct Port_TexCounts {
    u64 freed;      // frees reported
    u64 changed;    // in-place changes reported
    u64 dropped;    // cached textures dropped (the program counts them: Port_TexNoteDropped)
};
void Port_TexNoteDropped(u32 n);
Port_TexCounts Port_TexGetCounts();
void Port_TexReport();   // a log line
