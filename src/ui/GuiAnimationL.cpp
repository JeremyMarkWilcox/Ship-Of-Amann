// =============================================================================
// UI: the "fade out, then free" animator (GuiAnimatorL)
//
// GuiAnimatorL runs another animator (link), usually a fade to transparent,
// and when that one is finished it removes a widget from its parent and puts
// it on the free queue. Menus use it to let an old icon or text fade away
// before it is deleted (e.g. the party menu's equipment icons).
// The file ends with this file's copies of GuiAnimator's inline functions
// (destructor and vMethA, from GuiAnimation.h), which the compiler writes
// after the vtables.
//
// Used by: the menus, through GuiAnimationManager.
//
// ROM: 0x3FCE0-0x3FF50 (Rev 1), yaml piece unk_3fce0.
// =============================================================================
// BUILD: unk_3fce0 3fce0   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/GuiAnimation.h"
#include "borg/freeQueue.h"

// Runs fade (an animator), then frees widget.
GuiAnimatorL::GuiAnimatorL(GuiAnimator* fade, BaseWidget* widget) {
    this->link = fade;
    this->w = widget;
    this->spd = 1.0;
}

// Frees the linked animator (if it is still there).
GuiAnimatorL::~GuiAnimatorL() {
    if (this->link) {
        delete this->link;
        this->link = NULL;
    }
}

// Ends now: frees the widget and the linked animator.
void GuiAnimatorL::FreeLinked() {
    if (this->w) {
        BaseWidget* parent = this->w->parent;
        if (parent) parent->Unlink(this->w);
        FREEQ(this->w, Widget);
        this->w = NULL;
    }
    if (this->link) {
        delete this->link;
        this->link = NULL;
    }
    this->elapsed = this->spd;
}

// One step: the linked animator, or the end once it is finished.
void GuiAnimatorL::vMethA(s32 time) {
    if (this->link->Finished()) FreeLinked();
    else this->link->vMethA(time);
}

// (nothing to show: the linked animator does the work)
inline u32 GuiAnimatorL::vMethB(f32 progress) {
    return 0;   // PORT: an explicit return (none before; no caller reads it)
}
