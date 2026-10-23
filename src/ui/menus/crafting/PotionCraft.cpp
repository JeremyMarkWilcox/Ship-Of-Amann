// =============================================================================
// Menus: the alchemy (potion crafting) menu
//
// A party member with Alchemist skill can brew potions and flasks from the
// party's spices, herbs and gemstones. There are 15 recipes (potionRecipies):
// the potion, how many of each ingredient it takes and the Alchemist skill
// needed. The menu lists the recipes the member's skill allows; A brews the
// highlighted one (if the party has the ingredients and fewer than 99 of that
// potion), C-down shows its details.
//
// Used by: the camp / party menu (makePotionMenu).
//
// ROM: 0x3A50-0x40A0 (Rev 1)
//   potionRecipies (.data) is only declared.
// =============================================================================
// BUILD: potionCraft 3a50   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "include_rom.h"
#include "ui/menus/crafting/potion.h"
#include "gameclasses/potion.h"
#include "ui/widgets/ItemDetails.h"
#include "ui/widgets/WidgetText.h"
#include "ui/widgets/handler.h"
#include "gameclasses/party.h"
#include "lib/stringN64.h"

#define RECIPE_COUNT 15
#define MAX_STACK 99   // the inventory holds at most 99 of one potion

// Open the alchemy menu for a party member.
void makePotionMenu(u32 partyInd) {
    WHANDLE->AddWidget(new WidgetPotionCraft(partyInd));
}

// The recipe for a potion, or NULL.
potionRecipie* get_potion_recipie(u8 id) {
    for (u32 i = 0; i < RECIPE_COUNT; i++) {
        if (potionRecipies[i].ID == id) return &potionRecipies[i];
    }
    return NULL;
}

// Does the party have at least `quantity` of an ingredient? (0 needed: yes)
u8 check_potion_ingredient(u8 quantity, u16 ingredient) {
    u8 enough;
    if (quantity == 0) return true;
    s32 index = PARTY->Inventory->GetItemIndex(itemID_array[ingredient]);
    if (index != -1) enough = quantity <= PARTY->Inventory->GetItemQuantity(index);
    else enough = false;   // none at all
    return enough;
}

// Does the party have all the ingredients of a recipe?
bool check_potion_ingredients(potionRecipie* recipe) {
    if (!check_potion_ingredient(recipe->gemstone, ItemInd_Gemstone)) return false;
    if (!check_potion_ingredient(recipe->herb, ItemInd_Herb)) return false;
    return check_potion_ingredient(recipe->spice, ItemInd_Spice);
}

// Build the menu: a title and a list of the recipes the member's skill allows.
WidgetPotionCraft::WidgetPotionCraft(u32 partyind) : WidgetCrafting(partyind) {
    Party* party = PARTY;
    // One text widget variable: first the title, then each list entry.
    WidgetText* text = Utilities::AddTextWidget(this, Cstring(AlchemyMain), 23, 70, COLOR_RED1);
    text->SetCoords(93 - (text->GetWidth() >> 1), text->posY);
    s16 top = text->GetHeight() + 70;
    this->scrollMenu = Utilities::AddScrollMenu(this, RECIPE_COUNT, 23, top, 23, top, 163, top + 122, COLOR_RED1, 0);
    Utilities::SetScrollMenuColors(this->scrollMenu, COLOR_BROWN2, COLOR_PURPLE1, 20);
    s8 skill = party->Members[this->partyIndex]->Skills->getModdedSkill(SKILL_Alchemist);
    for (u32 i = 0; i < RECIPE_COUNT; i++) {
        if (potionRecipies[i].alchemist <= skill) {
            text = WTextSafe(potion_names[potionRecipies[i].ID]);
            this->scrollMenu->Append(text);
            text->varU16 = i;   // which recipe
        }
    }
}

// A: brew the highlighted recipe and say how it went.
BaseWidget* WidgetPotionCraft::AFunc() {
    if (this->scrollMenu) {
        potionRecipie* recipe = &potionRecipies[(u8)Utilities::GetHighlightedEntry(this->scrollMenu)->varU16];
        Party* party = PARTY;
        char* message;
        if (!check_potion_ingredients(recipe)) message = NotEnoughString(recipe->ID);
        else {
            u32 crafted = false;
            s32 index = party->Inventory->GetItemIndex(IDPotion(recipe->ID));
            if (index == -1 || party->Inventory->GetItemQuantity(index) < MAX_STACK)
                crafted = party->CraftPotion(this->partyIndex, recipe->ID);
            // (A list filled one by one and then copied: the original compiler built
            // the {fail, crafted} initializer in its own 64-byte temporary and copied it.)
            struct Messages { char* text[2]; };
            Messages messages;
            STACK_PAD(messages);
            Messages list;
            list.text[0] = FailString(recipe->ID);
            list.text[1] = CraftedString(recipe->ID);
            STACK_PAD(list);
            messages = list;
            message = messages.text[crafted];
        }
        this->TextPopup(message);
        return NULL;
    }
    this->SetState(WidgetS_Closing);
    return NULL;
}

// C-down: show the details of the highlighted potion.
BaseWidget* WidgetPotionCraft::CDownFunc() {
    // (The padding copies the game's compiler, which gives every local struct its
    // own 64-byte stack slot; GCC 2.95.2 packs them, 8-byte aligned.)
    ItemInstance potion;
    char slotPadding[64 - ((sizeof(ItemInstance) + 7) & ~7)];
    if (this->scrollMenu == NULL) return NULL;
    u8 index = Utilities::GetHighlightedEntry(this->scrollMenu)->varU16;
    potionRecipie* recipe = &potionRecipies[index];
    potion.InitItem(IDPotion(recipe->ID));
    WHANDLE->AddWidget(new WidgetItemDetail(&potion));
    potion.RemoveStatSpell();
    return NULL;
}

// The three message functions below are written this way to match the original:
// the list is filled and then copied (the original compiler built the {potion, flask}
// initializer in its own 64-byte temporary), and the ROM keeps the string table in
// $a0 and the potion text in $v0; no source shape gave those registers, so they are
// pinned (PROCEDURES 1.4, last resort).

// "You failed to create the Flask/Potion." (flasks come before POTION_HEALING)
char* WidgetPotionCraft::FailString(u8 potion) {
    struct Messages { char* text[2]; };
    Messages messages;
    STACK_PAD(messages);
    Messages list;
    // (pinned to the ROM's registers, see above)
    register char** strings IN_REG("$4") = gGlobals.CommonStrings;
    register char* potionText IN_REG("$2") = strings[COMMONSTRING_AlchemyPotionFail];
    list.text[0] = potionText;
    list.text[1] = strings[COMMONSTRING_AlchemyFlaskFail];
    STACK_PAD(list);
    messages = list;
    return messages.text[potion < POTION_HEALING];
}

// "Flask/Potion successfully created."
char* WidgetPotionCraft::CraftedString(u8 potion) {
    struct Messages { char* text[2]; };
    Messages messages;
    STACK_PAD(messages);
    Messages list;
    // (pinned to the ROM's registers, see above)
    register char** strings IN_REG("$4") = gGlobals.CommonStrings;
    register char* potionText IN_REG("$2") = strings[COMMONSTRING_AlchemyPotionSuccess];
    list.text[0] = potionText;
    list.text[1] = strings[COMMONSTRING_AlchemyFlaskSuccess];
    STACK_PAD(list);
    messages = list;
    return messages.text[potion < POTION_HEALING];
}

// "You do not have the right components to create that flask/potion."
char* WidgetPotionCraft::NotEnoughString(u8 potion) {
    struct Messages { char* text[2]; };
    Messages messages;
    STACK_PAD(messages);
    Messages list;
    // (pinned to the ROM's registers, see above)
    register char** strings IN_REG("$4") = gGlobals.CommonStrings;
    register char* potionText IN_REG("$2") = strings[COMMONSTRING_AlchemyPotionComponents];
    list.text[0] = potionText;
    list.text[1] = strings[COMMONSTRING_AlchemyFlaskComponents];
    STACK_PAD(list);
    messages = list;
    return messages.text[potion < POTION_HEALING];
}

// (The destructor is the compiler-made one: nothing of its own to free.)
