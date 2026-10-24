// =============================================================================
// UI: GUI animation manager
//
// Menus animate small things (a value fading, a part sliding in) with
// "animator" objects (GuiAnimator and its subclasses). The manager keeps a
// fixed-size list of running animators: every frame it moves each one
// forward, and deletes the ones that are finished.
//
// Used by: menus and widgets with animations (e.g. DollMenu, WidgetChild6).
//
// ROM: 0xCCF20-0xCD190 (Rev 1; second part of splat's other/freequeue)
// =============================================================================
// BUILD: GuiAniManager ccf20   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "ui/GuiAnimation.h"
#include "lib/stringN64.h"
#include "engine/heapN64.h"

// Make a manager with room for <size> animators.
GuiAnimationManager::GuiAnimationManager(u32 size) {
    unk0 = 0;
    present = 0;
    max = size;
    ptr = (GuiAnimator **)passto_new(size * sizeof(GuiAnimator *));
    N64memset(ptr, 0, max * sizeof(GuiAnimator *));
}

// Delete all animators and the list itself.
GuiAnimationManager::~GuiAnimationManager() {
    Clear();
    delete ptr;
    ptr = NULL;
}

// Put an animator in the first free slot.
void GuiAnimationManager::AddItem(GuiAnimator *animator) {
    for (u32 i = 0; i < max; i++) {
        if (ptr[i] == NULL) {
            ptr[i] = animator;
            break;
        }
    }
    present++;
}

// Move every animator forward by <delta>; delete the finished ones.
void GuiAnimationManager::Tick(u32 delta) {
    for (u32 i = 0; i < max; i++) {
        GuiAnimator *animator = ptr[i];
        if (animator) {
            // elapsed counts up to spd: the animator is finished when it gets there
            int finished = animator->elapsed >= animator->spd;
            if (finished) {
                delete animator;
                ptr[i] = NULL;
                present--;
            }
            else animator->vMethA(delta);
        }
    }
}

// Delete all animators.
void GuiAnimationManager::Clear() {
    for (u32 i = 0; i < max; i++) {
        GuiAnimator *animator = ptr[i];
        if (animator) {
            delete animator;
            ptr[i] = NULL;
        }
    }
    present = 0;
}
