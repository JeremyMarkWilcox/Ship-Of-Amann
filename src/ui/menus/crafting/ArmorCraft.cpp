// =============================================================================
// Menus: the armor crafting menu
//
// A party member with enough Mechanic skill can turn some items into armor.
// There are 5 recipes (ArmorRecipies): an item, the armor it becomes, the
// stamina the work costs and the Mechanic skill needed. The menu lists the
// armor the member can make right now (the party has the item and the member
// has the skill); A makes the highlighted one, C-down shows its details.
//
// Used by: the camp / party menu (makeArmorMenu).
//
// ROM: 0x3490-0x3A50 (Rev 1)
// ArmorRecipies (.data) is only declared.
// =============================================================================
// BUILD: ArmorCraft 3490   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "include_rom.h"
#include "ui/menus/crafting/armor.h"
#include "ui/widgets/textPopup.h"
#include "ui/widgets/ItemDetails.h"
#include "ui/widgets/WidgetText.h"
#include "ui/widgets/handler.h"
#include "gameclasses/party.h"
#include "data/itemDB.h"
#include "gameclasses/itemInstances.h"
#include "port/battle_info.h"   // PORT (U104): STAMINA COSTS
#include <cstdio>
#include "lib/stringN64.h"

// Fill in a colour. (The ROM shows the original used an inline helper like this:
// the colour's address stays in a register for the four byte stores.)
static inline void SetColor(Color32* c, u8 r, u8 g, u8 b, u8 a) {
    c->R = r;
    c->G = g;
    c->B = b;
    c->A = a;
}

// Open the armor crafting menu for a party member, or say there is nothing to make.
void makeArmorMenu(u32 member) {
    if (!CanMakeArmor(member)) {
        // (The padding copies the game's compiler, which gives every local struct its
        // own 64-byte stack slot; GCC 2.95.2 packs them.)
        Color32 textColor;
        Color32 backColor;
        SetColor(&textColor, COLOR_OFFWHITE);
        SetColor(&backColor, COLOR_DARKGRAY_T);
        TextBox_Centered(Cstring(ArmorcraftComponents), 150, &textColor, &backColor, true);
    } else {
        WHANDLE->AddWidget(new WidgetArmorCraft(member));
    }
}

// Can this party member make any armor now?
bool CanMakeArmor(u32 member) {
    Party* party = PARTY;
    CharSheet* chara = party->Members[member];
    if (chara == NULL) return false;
    for (u32 i = 0; i < 5; i++) {
        ArmorCraftRecipie* recipe = &ArmorRecipies[i];
        if (party->Inventory->HasItem(gItemDBp->Gear[recipe->item].ID) &&
            chara->Skills->capSkillBaseMax(SKILL_Mechanic) >= recipe->Mechanic)
            return true;
    }
    return false;
}

// Build the menu: a title and a list of the armor the member can make.
WidgetArmorCraft::WidgetArmorCraft(u32 partyind) : WidgetCrafting(partyind) {
    Party* party = PARTY;
    // One text widget variable: first the title, then each list entry.
    WidgetText* text = Utilities::AddTextWidget(this, Cstring(ArmorcraftMain), 23, 70, COLOR_RED1);
    text->SetCoords(93 - (text->GetWidth() >> 1), text->posY);
    s16 top = text->GetHeight() + 70;
    this->scrollMenu = Utilities::AddScrollMenu(this, 5, 23, top, 23, top, 163, top + 117, COLOR_RED1, 0);
    Utilities::SetScrollMenuColors(this->scrollMenu, COLOR_BROWN2, COLOR_PORT_SELECT, 20);
    CharSheet* chara = party->Members[partyind];
    for (u32 i = 0; i < 5; i++) {
        ArmorCraftRecipie* recipe = &ArmorRecipies[i];
        if (party->Inventory->HasItem(gItemDBp->Gear[recipe->item].ID) &&
            chara->Skills->capSkillBaseMax(SKILL_Mechanic) >= recipe->Mechanic) {
            char* name = gArmorDBp->Armor[recipe->armor].name;
            // PORT (U104): STAMINA COSTS SHOWN: "Turtle Shell Armor  4 ST" (5 - Mechanic, at least 1, if the roll works)
            char portName[64];
            if (Port_StaminaCostsOn()) {
                int cost = 5 - chara->Skills->getModdedSkill(SKILL_Mechanic);
                snprintf(portName, sizeof portName, "%s  %d ST", name, cost < 1 ? 1 : cost);
                name = portName;
            }
            text = WTextSafe(name);
            this->scrollMenu->Append(text);
            text->varU16 = i;   // which recipe
        }
    }
}

// (The message list is filled and then copied: the original compiler built the
// {fail, success} initializer in its own 64-byte temporary.)
// A: make the highlighted armor and say how it went.
BaseWidget* WidgetArmorCraft::AFunc() {
    WidgetScrollMenu* scroll = this->scrollMenu;
    if (scroll != NULL) {
        u8 index = Utilities::GetHighlightedEntry(scroll)->varU16;
        ArmorCraftRecipie* recipe = &ArmorRecipies[index];
        ItemID item = gItemDBp->Gear[recipe->item].ID;
        ItemID armor = gArmorDBp->Armor[recipe->armor].ID;
        gPortStaminaPaid = 0;   // PORT (U104): what the try cost, for the message
        u8 succeeded = PARTY->CraftArmor(this->partyIndex, armor, item, recipe->stam);
        struct Messages { char* text[2]; };
        Messages messages;
        STACK_PAD(messages);
        Messages list;
        // written this way to match the original: the ROM keeps the string table in $a1;
        // no source shape gave that, so it is pinned (PROCEDURES 1.4, last resort).
        char** strings IN_REG("$5") = gGlobals.CommonStrings;
        list.text[0] = strings[COMMONSTRING_ArmorcraftFail];
        list.text[1] = strings[COMMONSTRING_ArmorcraftSuccess];
        STACK_PAD(list);
        messages = list;
        if (Port_StaminaCostsOn() && gPortStaminaPaid > 0) {   // PORT (U104): "... (-4 Stamina)."
            static char portText[160];
            snprintf(portText, sizeof portText, "%s", messages.text[succeeded]);
            Port_StaminaPaidText(portText, sizeof portText);
            this->TextPopup(portText);
            return NULL;
        }
        this->TextPopup(messages.text[succeeded]);
        return NULL;
    }
    this->SetState(WidgetS_Closing);
    return NULL;
}

// C-down: show the details of the highlighted armor.
BaseWidget* WidgetArmorCraft::CDownFunc() {
    // (The padding copies the game's compiler, which gives every local struct its
    // own 64-byte stack slot; GCC 2.95.2 packs them, 8-byte aligned.)
    ArmorInstance armor;
    if (this->scrollMenu == NULL) return NULL;
    u8 index = Utilities::GetHighlightedEntry(this->scrollMenu)->varU16;
    ArmorCraftRecipie* recipe = &ArmorRecipies[index];
    make_temp_armor_3(&armor, gArmorDBp->Armor[recipe->armor].ID);
    WHANDLE->AddWidget(new WidgetItemDetail(&armor));
    ArmorInstance_ClearEffect(&armor);
    return NULL;
}

// (The destructor is the compiler-made one: nothing of its own to free.)
