// PORT (U45, Q48): the mouse in menus (port/mouse_menu.h).
#include "port/mouse_menu.h"
#include "port/pad.h"
#include "port/picture.h"
#include "port/port_log.h"
#include "port/boot.h"
#include "port/script.h"
#include "globals.h"
#include "audio/SFX.h"
#include "dialogue/dialoug.h"
#include "ui/widgets/WidgetScrollMenu.h"
#include "ui/widgets/optionsMenu.h"
#include "ui/widgets/PauseWidget.h"
#include "ui/widgets/DollMenu.h"
#include "ui/widgets/WidgetBarter.h"
#include "ui/widgets/WidgetTrainShop.h"
#include "ui/widgets/Calendar.h"
#include "ui/widgets/InputMenu.h"   // (B95)
#include "ui/font.h"                 // (U64) BACK
#include "borg/borg8.h"              // (U64) its plate
#include "port/shadow_plate.h"       // (U69)
#include "port/enhance.h"            // the haggle's note
#include "game/title/titleScreen.h"  // (U64) the title's first menus: no BACK
#include <cstdlib>
#include <deque>
#include <mutex>
#include <vector>

namespace {

struct Target {
    u8 kind;
    BaseWidget* widget;
    int index;
    float x0, y0, x1, y1;
    int modalGroup;   // 0: none; else the modal widget's number this frame; -1: with every group (U64's BACK)
};

std::mutex sLock;   // (the pointer is set by the program's loop, the press read by the controller's)
float sX = -1000.0f, sY = -1000.0f;
float sWheel = 0.0f;
u32 sLeftPresses = 0;
std::deque<u16> sQueue;
bool sReleaseNext = false;
bool sShown = false;
bool sHeldReal = false, sHeldScript = false;   // (U46a)
bool sPlaced = false;   // (B133) the program put the pointer where it is: not a move of the player's
float sHomeX = SCREEN_WIDTH / 2.0f, sHomeY = SCREEN_HEIGHT / 2.0f;   // (B133) where it is put when it comes back
bool sBattlePick = false;   // (2026-12-22) a click picked from a battle's held menu (Port_MouseBattleMenuPick)

// (U46c) a portrait clicked: the member switches left to make, one C press at a time (each slides the portraits)
u16 sMemberButton = 0;
int sMemberSteps = 0;
// (U46c) a picture lit under the pointer (the party page's arrows and list title): its own colour, given back after
BaseWidget* sTinted = nullptr;
Color32 sTintedColor;
const u8* sTintedTint = nullptr;   // (B131) the gold (or BACK's yellow) it was given
// (B131) a lit picture that stopped being a target while lit (a click on the list's title queues Left: the page changes
// a frame later, with the old title still gold): its own colour, given back when it's a target again and still that
// gold (a picture the game has coloured since, or a new one where it was, is left alone)
struct Stale {
    BaseWidget* widget;
    Color32 color;
    const u8* tint;
};
std::vector<Stale> sStale;
void StaleAdd() {
    if (!sTinted) return;
    if (sStale.size() >= 8) sStale.erase(sStale.begin());
    sStale.push_back({sTinted, sTintedColor, sTintedTint});
}

// the game's frame only (drawing and Port_MouseFrameDone)
std::vector<Target> sBuilding;
int sModalDepth = 0, sModalCount = 0, sModalCurrent = 0;
float sLastX = -1000.0f, sLastY = -1000.0f;
// (U46a) a slider dragged: the page and its line, while the button stays down after a press on its bar
BaseWidget* sDragWidget = nullptr;
int sDragLine = -1;
// (2026-12-22) a battle's held menu: its list last frame (only compared), the entry highlighted then, and whether the
// keys or the wheel moved the highlight last (then where the pointer was: a click's small shake doesn't take it back)
BaseWidget* sBattleList = nullptr;
int sBattleEntry = -1;
bool sBattleKeys = false;
float sBattleX = 0.0f, sBattleY = 0.0f;
u32 sLeftDone = 0;
bool sEnabled = true;   // MOUSE IN MENUS (U85: only whether the pointer stays while a pad is in use; port/main.cpp)
int sTargetsOff = 0;   // (U60) a pause page off screen is being drawn
bool sScriptUsed = false;   // (a script's run: off until its first `mouse` line, so the other scripts and their sounds are as before)
void (*sSaver)(bool) = nullptr;

const u16 kA = 0x8000, kDUp = 0x0800, kDDown = 0x0400, kDLeft = 0x0200, kDRight = 0x0100, kCLeft = 0x0002, kCRight = 0x0001,
          kL = 0x0020, kR = 0x0010, kCUp = 0x0008, kB = 0x4000;
const u8 kTint[4] = {255, 225, 150, 255};   // (the title's gold: a lit arrow, as U45c's)
const u8 kTintBack[4] = {255, 220, 60, 255};   // (U63: a BACK line under the pointer: yellow)

// (U46b) The party menu (the pause menu's party page, a shop, a trainer), when it is open
WidgetDollMenu* DollMenu() {
    if (!gGlobals.pause.BigAssMenu || !gGlobals.pause.BigAssMenu->substruct) return nullptr;
    return PauseSub->dollmenu;
}
// What a fast list is to the party menu: the one the buttons move (and what follows its highlight), or the one beside it
enum class FastRole { Plain, Other };
FastRole RoleOf(BaseWidget* list) {
    WidgetDollMenu* doll = DollMenu();
    if (!doll) return FastRole::Plain;
    if (WidgetBarter* barter = doll->barter_widget) {   // a shop or a chest: the list not chosen is the other side
        if (barter->description && list != barter->description->scrollMenu &&
            ((barter->itemWidget && list == barter->itemWidget->scrollMenu) ||
             (barter->partyList && list == barter->partyList->scrollMenu)))
            return FastRole::Other;
    }
    if (doll->spells_widget && doll->lists && doll->lists->menus[doll->lists->menuIndex] &&
        list == doll->lists->menus[doll->lists->menuIndex]->scrollMenu)
        return FastRole::Other;   // at a trainer the member's own list only follows the lesson
    return FastRole::Plain;
}
// The highlight moved without the buttons: what Up / Down do besides (the shop's value line, a lesson's costs and
// the member's matching entry, the experience lines after a battle)
void AfterHighlight(BaseWidget* list) {
    WidgetDollMenu* doll = DollMenu();
    if (!doll) return;
    if (doll->barter_widget && doll->barter_widget->description && list == doll->barter_widget->description->scrollMenu)
        doll->barter_widget->UpdateGoldText();
    if (WidgetMenuSpells* trainer = doll->spells_widget) {
        WidgetTrainShop* lesson = trainer->SpellSkills[trainer->selected];
        if (lesson && list == lesson->scrollMenu) {
            trainer->SetHighlight();
            trainer->GetPrices();
        }
    }
    if (doll->lists && doll->lists->menus[doll->lists->menuIndex] &&
        list == doll->lists->menus[doll->lists->menuIndex]->scrollMenu)
        doll->lists->ShowEXPCosts();
}
// (U46c) The inventory list's entry for doll slot `slot` (the chosen member's item there; the n-th of a ring or a scroll
// worn twice), -1 for none or when the inventory isn't the list shown
int DollSlotEntry(WidgetDollMenu* doll, int slot) {
    if (!doll || !doll->itemslots_widget || !doll->lists || !doll->lists->invMenu ||
        doll->lists->menus[doll->lists->menuIndex] != doll->lists->invMenu)
        return -1;
    ItemID* ids = doll->itemslots_widget->icon_item_ids;
    ItemID id = ids[slot];
    if (!id) return -1;
    int nth = 0;
    for (int s = 0; s < slot; s++)
        if (ids[s] == id) nth++;
    WSMSub* sub = (WSMSub*)doll->lists->invMenu->scrollMenu->substruct;
    for (int i = 0; sub && i < sub->numChoices; i++) {
        BaseWidget* entry = sub->items[i];
        if (!entry) continue;
        BaseWidget* owner = entry->AFunc();   // (the carrier's portrait; NULL in the party's inventory)
        ItemInstance* item = (ItemInstance*)entry->ZFunc();
        if (owner && owner->varU16 == gPartyPicker && item && item->id == id && nth-- == 0) return i;
    }
    return -1;
}

// Highlight entry `index` of a fast list as Up / Down would (the entries placed again, scrolled into view)
void FastHighlight(BaseWidget* list, int index) {
    WSMSub* sub = (WSMSub*)list->substruct;
    if (!sub || index < 0 || index >= sub->numChoices || sub->highlight == (u16)index) return;
    sub->highlight = (u16)index;
    ((WidgetFastScrollMenu*)list)->Update();
    AfterHighlight(list);
}

int Pick(const std::vector<Target>& t, float x, float y) {
    int top = 0;
    for (const Target& e : t)
        if (e.modalGroup > top) top = e.modalGroup;
    for (int i = (int)t.size() - 1; i >= 0; i--) {
        const Target& e = t[i];
        if (top && e.modalGroup != top && e.modalGroup != -1) continue;
        if (x >= e.x0 && x < e.x1 && y >= e.y0 && y < e.y1) return i;
    }
    return -1;
}
bool AnyTarget(const std::vector<Target>& t) {   // (U64: BACK alone doesn't put the pointer up)
    for (const Target& e : t)
        if (e.modalGroup != -1) return true;
    return false;
}

// (2026-12-22) A battle's held menu is open: the spells and skills (C-down held), the potions and item spells (C-up)
bool BattleMenuOpen() {
    return gGlobals.gameStateA == GameStateA_Combat &&
           (gGlobals.combatBytes[0] == CombatState_22 || gGlobals.combatBytes[0] == CombatState_23);
}

// Highlight the target's entry; the button a click then presses
u16 Apply(const Target& e, bool click, float px = 0.0f, float py = 0.0f) {
    switch (e.kind) {
        case PORT_MOUSE_LIST:
        case PORT_MOUSE_COMBAT_LIST: {
            WSMSub* sub = (WSMSub*)e.widget->substruct;
            if (sub && e.index < sub->numChoices) sub->highlight = (u16)e.index;
            return kA;
        }
        case PORT_MOUSE_OPTION_LINE: {
            WidgetOptionsConfig* page = (WidgetOptionsConfig*)e.widget;
            page->PortMouseSelect((u8)e.index);
            return click ? page->PortMouseButton((u8)e.index) : 0;
        }
        case PORT_MOUSE_OPTION_ARROW:
            return e.index < 0 ? kCLeft : kCRight;
        case PORT_MOUSE_OPTION_ALL:   // (Q65) only a click
            return click ? kCUp : 0;
        case PORT_MOUSE_BACK:         // (U62) only a click
            return click ? kB : 0;
        case PORT_MOUSE_BUTTON:       // (U65) only a click
            return click ? (u16)e.index : 0;
        case PORT_MOUSE_NAME_KEY:     // (B95) the name entry: the key pointed at, a click types it
            ((InputMenu*)e.widget)->PortMouseKey((u16)e.index);
            return click ? kA : 0;
        case PORT_MOUSE_FAST_LIST:   // (U46b)
            FastHighlight(e.widget, e.index);
            return kA;
        case PORT_MOUSE_FAST_OTHER: {   // (U46b) only a click: go to that list, on that entry
            if (!click) return 0;
            WidgetDollMenu* doll = DollMenu();
            if (doll && doll->barter_widget) {   // a shop's other side: its entry highlighted, then Left / Right
                WidgetBarter* barter = doll->barter_widget;
                WSMSub* sub = (WSMSub*)e.widget->substruct;
                if (sub && e.index < sub->numChoices) {
                    sub->highlight = (u16)e.index;
                    ((WidgetFastScrollMenu*)e.widget)->Update();
                }
                return barter->itemWidget && e.widget == barter->itemWidget->scrollMenu ? kDLeft : kDRight;
            }
            if (doll && doll->spells_widget) {   // a trainer: the lesson for the member's entry clicked, if taught here
                WSMSub* own = (WSMSub*)e.widget->substruct;
                WidgetMenuSpells* trainer = doll->spells_widget;
                WidgetTrainShop* lessons = trainer->SpellSkills[trainer->selected];
                if (!own || e.index >= own->numChoices || !own->items[e.index] || !lessons) return 0;
                u16 id = own->items[e.index]->varU16;
                WSMSub* sub = (WSMSub*)lessons->scrollMenu->substruct;
                for (int i = 0; sub && i < sub->numChoices; i++)
                    if (sub->items[i] && sub->items[i]->varU16 == id) {
                        FastHighlight(lessons->scrollMenu, i);
                        Port_Log("mouse: the lesson for the member's entry %d (%u)", e.index, id);
                        return 0;
                    }
                Port_Log("mouse: the member's entry %d (%u) isn't taught here", e.index, id);
            }
            return 0;
        }
        case PORT_MOUSE_PARTY: {   // (U46c)
            WidgetDollMenu* doll = DollMenu();
            if (!doll) return 0;
            if (e.index < 4) {   // a portrait: only a click, the member's own (the portraits slide round to it)
                if (!click || !doll->portraits || sMemberSteps) return 0;
                // (Jeremy, 2026-12-14: stepping C-left / C-right slid through the members between: straight there)
                if (e.index == gPartyPicker) return 0;
                Port_Log("mouse: portrait of member %d: straight to it", e.index);
                doll->PortSelectMember((u8)e.index);
                return 0;
            }
            if (e.index >= 100 && e.index < 100 + 15) {   // a doll slot: its item in the inventory list, a click as A
                int entry = DollSlotEntry(doll, e.index - 100);
                if (entry < 0) return 0;
                FastHighlight(doll->lists->invMenu->scrollMenu, entry);
                return kA;
            }
            if (e.index >= 400 && e.index < 405) {   // (U98d) a section tab: that section
                if (click && doll->lists && doll->lists->menus[doll->lists->menuIndex]) {
                    doll->lists->menus[doll->lists->menuIndex]->PortSetSection((u8)(e.index - 400));
                    Port_Log("mouse: list section %d", e.index - 400);
                }
                return 0;
            }
            if (e.index >= 410 && e.index < 415) {   // (U100) a shop's section tab
                if (click && doll->barter_widget) {
                    doll->barter_widget->itemWidget->PortSetSection((u8)(e.index - 410));
                    doll->barter_widget->PortSectionShown();
                    Port_Log("mouse: shop section %d", e.index - 410);
                }
                return 0;
            }
            if (e.index >= 420 && e.index < 426) {   // (U101) a shop's party list's tab
                if (click && doll->barter_widget) {
                    WidgetInvShop* own = doll->barter_widget->partyList;
                    own->PortSetSection((u8)(e.index - 420));
                    own->Tick();
                    own->scrollMenu->Update();
                    doll->barter_widget->UpdateGoldText();
                    Port_Log("mouse: the party list's tab %d", e.index - 420);
                }
                return 0;
            }
            if (e.index == 200) return click ? kDRight : 0;   // the list's title: the next list (as Right: Jeremy, 2026-12-12)
            if (e.index == 300) return click ? kL : 0;       // the page arrows: the pages left and right (L, R)
            if (e.index == 301) return click ? kR : 0;
            return 0;
        }
        case PORT_MOUSE_CALENDAR:   // (U46d) the choice, then a click is A on it
            Port_CalendarMouseSelect((WidgetCalendar*)e.widget, e.index);
            return click ? kA : 0;
        case PORT_MOUSE_PAGE_ARROW:   // (U46d)
            return click ? (e.index < 0 ? kL : kR) : 0;
        case PORT_MOUSE_BATTLE_FIGHTER:   // (U46e)
        case PORT_MOUSE_BATTLE_GROUND:
            return Port_MouseBattleApply(e.kind, e.index, px, py, click);
        case PORT_MOUSE_OPTION_SLIDER:   // (U46a: set by the drag, Port_MouseFrameDone; pointing at it chooses its line)
            ((WidgetOptionsConfig*)e.widget)->PortMouseSelect((u8)e.index);
            return 0;
    }
    return 0;
}

}  // namespace

void Port_MouseScriptUse() { sScriptUsed = true; }

void Port_MouseTarget(u8 kind, BaseWidget* widget, int index, float x0, float y0, float x1, float y1) {
    if (sTargetsOff || x1 <= x0 || y1 <= y0) return;
    float shift = Port_PictureSideShift();
    // (U46b) nothing off the window: the pause menu draws its other pages beside the shown one, off screen (their
    // lists counted, the pointer stayed up in a shop whose own lists weren't targets)
    float extra = Port_PictureWideExtra();
    if (x1 + shift <= -extra || x0 + shift >= SCREEN_WIDTH + extra || y1 <= 0 || y0 >= SCREEN_HEIGHT) return;
    sBuilding.push_back({kind, widget, index, x0 + shift, y0, x1 + shift, y1, sModalDepth > 0 ? sModalCurrent : 0});
}

void Port_MouseTargetList(BaseWidget* w, bool combat) {
    if (!w || !w->substruct) return;
    WSMSub* sub = (WSMSub*)w->substruct;
    if (!sub->items || sub->numChoices == 0) return;
    // (a list whose highlight doesn't pulse isn't the one the buttons move: a shop's other side, an empty trainer)
    if (!combat && sub->reds[0] == sub->reds[1] && sub->greens[0] == sub->greens[1] && sub->blues[0] == sub->blues[1] &&
        sub->alphas[0] == sub->alphas[1])
        return;
    // (2026-12-22) a battle's list: every row as wide as the widest, so moving straight down never misses a short one
    float widest = 0.0f;
    for (int i = 0; combat && i < sub->numChoices; i++)
        if (BaseWidget* e = sub->items[i])
            if (e->posX + e->GetWidth() > widest) widest = e->posX + e->GetWidth();
    for (int i = 0; i < sub->numChoices; i++) {
        BaseWidget* e = sub->items[i];
        if (!e) continue;
        float x0 = e->posX, y0 = e->posY, x1 = combat ? widest : e->posX + e->GetWidth(), y1 = e->posY + e->GetHeight();
        // within the list's own bounds (the entries scrolled out of view aren't drawn)
        if (y0 < w->boundY0) y0 = w->boundY0;
        if (y1 > w->boundY1) y1 = w->boundY1;
        if (x0 < w->boundX0) x0 = w->boundX0;
        if (x1 > w->boundX1) x1 = w->boundX1;
        Port_MouseTarget(combat ? PORT_MOUSE_COMBAT_LIST : PORT_MOUSE_LIST, w, i, x0, y0, x1, y1);
    }
}

void Port_MouseTargetFastList(BaseWidget* w) {   // (U46b)
    if (!w || !w->substruct) return;
    WSMSub* sub = (WSMSub*)w->substruct;
    if (!sub->items || sub->numChoices == 0) return;
    FastRole role = RoleOf(w);
    bool pulses = !(sub->reds[0] == sub->reds[1] && sub->greens[0] == sub->greens[1] && sub->blues[0] == sub->blues[1] &&
                    sub->alphas[0] == sub->alphas[1]);
    if (role == FastRole::Plain && !pulses) return;   // (a list nothing moves: not a target)
    for (int i = 0; i < sub->numChoices; i++) {
        BaseWidget* e = sub->items[i];
        if (!e) continue;
        float x0 = e->posX, y0 = e->posY, x1 = e->posX + e->GetWidth(), y1 = e->posY + e->GetHeight();
        if (y0 < w->boundY0) y0 = w->boundY0;
        if (y1 > w->boundY1) y1 = w->boundY1;
        if (x0 < w->boundX0) x0 = w->boundX0;
        if (x1 > w->boundX1) x1 = w->boundX1;
        Port_MouseTarget(role == FastRole::Other ? PORT_MOUSE_FAST_OTHER : PORT_MOUSE_FAST_LIST, w, i, x0, y0, x1, y1);
    }
}

void Port_MouseTargetDollMenu(WidgetDollMenu* doll) {   // (U46c)
    if (!doll) return;
    if (DollMenuPortraits* p = doll->portraits)
        for (int i = 0; i < p->partySize && i < 4; i++)
            if (BaseWidget* w = p->portraits[i])
                Port_MouseTarget(PORT_MOUSE_PARTY, w, i, w->posX, w->posY, w->posX + w->GetWidth(), w->posY + w->GetHeight());
    if (DollEquipmentMenu* d = doll->itemslots_widget)
        for (int s = 0; s < 15; s++)
            if (BaseWidget* w = d->icons[s])
                Port_MouseTarget(PORT_MOUSE_PARTY, w, 100 + s, w->posX, w->posY, w->posX + 16, w->posY + 16);
    // (U98d, U102) INVENTORY SECTIONS' tabs over the shown list's title (the inventory, the skills): that section
    if (doll->lists && !doll->barter_widget)
        if (WidgetTrainShop* shown = doll->lists->menus[doll->lists->menuIndex])
            for (int s = 0; s < shown->portTabsCount; s++)
                if (BaseWidget* t = shown->portTabs[s])
                    Port_MouseTarget(PORT_MOUSE_PARTY, t, 400 + s, t->posX - 2, t->posY - 1, t->posX + 2 +
                                     shown->portTabsScale * t->GetWidth(), t->posY + 9);
    // (U100) a shop's section tabs: that section of its list
    if (doll->barter_widget && doll->barter_widget->itemWidget && doll->barter_widget->itemWidget->portTabs[0]) {
        WidgetInvShop* shop = doll->barter_widget->itemWidget;
        for (int s = 0; s < shop->portTabsCount; s++)
            if (BaseWidget* t = shop->portTabs[s])
                Port_MouseTarget(PORT_MOUSE_PARTY, t, 410 + s, t->posX - 2, t->posY - 1,
                                 t->posX + 2 + shop->portTabsScale * t->GetWidth(), t->posY + 9);
    }
    // (U101) a shop's party list's tabs (by owner)
    if (doll->barter_widget && doll->barter_widget->partyList && doll->barter_widget->partyList->portTabs[0]) {
        WidgetInvShop* own = doll->barter_widget->partyList;
        for (int s = 0; s < own->portTabsCount; s++)
            if (BaseWidget* t = own->portTabs[s])
                Port_MouseTarget(PORT_MOUSE_PARTY, t, 420 + s, t->posX - 2, t->posY - 1,
                                 t->posX + 2 + own->portTabsScale * t->GetWidth(), t->posY + 9);
    }
    // the shown list's title: the next list (not in a shop, where Left and Right pick the side)
    if (!doll->barter_widget && doll->lists && doll->lists->menuCount > 1)
        if (WidgetTrainShop* list = doll->lists->menus[doll->lists->menuIndex])
            if (BaseWidget* t = list->TitleWidget)
                Port_MouseTarget(PORT_MOUSE_PARTY, t, 200, t->posX, t->posY, t->posX + t->GetWidth(), t->posY + t->GetHeight());
    if (BaseWidget* a = doll->portPageArrows) {   // one picture: both arrows (the left one only in a battle)
        float x0 = a->posX, x1 = a->posX + a->GetWidth(), y0 = a->posY - 3, y1 = a->posY + a->GetHeight() + 3;
        if (BaseWidget* r = doll->portPageArrowR) {   // (2026-12-15) two pictures: each its own target, lit alone
            Port_MouseTarget(PORT_MOUSE_PARTY, a, 300, x0 - 3, y0, x1, y1);
            Port_MouseTarget(PORT_MOUSE_PARTY, r, 301, r->posX, y0, r->posX + r->GetWidth() + 3, y1);
        } else if (doll->portPageArrowsBoth) {
            float mid = (x0 + x1) / 2;
            Port_MouseTarget(PORT_MOUSE_PARTY, a, 300, x0 - 3, y0, mid, y1);
            Port_MouseTarget(PORT_MOUSE_PARTY, a, 301, mid, y0, x1 + 3, y1);
        } else
            Port_MouseTarget(PORT_MOUSE_PARTY, a, 300, x0 - 3, y0, x1 + 3, y1);
    }
}

bool Port_MouseIsLit(BaseWidget* picture) { return picture && picture == sTinted; }

void Port_MouseTargetsOff(bool off) { sTargetsOff += off ? 1 : -1; }

bool sBackShown = false, sBackHover = false;   // (U64)
bool sBackDrawn = false;   // (U65) drawn this frame (the widget handler may draw more than once)

// (U64) Where B does nothing: the title's press-Start and first menus, a conversation's answers
static bool BackUseless() {
    if (gGlobals.gameStateA == GameStateA_Initalize && gGlobals.title.titleScreen && gGlobals.title.titleScreen->substruct) {
        int state = ((IntroMenuSub*)gGlobals.title.titleScreen->substruct)->menuState;
        if (state == IntroM_StartGameMenu || state == IntroM_processIntoMenu) return true;
    }
    // (Jeremy's report 2026-12-14-181420: a shopkeeper's "buy or train?" answers showed BACK, which did nothing: a
    // conversation on the map runs in game state 1, not GameStateA_Dialog; B never leaves one, in either)
    // (not a shop or trainer the talk opened: game state 7 and others keep BACK)
    if (BattleMenuOpen()) return true;   // (2026-12-22: a battle's held menu closes by letting its button go)
    return isDialougeMode() && (gGlobals.gameStateA == GameStateA_Dialog || gGlobals.gameStateA == GameStateA_1);
}

Gfx* Port_MouseBackDraw(Gfx* g) {
    if (sBackDrawn) return g;
    sBackDrawn = true;
    g = Port_HaggleNoteDraw(g);   // (Jeremy, 2026-12-14: once a frame, over the shop)
    bool show = sShown && !BackUseless() && font_pointer;
    if (show != sBackShown)
        Port_Log("mouse: BACK %s (pointer %d, game state %d, title %d)", show ? "shown" : "hidden", (int)sShown,
                 (int)gGlobals.gameStateA, gGlobals.title.titleScreen && gGlobals.title.titleScreen->substruct ?
                 (int)((IntroMenuSub*)gGlobals.title.titleScreen->substruct)->menuState : -1);
    sBackShown = show;
    if (!show) {
        sBackHover = false;
        return g;
    }
    // at the left edge, keeping the game's margin (the autosave note's way, O3b), under everything else's last row
    Port_PictureSideScope side(Port_PictureEdgeSide(-1));
    const char* text = "BACK";
    const float scale = 0.8f;
    int w = Font::GetWidthScaled(font_pointer, text, scale);
    int x0 = 12, y0 = 220, x1 = x0 + w + 10, y1 = y0 + 14;
    g = Port_ShadowPlate(g, x0, y0, x1, y1, 220);   // (U69: the game's ragged shadow picture, not a plain box)
    font_pointer->col.R = sBackHover ? 255 : 240;
    font_pointer->col.G = sBackHover ? 220 : 240;
    font_pointer->col.B = sBackHover ? 60 : 240;
    font_pointer->col.A = 255;
    // (U69b, Jeremy: "the BACK isn't centered": the capitals' middle on the box's, 4 down; was 2)
    Font::PrintMain(font_pointer, &g, (char*)text, x0 + 5, y0 + 4, 0, 320, 0, 0, 320, 240, scale, scale);
    if (!sTargetsOff)
        sBuilding.push_back({PORT_MOUSE_BACK, nullptr, 1, x0 - 2 + Port_PictureSideShift(), (float)y0 - 2,
                             x1 + 2 + Port_PictureSideShift(), (float)y1 + 2, -1});
    return g;
}

bool Port_MouseBackShown() { return sBackShown; }

void Port_MousePressButton(u16 button) {   // (U63)
    std::lock_guard<std::mutex> g(sLock);
    sQueue.push_back(button);
}

void Port_MouseModalBegin() {
    if (sModalDepth++ == 0) sModalCurrent = ++sModalCount;
}
void Port_MouseModalEnd() {
    if (sModalDepth > 0) sModalDepth--;
}

void Port_MouseFrameDone() {
    if (!sBackDrawn && sBackShown) {   // (U65) no menu drawn this frame: BACK isn't up
        sBackShown = false;
        sBackHover = false;
        Port_Log("mouse: BACK hidden (no menu drawn)");
    }
    sBackDrawn = false;
    // (U46e) a battle's fighters (or its ground) while a target is chosen (no battle menu is up then)
    if (gGlobals.gameStateA == GameStateA_Combat) Port_MouseBattleTargets();
    std::vector<Target> targets;
    targets.swap(sBuilding);
    sModalDepth = 0;
    sModalCount = 0;
    float x, y, wheel;
    u32 presses;
    bool held, placed;
    {
        std::lock_guard<std::mutex> g(sLock);
        x = sX;
        y = sY;
        placed = sPlaced;
        sPlaced = false;
        wheel = sWheel;
        sWheel = 0.0f;
        presses = sLeftPresses;
        held = sHeldReal || sHeldScript;
    }
    bool enabled = sScriptUsed || !Port_ScriptActive();
    bool shown = enabled && AnyTarget(targets) && !Port_PadFreeWalking();
    // (2026-12-22) an area spell's marker, moved with the stick or the keys last
    bool keysAim = gGlobals.gameStateA == GameStateA_Combat && Port_MouseBattleKeysAim(x, y, placed);
    // AMANN_MOUSE_LOG=1: the targets, each time their number changes (to find a script's coordinates)
    // (=2: also every two seconds, for menus that slide into place)
    static const char* kLogEnv = getenv("AMANN_MOUSE_LOG");
    static const bool kLog = kLogEnv != nullptr, kLogOften = kLogEnv && kLogEnv[0] == '2';
    static size_t lastCount = 0;
    static u32 logFrames = 0;
    if (kLog && (targets.size() != lastCount || (kLogOften && ++logFrames % 120 == 0))) {
        lastCount = targets.size();
        for (const Target& e : targets)
            Port_Log("mouse: target kind %d entry %d modal %d (%.0f, %.0f)-(%.0f, %.0f)", e.kind, e.index, e.modalGroup,
                     e.x0, e.y0, e.x1, e.y1);
    }
    if (shown != sShown) {
        Port_Log("mouse: the pointer %s (%d targets)", shown ? "shown" : "hidden", (int)targets.size());
        // a conversation's answers: a chirp with the pointer, so the choice is cued
        if (shown && isDialougeMode()) PlayAudioSound(&gGlobals.SFXStruct, BORG12_CursorChirp, 0, 1.0, 30, 0);
    }
    if (placed) sLastX = x, sLastY = y;   // (B133: what the pointer was put on isn't pointed at until it moves)
    float homeX = SCREEN_WIDTH / 2.0f, homeY = SCREEN_HEIGHT / 2.0f;
    bool battlePick = false;
    std::vector<u16> queue;
    if (shown) {
        int hit = Pick(targets, x, y);
        sBackHover = hit >= 0 && targets[hit].kind == PORT_MOUSE_BACK && !targets[hit].widget;   // (U64) yellow
        // (U45c) the options page's arrows light up while the pointer is on one, moved or not
        for (const Target& e : targets)
            if (e.kind == PORT_MOUSE_OPTION_ARROW) {
                s8 side = hit >= 0 && targets[hit].kind == PORT_MOUSE_OPTION_ARROW && targets[hit].widget == e.widget
                              ? (s8)targets[hit].index : 0;
                WidgetOptionsConfig* page = (WidgetOptionsConfig*)e.widget;
                if (page->portArrowHover != side) page->PortMouseArrowHover(side);
            }
        for (const Target& e : targets)   // (Q65) the ALL line too
            if (e.kind == PORT_MOUSE_OPTION_ALL) {
                bool lit = hit >= 0 && targets[hit].kind == PORT_MOUSE_OPTION_ALL && targets[hit].widget == e.widget;
                WidgetOptionsConfig* page = (WidgetOptionsConfig*)e.widget;
                if ((bool)page->portAllHover != lit) page->PortMouseAllHover(lit);
            }
        // (U46c) the party page's page arrows and list title light up under the pointer (their own colour back after;
        // only while the picture is still a target, so never on a freed one)
        // (B131) a picture left gold, a target again: its own colour back first
        for (size_t i = 0; i < sStale.size();) {
            bool back = false;
            for (const Target& e : targets)
                if (e.widget == sStale[i].widget) back = true;
            if (!back) {
                i++;
                continue;
            }
            BaseWidget* w = sStale[i].widget;
            const u8* t = sStale[i].tint;
            if (w != sTinted && t && w->col.R == t[0] && w->col.G == t[1] && w->col.B == t[2])
                w->SetColor(sStale[i].color.R, sStale[i].color.G, sStale[i].color.B, sStale[i].color.A);
            sStale.erase(sStale.begin() + i);
        }
        BaseWidget* lit = hit >= 0 && ((targets[hit].kind == PORT_MOUSE_PARTY && targets[hit].index >= 200) ||
                                       targets[hit].kind == PORT_MOUSE_PAGE_ARROW || targets[hit].kind == PORT_MOUSE_BACK)
                              ? targets[hit].widget : nullptr;
        if (lit != sTinted) {
            if (sTinted) {
                bool target = false;
                for (const Target& e : targets)
                    if (e.widget == sTinted) {
                        sTinted->SetColor(sTintedColor.R, sTintedColor.G, sTintedColor.B, sTintedColor.A);
                        target = true;
                        break;
                    }
                if (!target) StaleAdd();   // (B131)
            }
            sTinted = lit;
            if (lit) {
                sTintedColor = lit->col;
                const u8* tint = targets[hit].kind == PORT_MOUSE_BACK ? kTintBack : kTint;
                sTintedTint = tint;
                lit->SetColor(tint[0], tint[1], tint[2], lit->col.A);
            }
        }
        float dx = x - sLastX, dy = y - sLastY;
        bool moved = dx >= 0.5f || dx <= -0.5f || dy >= 0.5f || dy <= -0.5f;
        // (2026-12-22, Jeremy: letting the button go picks the spell highlighted "and we can leave that but I'd like the
        // left click to select it immedately as well") In a battle's held menu a left click picks at once what letting
        // go would: the entry the pointer is on; or, when the keys or the wheel moved the highlight since the pointer
        // moved, the one they left it on, wherever the pointer rests.
        BaseWidget* battle = nullptr;
        if (BattleMenuOpen())
            for (const Target& e : targets)
                if (e.kind == PORT_MOUSE_COMBAT_LIST) battle = e.widget;
        if (battle) {
            int entry = ((WSMSub*)battle->substruct)->highlight;
            if (battle != sBattleList) sBattleKeys = false;   // (just opened)
            else if (entry != sBattleEntry) {
                sBattleKeys = true;
                sBattleX = x;
                sBattleY = y;
            }
            if (sBattleKeys && x - sBattleX < 4.0f && sBattleX - x < 4.0f && y - sBattleY < 4.0f && sBattleY - y < 4.0f)
                moved = false;
        }
        if (keysAim) moved = false;
        if (hit >= 0 && moved) {
            Apply(targets[hit], false, x, y);
            if (targets[hit].kind == PORT_MOUSE_COMBAT_LIST) sBattleKeys = false;
        }
        // (U46a) a slider: a press on its bar starts a drag; while the button is down the volume follows the pointer
        // (on or off the bar), the line found again each frame (the page may have closed)
        if (sDragWidget) {
            const Target* bar = nullptr;
            for (const Target& e : targets)
                if (e.kind == PORT_MOUSE_OPTION_SLIDER && e.widget == sDragWidget && e.index == sDragLine) bar = &e;
            if (!bar || !held) {
                if (bar) Port_Log("mouse: slider %d let go", sDragLine);
                sDragWidget = nullptr;
                sDragLine = -1;
            } else {
                ((WidgetOptionsConfig*)bar->widget)->PortMouseSlider((u8)bar->index, Port_MouseSliderValue(bar->x0, bar->x1 - bar->x0, x));
            }
        }
        for (; sLeftDone != presses; sLeftDone++) {
            if (battle && !(hit >= 0 && targets[hit].kind == PORT_MOUSE_BACK)) {   // (2026-12-22, above)
                if (hit >= 0 && targets[hit].kind == PORT_MOUSE_COMBAT_LIST && !sBattleKeys) Apply(targets[hit], false, x, y);
                battlePick = true;
                Port_PadMouseLeftRest();
                Port_Log("mouse: a click picks entry %d of the battle's menu, at (%.0f, %.0f)",
                         ((WSMSub*)battle->substruct)->highlight, x, y);
                continue;
            }
            if (hit < 0) continue;   // (empty space: nothing)
            if (targets[hit].kind == PORT_MOUSE_OPTION_SLIDER) {
                const Target& e = targets[hit];
                sDragWidget = e.widget;
                sDragLine = e.index;
                WidgetOptionsConfig* page = (WidgetOptionsConfig*)e.widget;
                page->PortMouseSelect((u8)e.index);
                page->PortMouseSlider((u8)e.index, Port_MouseSliderValue(e.x0, e.x1 - e.x0, x));
                Port_Log("mouse: slider %d pressed at (%.0f, %.0f)", e.index, x, y);
                continue;
            }
            // (U65, B99) a lit picture clicked: its own colour back now, before the page or the list moves it away
            // (it stops being a target, and the colour was only given back while it was one)
            if (sTinted && targets[hit].widget == sTinted) {
                sTinted->SetColor(sTintedColor.R, sTintedColor.G, sTintedColor.B, sTintedColor.A);
                sTinted = nullptr;
            }
            u16 button = Apply(targets[hit], true, x, y);
            Port_Log("mouse: click on entry %d (kind %d) at (%.0f, %.0f)", targets[hit].index, targets[hit].kind, x, y);
            if (button) queue.push_back(button);
        }
        // (U46c) a portrait's member: one C press each time the portraits have stopped sliding
        if (sMemberSteps) {
            WidgetDollMenu* doll = DollMenu();
            if (!doll) sMemberSteps = 0;
            else if (!doll->IsAnimated() && queue.empty()) {
                bool idle;
                {
                    std::lock_guard<std::mutex> g(sLock);
                    idle = sQueue.empty() && !sReleaseNext;
                }
                if (idle) {
                    queue.push_back(sMemberButton);
                    sMemberSteps--;
                }
            }
        }
        int steps = (int)wheel;
        if (steps > 5) steps = 5;
        if (steps < -5) steps = -5;
        for (int i = 0; i < std::abs(steps); i++) queue.push_back(steps > 0 ? kDUp : kDDown);
        sBattleList = battle;
        if (battle) {
            sBattleEntry = ((WSMSub*)battle->substruct)->highlight;
            for (const Target& e : targets)
                if (e.widget == battle && e.index == sBattleEntry) {   // (B133: at the end of its words, not over them)
                    float end = e.x0 + ((WSMSub*)battle->substruct)->items[e.index]->GetWidth() + 4.0f;
                    homeX = end < e.x1 - 3.0f ? end : e.x1 - 3.0f;
                    homeY = (e.y0 + e.y1) / 2.0f;
                }
        }
    } else {
        sBattleList = nullptr;
        sLeftDone = presses;   // (the plain click: A while held, Port_PadMouseButtons)
        sDragWidget = nullptr;
        sDragLine = -1;
        sMemberSteps = 0;
        StaleAdd();   // (B131: the party page's pictures outlive a frame without targets)
        sTinted = nullptr;   // (the picture's colour stays lit only if it was lit as the menu closed: its widget is gone)
    }
    sLastX = x;
    sLastY = y;
    std::lock_guard<std::mutex> g(sLock);
    sShown = shown;
    sHomeX = homeX;
    sHomeY = homeY;
    if (battlePick) {
        sBattlePick = true;
        sQueue.clear();   // (the wheel's steps still waiting were the menu's)
        return;
    }
    for (u16 b : queue) sQueue.push_back(b);
}

bool Port_MouseBattleMenuPick() {
    std::lock_guard<std::mutex> g(sLock);
    bool pick = sBattlePick;
    sBattlePick = false;
    return pick;
}
void Port_MouseHome(float* x, float* y) {
    std::lock_guard<std::mutex> g(sLock);
    *x = sHomeX;
    *y = sHomeY;
}
void Port_MousePlaced() {
    std::lock_guard<std::mutex> g(sLock);
    sPlaced = true;
}

void Port_MouseSetPointer(float x, float y) {
    std::lock_guard<std::mutex> g(sLock);
    sX = x;
    sY = y;
}
void Port_MouseAddWheel(float notches) {
    std::lock_guard<std::mutex> g(sLock);
    sWheel += notches;
}
void Port_MouseLeftPress() {
    std::lock_guard<std::mutex> g(sLock);
    sLeftPresses++;
}
void Port_MouseSetLeftHeld(bool held) {
    std::lock_guard<std::mutex> g(sLock);
    sHeldReal = held;
}
void Port_MouseScriptLeftHeld(bool held) {
    std::lock_guard<std::mutex> g(sLock);
    sHeldScript = held;
}
float Port_MouseSliderValue(float x0, float w, float x) {
    if (w <= 0.0f) return 0.0f;
    float v = (x - x0) / w;
    if (v < 0.0f) v = 0.0f;
    if (v > 1.0f) v = 1.0f;
    return (int)(v * 100.0f + 0.5f) / 100.0f;
}
u32 Port_MouseLeftPresses() {
    std::lock_guard<std::mutex> g(sLock);
    return sLeftPresses;
}
void Port_MouseWindowToGame(int wx, int wy, int width, int height, float* gx, float* gy) {
    if (height <= 0) height = SCREEN_HEIGHT;
    float scale = (float)height / SCREEN_HEIGHT;
    float left = (width - SCREEN_WIDTH * scale) / 2.0f;
    *gx = (wx - left) / scale;
    *gy = wy / scale;
}
void Port_MouseGameToWindow(float gx, float gy, int width, int height, int* wx, int* wy) {
    if (height <= 0) height = SCREEN_HEIGHT;
    float scale = (float)height / SCREEN_HEIGHT;
    float left = (width - SCREEN_WIDTH * scale) / 2.0f;
    *wx = (int)(gx * scale + left);
    *wy = (int)(gy * scale);
}

bool Port_MouseMenuShown() {
    std::lock_guard<std::mutex> g(sLock);
    return sShown;
}
u16 Port_MouseMenuButtons() {
    std::lock_guard<std::mutex> g(sLock);
    if (sReleaseNext) {
        sReleaseNext = false;
        return 0;
    }
    if (sQueue.empty()) return 0;
    u16 b = sQueue.front();
    sQueue.pop_front();
    sReleaseNext = true;
    return b;
}

bool Port_MouseMenuEnabled() { return sEnabled; }
void Port_MouseMenuSetEnabled(bool on) { sEnabled = on; }
const char* Port_MouseMenuOptionText() { return sEnabled ? "MOUSE IN MENUS: ON" : "MOUSE IN MENUS: OFF"; }
void Port_MouseMenuOptionFlip() {
    sEnabled = !sEnabled;
    if (sSaver) sSaver(sEnabled);
    Port_Log("options: mouse in menus %s", sEnabled ? "on" : "off");
}
void Port_MouseMenuSetSaver(void (*saver)(bool)) { sSaver = saver; }

int Port_MouseTestPick(const Port_MouseTestTarget* t, int count, float x, float y) {
    std::vector<Target> v;
    for (int i = 0; i < count; i++) v.push_back({0, nullptr, i, t[i].x0, t[i].y0, t[i].x1, t[i].y1, t[i].modalGroup});
    return Pick(v, x, y);
}
