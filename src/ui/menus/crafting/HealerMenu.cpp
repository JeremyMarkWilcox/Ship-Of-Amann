// =============================================================================
// Menus: the healer menu
//
// A party member with the Healer skill can help the others in camp. The menu
// first offers three tasks: Lay On Hands, Heal With Herbs and Restore. Each
// task then lists the party members (portrait, name and HP); picking one does
// the healing and shows a message. Restore asks for the stat to restore.
// Only one healer menu exists at a time (gHealerWidget); the button
// functions below call into it.
//
// Used by: the camp / party menu (MakeHealerMenu).
//
// ROM: 0x40A0-0x5080 (Rev 1)
// BUILD: HealerMenu 40a0   (yaml file name, ROM start: this file is finished and built into the ROM)
//
// All 22 functions match. Its vtable (in .rodata since -fno-weak) points to
// base-class functions in other files; build_rom reads their addresses from the
// ROM's own vtable (scripts/objsyms.py, part 3).
// =============================================================================

#include "globals.h"
#include "ui/menus/crafting/healer.h"
#include "ui/widgets/widgetGroup.h"
#include "ui/widgets/WidgetBorg8.h"
#include "ui/widgets/WidgetText.h"
#include "ui/widgets/handler.h"
#include "gameclasses/party.h"
#include "gameclasses/entity.h"
#include "lib/stringN64.h"
#include "port/battle_info.h"   // PORT (U103): the tasks' Stamina costs

#define TITLE_X 23
#define TITLE_Y 70
#define MENU_CENTER 93

// Open the healer menu for party member `partyInd`.
u8 MakeHealerMenu(u32 partyInd) {
    gHealerWidget = new WidgetMenuHealer(partyInd);
    return WHANDLE->AddWidget(gHealerWidget);
}

// A on "Lay On Hands".
BaseWidget* WidgetMenuHealer_LayOnHands(BaseWidget* w0, BaseWidget* w1) {
    gHealerWidget->LayOnHands();
    return NULL;
}

// A on "Heal With Herbs".
BaseWidget* WidgetMenuHealer_AFuncHerbs(BaseWidget* w0, BaseWidget* w1) {
    gHealerWidget->HealWithHerbs();
    return NULL;
}

// A on "Restore".
BaseWidget* WidgetMenuHealer_Restore(BaseWidget* w0, BaseWidget* w1) {
    gHealerWidget->Restore();
    return NULL;
}

// A on a party member in the Lay On Hands list.
BaseWidget* WidgetMenuHealer_LayOnHands2(BaseWidget* w0, BaseWidget* w1) {
    gHealerWidget->PrintHealing(w1->varU16);
    return NULL;
}

// A on a party member in the Heal With Herbs list.
BaseWidget* WidgetMenuHealer_AFuncHerbs2(BaseWidget* w0, BaseWidget* w1) {
    gHealerWidget->PrintHerbHealing(w1->varU16);
    return NULL;
}

// A on a party member in the Restore list.
BaseWidget* WidgetMenuHealer_Restore2(BaseWidget* w0, BaseWidget* w1) {
    gHealerWidget->PrintRestore(w1->varU16);
    return NULL;
}

// A on a stat in the Restore list.
BaseWidget* WidgetMenuHealer_HealingFunc2(BaseWidget* w0, BaseWidget* w1) {
    gHealerWidget->HealingFunc2(w1->varU16, w1->varU8);
    return NULL;
}

// Build the menu: a title and the three tasks.
WidgetMenuHealer::WidgetMenuHealer(u32 partyInd) : WidgetCrafting(partyInd) {
    textBox = Utilities::AddTextWidget(this, Cstring(HealTaskMain), TITLE_X, TITLE_Y, COLOR_RED1);
    textBox->SetCoords(MENU_CENTER - (textBox->GetWidth() >> 1), textBox->posY);
    s16 top = textBox->GetHeight() + TITLE_Y;
    scrollMenu = Utilities::AddScrollMenu(this, 3, TITLE_X, top, TITLE_X, top, 163, top + 117, COLOR_RED1, 0);
    Utilities::SetScrollMenuColors(scrollMenu, COLOR_BROWN2, COLOR_PORT_SELECT, 20);
    // PORT (U103, U104): STAMINA COSTS SHOWN: each task with what it costs the healer ("Heal With Herbs  4 ST  Herb x5")
    char portText[3][64];
    bool info = Port_StaminaCostsOn() && PARTY->Members[partyIndex];
    if (info) {
        CharSheet* healer = PARTY->Members[partyIndex];
        int herbs = Port_BattleInfoHerbsCarried();
        Port_BattleInfoSkillEntry(Cstring(HealTaskHands), Port_BattleInfoHandsCost(), -1, portText[0], 64);
        Port_BattleInfoSkillEntry(Cstring(HealTaskHerbs), Port_BattleInfoHerbsCost(healer), herbs, portText[1], 64);
        Port_BattleInfoSkillEntry(Cstring(HealTaskRestore), Port_BattleInfoRestoreCost(healer), herbs, portText[2], 64);
    }
    WidgetText* entry = WTextSafe(info ? portText[0] : Cstring(HealTaskHands));
    scrollMenu->Append(entry);
    entry->AButtonFunc = WidgetMenuHealer_LayOnHands;
    entry = WTextSafe(info ? portText[1] : Cstring(HealTaskHerbs));
    scrollMenu->Append(entry);
    entry->AButtonFunc = WidgetMenuHealer_AFuncHerbs;
    entry = WTextSafe(info ? portText[2] : Cstring(HealTaskRestore));
    scrollMenu->Append(entry);
    entry->AButtonFunc = WidgetMenuHealer_Restore;
}

// A: run the highlighted entry (or close if there is no list).
BaseWidget* WidgetMenuHealer::AFunc() {
    if (scrollMenu) {
        BaseWidget* entry = Utilities::GetHighlightedEntry(scrollMenu);
        if (entry) entry->AFunc();
        return NULL;
    }
    SetState(WidgetS_Closing);
    return NULL;
}

// B: close the menu.
BaseWidget* WidgetMenuHealer::BFunc() {
    gHealerWidget = NULL;
    return WidgetCrafting::BFunc();
}

// Show the Lay On Hands list: every living member except the healer.
void WidgetMenuHealer::LayOnHands() {
    ClearText();
    textBox = Utilities::AddTextWidget(this, Cstring(HealTaskHands), TITLE_X, TITLE_Y, COLOR_RED1);
    textBox->SetCoords(MENU_CENTER - (textBox->GetWidth() >> 1), textBox->posY);
    s16 top = textBox->GetHeight() + TITLE_Y;
    scrollMenu = Utilities::AddScrollMenu(this, 4, TITLE_X, top, TITLE_X, top, 163, top + 117, COLOR_RED1, 0);
    Utilities::SetScrollMenuColors(scrollMenu, COLOR_BROWN2, COLOR_PORT_SELECT, 20);
    for (u32 i = 0; i < MAXPARTY; i++) {
        CharSheet* member = PARTY->Members[i];
        if (member && !Entity::isDead(member) && i != partyIndex)
            ShowHealedMember(member, i, WidgetMenuHealer_LayOnHands2);
    }
}

// Show the Heal With Herbs list: every living member.
void WidgetMenuHealer::HealWithHerbs() {
    ClearText();
    textBox = Utilities::AddTextWidget(this, Cstring(HealTaskHerbs), TITLE_X, TITLE_Y, COLOR_RED1);
    textBox->SetCoords(MENU_CENTER - (textBox->GetWidth() >> 1), textBox->posY);
    s16 top = textBox->GetHeight() + TITLE_Y;
    scrollMenu = Utilities::AddScrollMenu(this, 4, TITLE_X, top, TITLE_X, top, 163, top + 117, COLOR_RED1, 0);
    Utilities::SetScrollMenuColors(scrollMenu, COLOR_BROWN2, COLOR_PORT_SELECT, 20);
    for (u32 i = 0; i < MAXPARTY; i++) {
        CharSheet* member = PARTY->Members[i];
        if (member && !Entity::isDead(member))
            ShowHealedMember(member, i, WidgetMenuHealer_AFuncHerbs2);
    }
}

// Show the Restore list: every living member.
void WidgetMenuHealer::Restore() {
    ClearText();
    textBox = Utilities::AddTextWidget(this, Cstring(HealTaskRestore), TITLE_X, TITLE_Y, COLOR_RED1);
    textBox->SetCoords(MENU_CENTER - (textBox->GetWidth() >> 1), textBox->posY);
    s16 top = textBox->GetHeight() + TITLE_Y;
    scrollMenu = Utilities::AddScrollMenu(this, 4, TITLE_X, top, TITLE_X, top, 163, top + 117, COLOR_RED1, 0);
    Utilities::SetScrollMenuColors(scrollMenu, COLOR_BROWN2, COLOR_PORT_SELECT, 20);
    for (u32 i = 0; i < MAXPARTY; i++) {
        CharSheet* member = PARTY->Members[i];
        if (member && !Entity::isDead(member))
            ShowHealedMember(member, i, WidgetMenuHealer_Restore2);
    }
}

// Add a list entry for `member`: portrait, name and HP. Picking it calls
// `func` with `var` (the member's party slot).
void WidgetMenuHealer::ShowHealedMember(CharSheet* member, u32 var, buttonFunc func) {
    char text[256];
    if (member) {
        WidgetGroup* group = new WidgetGroup(3);
        WidgetBorg8* portrait = WidgetB8Port(member->ID);
        portrait->SetWidth(25);
        portrait->SetHeight(25);
        group->AddToGroup(portrait, 0, 0, false);
        WidgetText* name = WTextSafe(member->name);
        group->AddToGroup(name, portrait->GetWidth() + 2, 0, true);
        sprintf(text, Cstring(HealTaskHP), Entity::getHPCurrent(member), Entity::getHPMax(member));
        WidgetText* hp = WTextSafe(text);
        group->AddToGroup(hp, portrait->GetWidth(), name->GetHeight() + 5, true);
        group->SetColor(COLOR_RED1);
        scrollMenu->Append(group);
        group->AButtonFunc = func;
        group->varU16 = var;
    }
}

// Lay hands on party member `member` and show the result.
void WidgetMenuHealer::PrintHealing(u16 member) {
    TextPopup(PARTY->PrintHeal(partyIndex, member));
}

// Heal party member `member` with herbs and show the result.
void WidgetMenuHealer::PrintHerbHealing(u16 member) {
    TextPopup(PARTY->HerbHeal(partyIndex, member));
}

// Show the list of stats that can be restored for party member `member`.
void WidgetMenuHealer::PrintRestore(u32 member) {
    ClearText();
    textBox = Utilities::AddTextWidget(this, Cstring(HealTaskRestore), TITLE_X, TITLE_Y, COLOR_RED1);
    textBox->SetCoords(MENU_CENTER - (textBox->GetWidth() >> 1), textBox->posY);
    s16 top = textBox->GetHeight() + TITLE_Y;
    scrollMenu = Utilities::AddScrollMenu(this, 7, TITLE_X, top, TITLE_X, top, 163, top + 117, COLOR_RED1, 0);
    Utilities::SetScrollMenuColors(scrollMenu, COLOR_BROWN2, COLOR_PORT_SELECT, 20);
    PrintStat(STAT_INT, member);
    PrintStat(STAT_WIL, member);
    PrintStat(STAT_DEX, member);
    PrintStat(STAT_END, member);
    PrintStat(STAT_STR, member);
    PrintStat(STAT_STAM, member);
}

// Restore `stat` of party member `member` and show the result.
void WidgetMenuHealer::HealingFunc2(u16 stat, u8 member) {
    TextPopup(PARTY->HealingFunc2(partyIndex, member, stat));
}

// Remove the title and the list.
void WidgetMenuHealer::ClearText() {
    if (textBox) {
        Unlink(textBox);
        if (textBox) delete textBox;
        textBox = NULL;
    }
    if (scrollMenu) {
        Unlink(scrollMenu);
        if (scrollMenu) delete scrollMenu;
        scrollMenu = NULL;
    }
}

// Add `stat` to the Restore list (for party member `member`).
void WidgetMenuHealer::PrintStat(u32 stat, u32 member) {
    WidgetText* text = WTextSafe(Stat_labels[stat]);
    text->varU8 = member;
    text->varU16 = stat;
    text->AButtonFunc = WidgetMenuHealer_HealingFunc2;
    scrollMenu->Append(text);
}

// (The destructor, last in this file in the ROM, is the one the compiler makes:
// WidgetMenuHealer declares none.)
