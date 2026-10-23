// =============================================================================
// UI: the widget animators' list allocation
//
// passto_new hands an allocation request on to operator new. GuiAniManager
// allocates its animator list through it, like the animators themselves.
//
// Used by: GuiAniManager.
//
// ROM: 0xCD190-0xCD1B0 (Rev 1; splat name other/doubleMalloc)
// =============================================================================
// BUILD: other/doubleMalloc cd190

#include "globals.h"
#include "engine/heapN64.h"
#include "ui/GuiAnimation.h"

// Allocate `size` bytes through operator new.
void *passto_new(u32 size) { return operator new(size); }
