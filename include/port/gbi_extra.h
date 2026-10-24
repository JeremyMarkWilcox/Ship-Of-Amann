// PORT: the GBI commands the game uses that libultraship leaves to the port. libultraship encodes
// them as __gSPSegment, __gSPDisplayList and __gSPVertex and expects each port to supply the plain
// names (the HarbourMasters ports make them functions that turn an asset path into a pointer first).
// For now they are thin aliases, so Fast3D gets exactly libultraship's encoding; A3/A5 may turn them
// into such functions once the game's assets come from archives.

#pragma once

#include "libultraship/libultra/gbi.h"

#define gSPSegment(pkt, segment, base) __gSPSegment(pkt, segment, base)
#define gSPDisplayList(pkt, dl) __gSPDisplayList(pkt, dl)
#define gSPVertex(pkt, v, n, v0) __gSPVertex(pkt, v, n, v0)
