// PORT (U114, Q96): from a shop to the same person's lessons and back. See include/port/shop_switch.h.
#include "port/shop_switch.h"
#include "port/port_log.h"
#include "port/enhance.h"   // (Port_EnhanceIsScripted)
#include "globals.h"
#include "borg/borg13.h"
#include "gameclasses/entity.h"
#include "ui/widgets/WidgetChoiceDia.h"
#include "ui/widgets/PauseWidget.h"
#include "ui/widgets/WidgetClipText.h"
#include "ui/widgets/textPopup.h"
#include "ui/widgets/handler.h"
#include "ui/widgets/Utilities.h"
#include "ui/font.h"
#include <string>

void setGlobalsPointer(BaseWidget* w);   // (PauseMenu.cpp: close the shop's or the trainer's screen)
extern u8 gPauseNextTrekState;

namespace {
ItemID sKeeper = 0;   // who the screen open is for
int sOpen = 0;        // 1 his shop, 2 his lessons
bool sBoth = false;   // his conversation has the other too
int sPending = 0;     // the other chosen: 1 the shop, 2 the lessons (made as the map opens it)
int sCount = 0;
bool sScriptAsks = false;   // (a script: asked only after `shop-switch on`, so its B presses still leave as they did)

BaseWidget* Switch(BaseWidget*, BaseWidget* w) {
    sPending = sOpen == 1 ? 2 : 1;
    Port_Log("shop switch: from the %s to the %s (%04X)", sOpen == 1 ? "shop" : "lessons", sPending == 1 ? "shop" : "lessons",
             (unsigned)sKeeper);
    setGlobalsPointer(w);   // (the screen closes, as B would)
    gPauseNextTrekState = sPending == 2 ? GameStateB_5 : GameStateB_7;   // (and the map opens the other)
    return NULL;
}
BaseWidget* Leave(BaseWidget*, BaseWidget* w) {
    Port_Log("shop switch: left");
    sPending = 0;
    setGlobalsPointer(w);
    return NULL;
}
} // namespace

void Port_ShopSwitchNote(int kind, Borg13Data* dat) {
    sKeeper = gGlobals.playerCharStruct.current_shopkeep;
    sOpen = kind;
    sBoth = false;
    u8 want = kind == 1 ? B13Com_Train : B13Com_Shop;
    if (dat && dat->commands_pointer)
        for (u32 i = 0; i < dat->CmdCount && !sBoth; i++)
            for (int k = 0; k < 4; k++)
                if (dat->commands_pointer[i].ops[k].com == want) sBoth = true;
    Port_Log("shop switch: %s for %04X; the conversation %s", kind == 1 ? "a shop" : "lessons", (unsigned)sKeeper,
             sBoth ? (kind == 1 ? "trains too" : "sells too") : "does only that");
}

bool Port_ShopSwitchAsk() {
    if (Port_EnhanceIsScripted() && !sScriptAsks) return false;
    if (!sBoth || !sKeeper || gGlobals.playerCharStruct.current_shopkeep != sKeeper) return false;
    bool shop = gGlobals.pause.pauseMenuState == PauseMenuState_Barter;
    if (shop != (sOpen == 1)) return false;   // (a treasure, after a battle: not his)
    // (Jeremy, 2026-12-12) some conversations' names are internal labels ("STAI01"): with a digit
    // in it, no name (a table of the shopkeepers' real names is a task for later)
    const char* name = gEntityDB ? gEntityDB->GetEntityName(sKeeper) : NULL;
    bool real = name && *name;
    for (const char* c = name; real && *c; c++)
        if (*c >= '0' && *c <= '9') real = false;
    std::string text = real ? std::string(shop ? "Train with " : "Shop with ") + name + "?"
                            : std::string(shop ? "Train here too?" : "Shop here too?");
    Color32 textColor;
    Color32 backColor;
    Color32_Set(&textColor, COLOR_WHITE);
    Color32_Set(&backColor, COLOR_TAN);   // (the shops' question boxes)
    int widest = Font::GetWidth(gGlobals.scene.font, text.c_str());
    int width = widest + 8 < 150 ? 150 : widest + 8;
    WidgetChoiceDia* box = new WidgetChoiceDia(2, (char*)text.c_str(), width, &textColor, &backColor, 1, 4, 6);   // (B: stay)
    BaseWidget* yes = WClipTXTSafe((char*)(shop ? "Train" : "Shop"));
    yes->AButtonFunc = Switch;
    box->AppendScrollMenu(yes);
    BaseWidget* no = WClipTXTSafe((char*)"Leave");
    no->AButtonFunc = Leave;
    box->AppendScrollMenu(no);
    box->Update();
    if (box->TextWidget) Utilities::MoveWidget(box->TextWidget, (width - widest) / 2, 0);
    Utilities::MoveWidget(box->scrollMenu, (width - Font::GetWidth(gGlobals.scene.font, "Train")) / 2, 0);
    WHANDLE->AddWidget(box);
    Port_Log("shop switch: asking \"%s\"", text.c_str());
    return true;
}

void Port_ShopSwitchTrek() {
    if (!sPending || !sKeeper) return;
    int open = sPending;
    sPending = 0;
    if (open == 2) Port_InitTrainerFor(sKeeper);
    else Port_InitShopFor(sKeeper);
    sOpen = open;   // (sBoth stays: leaving this one asks about the first again)
    sCount++;
    Port_Log("shop switch: the %s opened for %04X", open == 2 ? "lessons" : "shop", (unsigned)sKeeper);
}

int Port_ShopSwitchCount() { return sCount; }
void Port_ShopSwitchScriptAsks(bool on) { sScriptAsks = on; }
