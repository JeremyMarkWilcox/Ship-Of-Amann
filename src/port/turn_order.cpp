// PORT (U51, Q57): TURN ORDER (port/turn_order.h), Eternal Chaos's T4d strip without its own rules.
#include "port/turn_order.h"
#include "port/enhance.h"
#include "port/picture.h"
#include "port/port_log.h"
#include "globals.h"
#include "combat/CombatStruct.h"
#include "combat/CombatEntity.h"
#include "combat/turn.h"
#include "gameclasses/entity.h"
#include "ui/font.h"
#include "ui/widgets/BaseWidget.h"
#include "borg/borg8.h"
#include <cstdio>
#include <string>

Gfx* Port_TurnOrderDraw(Gfx* g) {
    if (!Port_Enhanced(PORT_ENH_TURN_ORDER) || !gCombatP || !font_pointer) return g;
    CombatTurn_s* t = &gCombatP->turn;
    if (!t->order || t->count == 0 || t->current >= t->count) return g;
    const float scale = 0.55f;
    const int y0 = 4;
    int x = 6;
    Port_PictureSideScope portSide(Port_PictureEdgeSide(-1));   // (at the window's left edge when wide)
    Color32 keep = font_pointer->col;
    std::string logLine;
    for (int i = t->current; i < t->count && x < 300; i++) {
        u8 index = t->order[i];
        CombatEntity* e = index < 18 ? gCombatP->combatEnts[index] : nullptr;
        if (!e || !e->charSheetP || Entity::isDead(e->charSheetP)) continue;
        char name[24];
        snprintf(name, sizeof name, "%.9s", e->charSheetP->name);
        int w = Font::GetWidthScaled(font_pointer, name, scale);
        if (x + w + 6 > 314) break;
        bool party = index < gCombatP->partyCount;
        bool now = i == t->current;
        g = DrawRectangle(g, x, y0, x + w + 4, y0 + 10, now ? 90 : 0, now ? 70 : 0, 0, 170);   // (now: a warm tag)
        font_pointer->col.R = party ? 120 : 235;
        font_pointer->col.G = party ? 200 : 110;
        font_pointer->col.B = party ? 255 : 90;
        font_pointer->col.A = 255;
        Font::PrintMain(font_pointer, &g, name, x + 2, y0, 0, 320, 0, 0, 320, 240, scale, scale);
        x += w + 7;
        logLine += logLine.empty() ? "" : ", ";
        logLine += name;
    }
    font_pointer->col = keep;
    static std::string lastLog;   // (the log: once per change of the coming turns)
    if (logLine != lastLog) {
        lastLog = logLine;
        if (!logLine.empty()) Port_Log("turn order: %s", logLine.c_str());
    }
    return g;
}
