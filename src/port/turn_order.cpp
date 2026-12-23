// PORT (U51, Q57; U76): TURN ORDER (port/turn_order.h): the coming turns as portraits along the top.
#include "port/turn_order.h"
#include "port/enhance.h"
#include "port/picture.h"
#include "port/image2d.h"
#include "port/battle_info.h"   // (U76c) the stamina
#include "port/shadow_plate.h"
#include "gameclasses/CharStats.h"
#include "ui/portraits.h"
#include "port/port_log.h"
#include "globals.h"
#include "combat/CombatStruct.h"
#include "combat/CombatEntity.h"
#include "combat/CombatGui.h"
#include "combat/turn.h"
#include "gameclasses/entity.h"
#include "ui/font.h"
#include "ui/widgets/WidgetBorg8Combat.h"
#include "borg/borg8.h"
#include <cstdio>
#include <string>

extern u8 gCombatPortraitCount;
extern CombatPortrait* gCombatPortraits;

namespace {
const int kAtLeast = 5;                 // (Jeremy: "the icons will always repeat (5) minimum")
const float kBig = 26.0f, kSmall = 20.0f;   // the portraits' sizes (game pixels)
// (U76b, Jeremy: "spaced more", "about half a portrait space"): half a portrait between them and at the window's ends
const float kGap = kSmall * 0.5f, kTop = 6.0f;
float sLeft = 8.0f;                     // the row's left end this frame (centred in the window)
const int kSlideFrames = 10;            // a turn's slide
const u8* sLastOrder = nullptr;         // the turn the row last showed
int sLastCurrent = -1;
u8 sLastHead = 0xFF;                    // its leftmost fighter (drawn sliding out)
u32 sSlideStart = 0;
bool sSliding = false;

Borg8Header* PortraitOf(u8 index) {    // the fighter's portrait, as the game's side portraits have it loaded
    for (u16 i = 0; i < gCombatPortraitCount; i++) {
        CombatPortrait* p = &gCombatPortraits[i];
        if (p->cEntIndex == index && p->basePortait && p->basePortait->borg8) return p->basePortait->borg8;
    }
    return nullptr;
}

// A slot's place along the row, p = 0 the leftmost (bigger), p fractional while sliding, p < 0 sliding out
void Slot(float p, float* x, float* size) {
    if (p < 1.0f) {
        *size = kBig;
        if (p > 0.0f) *size = kBig + (kSmall - kBig) * p;
        *x = sLeft + p * (kBig + kGap);
    } else {
        *size = kSmall;
        *x = sLeft + kBig + kGap + (p - 1.0f) * (kSmall + kGap);
    }
}

Gfx* DrawOne(Gfx* g, u8 index, float x, float size, u8 alpha) {
    CombatEntity* e = index < 18 ? gCombatP->combatEnts[index] : nullptr;
    if (!e) return g;
    bool party = index < gCombatP->partyCount;
    float y = kTop + (kBig - size) * 0.5f;
    // the plate a pixel past the portrait all round: its ragged rim shows the side (Jeremy: blue for the heroes, red for
    // enemies; U76d: "a border around it with the colored png like before just not solid"; U76c's plate with no
    // margin showed its soft edge on two sides only, an L)
    float rim = 1.0f;
    if (party) g = Port_ShadowPlateTinted(g, x - rim, y - rim, x + size + rim, y + size + rim, 70, 120, 235, alpha);
    else g = Port_ShadowPlateTinted(g, x - rim, y - rim, x + size + rim, y + size + rim, 205, 45, 40, alpha);
    Borg8Header* pic = PortraitOf(index);
    if (pic && pic->dat.Width && pic->dat.Height) {
        Port_Image2DScope port2d(PORT_2D_COMBAT);
        g = Borg8_DrawSimple(g, pic, x, y, size / pic->dat.Width, size / pic->dat.Height, 255, 255, 255, alpha);
    } else if (font_pointer && e->charSheetP) {   // (no portrait: the name's first letter)
        char letter[2] = { e->charSheetP->name[0], 0 };
        Color32 keep = font_pointer->col;
        font_pointer->col.R = font_pointer->col.G = font_pointer->col.B = 255;
        font_pointer->col.A = alpha;
        Font::PrintMain(font_pointer, &g, letter, (s32)(x + size * 0.3f), (s32)(y + size * 0.2f), 0, 320, 0, 0, 320, 240,
                        1.0f, 1.0f);
        font_pointer->col = keep;
    }
    // (U76c, Jeremy: "The stamina/health should still be displayed to the right of both the enemies and heroes"): the
    // side portraits' bar, beside the portrait: black, the health in its colour from the bottom, with BATTLE INFO the
    // stamina (lost first) at the top of it in its own colour, as CombatDrawHealthbar (Gui.cpp)
    CharSheet* chara = e->charSheetP;
    if (chara && x >= 0.0f && Entity::getHPMax(chara) > 0) {
        u16 bx = (u16)(x + size + 3.0f), by = (u16)y, bb = (u16)(y + size);   // (past the plate's rim)
        float frac = (float)Entity::getHPCurrent(chara) / (float)Entity::getHPMax(chara);
        if (frac > 1.0f) frac = 1.0f;
        if (frac < 0.0f) frac = 0.0f;
        u16 top = (u16)(bb - (bb - by) * frac);
        if (top == bb && frac > 0.0f) top--;
        Color32 hp = getHPColor(chara), hpB;
        Portraits::BlendColors(&hp, &hpB, gGlobals.brightness);
        g = DrawRectangle(g, bx, by, bx + 3, bb, 0, 0, 0, alpha);
        g = DrawRectangle(g, bx, top, bx + 3, bb, hpB.R, hpB.G, hpB.B, alpha);
        if (Port_BattleInfoOn()) {
            float stam = (float)CharStats::getModded(chara->Stats, STAT_STAM) / (float)Entity::getHPMax(chara);
            if (stam > frac) stam = frac;
            u16 sb = (u16)(top + (bb - by) * stam);
            if (sb > top) {
                // (U76d, Jeremy: "stamina needs to be slightly dark blue or else it looks like the bar is empty": the
                // pale blue of the party page's rope reads as an empty bar this thin)
                // (2026-12-14: these are the bars Jeremy approved in the mockup: the same mint as CombatDrawHealthbar's,
                // the ring at its end marking the split)
                Color32 sc, scB;
                Port_BattleInfoStaminaColor(&sc);
                Portraits::BlendColors(&sc, &scB, gGlobals.brightness);
                g = DrawRectangle(g, bx, top, bx + 3, sb, scB.R, scB.G, scB.B, alpha);
            }
            // (Jeremy's report 2026-12-14-212456: no rings in battle: with TURN ORDER these bars are the ones shown,
            // not CombatDrawHealthbar's) a mod's ring where the Stamina ends; broken on the HP's top with none left
            Color32 white = { 255, 255, 255, 255 }, whiteB;
            Portraits::BlendColors(&white, &whiteB, gGlobals.brightness);
            bool none = CharStats::getModded(chara->Stats, STAT_STAM) < 1;
            if (!none && sb > top && sb < bb)
                g = Port_BattleInfoRingDraw(g, bx + 1.5f, sb, false, whiteB.R, whiteB.G, whiteB.B, alpha);
            else if (none && frac > 0.0f)
                g = Port_BattleInfoRingDraw(g, bx + 1.5f, top, true, whiteB.R, whiteB.G, whiteB.B, alpha);
        }
    }
    return g;
}
} // namespace

namespace {
std::vector<u8> sNext;      // (U76e) the next round's order
bool sHaveNext = false;
u32 sNextOdd = 0;
}
void Port_TurnOrderSetNext(const std::vector<u8>& order, u32 oddRound) {
    sNext = order;
    sHaveNext = true;
    sNextOdd = oddRound;
}
bool Port_TurnOrderTakeNext(std::vector<u8>* order, u32 oddRound) {
    if (!sHaveNext || sNextOdd != oddRound) return false;
    *order = sNext;
    sHaveNext = false;
    return true;
}
void Port_TurnOrderReset() {
    sHaveNext = false;
    sNext.clear();
}

void Port_TurnOrderList(const u8* order, int count, int current, const bool* standing, int atLeast, std::vector<u8>* out,
                        const std::vector<u8>* next) {
    out->clear();
    if (!order || count <= 0) return;
    for (int i = current; i < count; i++)
        if (standing[order[i]]) out->push_back(order[i]);
    if (next) {   // (U76e) the next round as it will be, then again
        bool anyNext = false;
        for (u8 i : *next) anyNext = anyNext || standing[i];
        while (anyNext && (int)out->size() < atLeast)
            for (size_t i = 0; i < next->size() && (int)out->size() < atLeast; i++)
                if (standing[(*next)[i]]) out->push_back((*next)[i]);
        if (anyNext) return;
    }
    bool any = false;
    for (int i = 0; i < count; i++) any = any || standing[order[i]];
    while (any && (int)out->size() < atLeast)
        for (int i = 0; i < count && (int)out->size() < atLeast; i++)
            if (standing[order[i]]) out->push_back(order[i]);
}

bool Port_TurnOrderHidesSides() {
    return Port_Enhanced(PORT_ENH_TURN_ORDER) && gCombatP != nullptr;
}

Gfx* Port_TurnOrderDraw(Gfx* g) {
    if (!Port_Enhanced(PORT_ENH_TURN_ORDER) || !gCombatP) return g;
    CombatTurn_s* t = &gCombatP->turn;
    if (!t->order || t->count == 0 || t->current >= t->count) return g;
    bool standing[256] = {};
    for (int i = 0; i < 18 && i < gCombatP->EntCount; i++) {
        CombatEntity* e = gCombatP->combatEnts[i];
        standing[i] = e && e->charSheetP && !Entity::isDead(e->charSheetP);
    }
    // how many: a round's turns or the fighters standing, at least 5, at most what fits across the window with half a portrait at each end
    // (U76b, Jeremy: "centered and (5) in the min. It should take up the entire top ... in larger battles")
    float width = 320.0f + 2.0f * Port_PictureWideExtra();   // (the window's width in game pixels)
    int fits = 1 + (int)((width - kSmall - kBig) / (kSmall + kGap));
    int roundTurns = 0;
    for (int i = 0; i < t->count; i++) roundTurns += standing[t->order[i]] ? 1 : 0;
    int fighters = 0;   // (a slow fighter acts every other round: a round can have fewer turns than fighters)
    for (int i = 0; i < 256; i++) fighters += standing[i] ? 1 : 0;
    int want = roundTurns > kAtLeast ? roundTurns : kAtLeast;
    if (fighters > want) want = fighters;
    if (want > fits) want = fits;
    // (U76e, Jeremy: "At the end of the battle ... it would be better if it just closed"): no row once a side is down
    bool partyUp = false, enemyUp = false;
    for (int i = 0; i < 18 && i < gCombatP->EntCount; i++) {
        if (!standing[i]) continue;
        if (i < gCombatP->partyCount) partyUp = true;
        else enemyUp = true;
    }
    if (!partyUp || !enemyUp) {
        sLastCurrent = -1, sLastHead = 0xFF, sSliding = false;
        return g;
    }
    std::vector<u8> row;
    // (a next round kept while the row was off at this round's start was drawn for this very round: not the next one)
    bool nextIsNext = sHaveNext && sNextOdd == (t->oddRound ^ 1);
    Port_TurnOrderList(t->order, t->count, t->current, standing, want, &row, nextIsNext ? &sNext : nullptr);
    if (row.empty()) return g;
    if ((int)row.size() > want) row.resize(want);
    sLeft = (width - (kBig + (float)(row.size() - 1) * (kSmall + kGap))) * 0.5f;
    // a turn on: the row slides one place left, the one who acted sliding out
    u32 now = gCombatP->renderTicker;
    if (t->order != sLastOrder || t->current != sLastCurrent) {
        if (sLastCurrent >= 0 && sLastHead != 0xFF) {
            sSliding = true;
            sSlideStart = now;
        }
        sLastOrder = t->order;
        sLastCurrent = t->current;
    }
    float f = 0.0f;   // 1 at a slide's start, 0 at rest
    if (sSliding) {
        u32 n = now - sSlideStart;
        if (n >= (u32)kSlideFrames) sSliding = false;
        else f = 1.0f - (float)n / kSlideFrames;
    }
    Port_PictureSideScope portSide(Port_PictureEdgeSide(-1));   // (at the window's left edge when wide)
    if (sSliding && sLastHead != 0xFF && standing[sLastHead]) {
        float x, size;
        Slot(f - 1.0f, &x, &size);
        g = DrawOne(g, sLastHead, x, size, (u8)(255.0f * f));
    }
    std::string logLine;
    for (size_t i = 0; i < row.size(); i++) {
        float x, size;
        Slot((float)i + f, &x, &size);
        // (sliding, the last one comes in from past the row's end, fading in)
        g = DrawOne(g, row[i], x, size, i + 1 == row.size() ? (u8)(255.0f * (1.0f - f)) : 255);
        CombatEntity* e = gCombatP->combatEnts[row[i]];
        logLine += logLine.empty() ? "" : ", ";
        logLine += e->charSheetP->name;
    }
    if (!sSliding) sLastHead = row[0];
    static std::string lastLog;   // (the log: once per change of the coming turns)
    if (logLine != lastLog) {
        lastLog = logLine;
        Port_Log("turn order: %s (the round's %d turns, %d standing, %d fit)", logLine.c_str(), roundTurns, fighters, fits);
    }
    return g;
}
