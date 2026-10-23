// The trap and lock menu (disarm, pick, cast).
// Code: src/ui/menus/TrapMenu.cpp

#pragma once

#include "ui/widgets/WidgetChoiceDia.h"
#include "world/vobjects.h"

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct TrapMenu {
    static u8 InitMenu(voxelObject* v); // u8: returns WidgetHandler::AddWidget's result unchanged
    static u32 AttemptDisarm();
    static BaseWidget* AttemptDisarm(BaseWidget* a, BaseWidget* b);
    static BaseWidget* CloseMenu(BaseWidget* a, BaseWidget* b);
    static void TrapDisarmed();
    static void TrapExploded();
    static BaseWidget * TakeDamage(s16 level, char *firstLine);
    static u16 * GetTrapLV(voxelObject *v);
    
};