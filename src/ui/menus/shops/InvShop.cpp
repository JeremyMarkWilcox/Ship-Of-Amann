// =============================================================================
// Menus: the inventory list (WidgetInvShop)
//
// The scrolling item list of the party menu and the shops: first what the
// party members carry (weapon, armor, shield and up to 15 other items each,
// starting with the chosen member), then the party's (or the shop's)
// inventory. Each entry is an SMIItem. The list is sorted by owner, then by
// item type (potions, weapons, wands, amulets, ... ), then by name. The
// functions here also take items out, add new ones and price them for the
// barter screen.
//
// Used by: the party menu's lists (DollMenuLists), the barter screen.
//
// ROM: 0x35980-0x36AD0 (Rev 1), the first original file of the yaml piece
// unk_35980 (the button handlers follow in their own file, widget/InvShopControl).
// All functions match (InitMenu with two last-resort empty asm, see there).
// =============================================================================
// BUILD: unk_35980 35980   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "include_rom.h"
#include "ui/widgets/WidgetTrainShop.h"
#include "ui/widgets/WidgetScrollMenu.h"
#include "ui/widgets/WidgetBorg8.h"
#include "ui/widgets/WidgetBarter.h"
#include "ui/widgets/Utilities.h"
#include "gameclasses/IInventory.h"
#include "gameclasses/party.h"
#include "gameclasses/entity.h"
#include "lib/quicksort.h"
#include "borg/freeQueue.h"
#include "engine/heapN64.h"
#include "lib/stringN64.h"
#include "port/enhance.h"   // PORT (stage L0): E01, the potion prices
#include "port/inv_sections.h"   // PORT (U98, Q89)
#include "port/port_log.h"
#include "port/button_icons.h"   // PORT (U98g)
#include <string>
#include <cctype>
#include "ui/widgets/WidgetClipText.h"

// PORT (U98d-f): the inventory's section tabs (WidgetTrainShop::PortMakeTabs, TrainShop.cpp since U102)
#define PORT_TABS_Y 79   // (Jeremy, 2026-12-12: a pixel lower, clear of the gold above it; was 78)
#define PORT_TABS_SHOP_Y 190   // (U100) a shop's, under its value lines

#define MEMBER_ITEMS 15            // other items a party member can carry

// Item types in list order (0 ends the list).
u16 gInvTypeOrder[] = {DB_POTION, DB_WEAPON,  DB_WAND,   DB_AMULET, DB_RING,   DB_HELMET, DB_CLOAK, DB_GLOVE,
                       DB_BOOTS,  DB_BELT,    DB_ARMOR,  DB_SHIELD, DB_KEYITEM, DB_MISC,  0};

// Order two items: by type (see gInvTypeOrder), then by name.
s32 CompareItems(ItemInstance* a, ItemInstance* b) {
    // PORT (U98, Q89): INVENTORY SECTIONS: weapons, armour, items, key items (port/inv_sections.h), then by name
    int rankA = Port_InvSectionRank(a->id), rankB = Port_InvSectionRank(b->id);
    if (rankA >= 0 && rankA != rankB) return rankA < rankB ? -1 : 1;
    u16 typeA = ITEMIDTYPE(a->id);
    u16 typeB = ITEMIDTYPE(b->id);
    u16 posA = 0xFFFF;
    if (typeA == typeB) return N64strcmp(a->name, b->name);
    u16 posB = 0xFFFF;
    // (stop at the end of the list or when both are found)
    for (u16 i = 0; gInvTypeOrder[i] != 0 && (posA == 0xFFFF || posB == 0xFFFF); i++) {
        if (typeA == gInvTypeOrder[i]) posA = i;
        if (typeB == gInvTypeOrder[i]) posB = i;
    }
    if (posA < posB) return -1;
    return 1;
}

// Order two list entries by their items.
s32 CompareEntryItems(BaseWidget** a, BaseWidget** b) {
    BaseWidget* entryA = a[0];
    BaseWidget* entryB = b[0];
    return CompareItems((ItemInstance*)entryA->ZFunc(), (ItemInstance*)entryB->ZFunc());
}

// Order two carried items: by owner (the chosen member first), then by item.
s32 CompareCarried(BaseWidget** a, BaseWidget** b) {
    BaseWidget* entryA = a[0];
    BaseWidget* entryB = b[0];
    ItemInstance* itemA = (ItemInstance*)entryA->ZFunc();
    ItemInstance* itemB = (ItemInstance*)entryB->ZFunc();
    BaseWidget* portraitA = entryA->AFunc();
    BaseWidget* portraitB = entryB->AFunc();
    u16 ownerA = portraitA->varU16;
    u16 ownerB = portraitB->varU16;
    if (ownerA == ownerB) return CompareItems(itemA, itemB);
    // owners in party order, starting with the chosen member
    if (ownerA < gPartyPicker) ownerA += 4;
    if (ownerB < gPartyPicker) ownerB += 4;
    if (ownerA < ownerB) return -1;
    return 1;
}

// Order two list entries: carried items first, then the inventory.
s32 CompareEntries(BaseWidget** a, BaseWidget** b) {
    BaseWidget* entryA = a[0];
    BaseWidget* entryB = b[0];
    BaseWidget* ownerA = entryA->AFunc();
    BaseWidget* ownerB = entryB->AFunc();
    if (ownerA) {
        if (ownerB) return CompareCarried(a, b);
    } else if (ownerB == NULL) {
        return CompareEntryItems(a, b);
    }
    if (ownerB == NULL) return -1;
    return 1;
}

// The list of an inventory; doll is the equipment screen (none at a shop).
WidgetInvShop::WidgetInvShop(IInventory* inv, DollEquipmentMenu* doll, u8 section) : WidgetTrainShop() {
    this->inventory = inv;
    this->dollMenu = doll;
    this->portSection = section;
    this->partyPicker = gPartyPicker;
    u32 isShop = inv == gGlobals.pause.shopInv;
    this->SetColor(COLOR_RED1);
    if (!isShop) {
        if (this->dollMenu == NULL && gGlobals.pause.Shopkeep != (ItemID)Item_NONE)
            this->TitleWidget = WidgetB8(BORG8_TitleSell);
        else this->TitleWidget = WidgetB8(BORG8_TitleInventory);
        this->TitleWidget->SetCoords(158, 81);
        this->Link(this->TitleWidget);
        // PORT (U98d, Q89): INVENTORY SECTIONS: the party page's inventory (the equipment screen's list) gets a row of
        // tabs over its title, ALL WEAPONS ARMOR ITEMS KEY, the one shown lit; C-up (or a click on a tab) changes it
        if (this->dollMenu && Port_InvSectionsOn()) {
            // (U98e, Jeremy's report 2026-12-03-193919: "a little overlap with the Inventory over it ... make the
            // header ... a little smaller to fit inside the lines": the INVENTORY picture at 0.72, its letters
            // between the title's two lines, about 88 to 97; "add a (Y) hint ... to the left of All": the C-up
            // button's icon, the player's own with BUTTON ICONS: YOURS)
            Port_Log("inventory title: %d x %d", (int)this->TitleWidget->width, (int)this->TitleWidget->height);
            this->TitleWidget->width = (u16)(this->TitleWidget->width * 0.72f);
            this->TitleWidget->height = (u16)(this->TitleWidget->height * 0.72f);
            this->TitleWidget->SetCoords(158, 85);
            PortMakeTabs(PORT_INV_SECTIONS, 70, PORT_TABS_Y);
        }
    } else if (gGlobals.pause.Shopkeep != (ItemID)Item_NONE && Port_InvSectionsOn()) {
        // PORT (U100, Q91; Jeremy's report 2026-12-03-200633: "the Buy having sub categories like the inventory would
        // be shopping a million times easier"): a shop's own list (not a treasure's) gets the tabs too, ALL WEAPONS
        // ARMOR ITEMS (shops sell no key items), in the empty space at the bottom of its panel under the value lines
        // (the Buy title fills the panel's top); Y (C-up) on the shop's side or a click changes it (WidgetBarter)
        PortMakeTabs(PORT_INV_KEY, 68, PORT_TABS_SHOP_Y);
    }
    this->scrollMenu = NULL;
    InitMenu();
    Tick();
}

// Nothing of its own to free (the base class frees the children).
WidgetInvShop::~WidgetInvShop() {}

// PORT (U98, Q89): does this page list the item? Its section (port/inv_sections.h); and with SECTIONS on, a shop's sell
// list leaves out a key item the shop would refuse (as WidgetBarter::AFunc prices it).
bool WidgetInvShop::PortShows(ItemInstance* item, u8 owner) {
    if (!item) return true;
    if (this->portByOwner) {   // (U101) a shop's party list by who has it: a member's tab, or the pack's (the last)
        u8 want = this->portSection < PARTY->PartySize ? this->portSection : 0xFF;
        if (owner != want) return false;
    } else if (!Port_InvSectionShows(this->portSection, item->id)) return false;
    bool sellList = this->inventory != gGlobals.pause.shopInv && this->dollMenu == NULL &&
                    gGlobals.pause.Shopkeep != (ItemID)Item_NONE;
    return !(sellList && Port_InvSectionHideFromSale(item->id, (u32)(item->price * (1.0f - gBarterFloat) * 0.5f)));
}

// The section shown changed (WidgetTrainShop::PortSetSection, port/inv_sections.h): the rows made again for it.
void WidgetInvShop::PortSectionChanged() {
    PortRebuild();
}

// PORT (U101, Q92; Jeremy's report 2026-12-03-203338: "add it to the characters side as well. Maybe by Character, and
// then a list at the end ... everything not worn by anyone and then you can toggle through the sections by (Y)"): a
// shop's party list by who has it: a tab per member (their names), then PACK (what nobody wears: what can be sold);
// it opens on the member shown at the top. The SELL picture smaller between its lines, as the inventory's.
void WidgetInvShop::PortOwnerTabs() {
    if (this->portTabs[0] || !PARTY) return;
    static char names[MAXPARTY][24];
    static const char* labels[MAXPARTY + 1];
    u8 count = 0;
    for (u8 i = 0; i < PARTY->PartySize && i < MAXPARTY; i++) {
        const char* name = PARTY->Members[i] ? PARTY->Members[i]->name : "?";
        u8 n = 0;
        for (; name[n] && n < sizeof(names[i]) - 1; n++) names[i][n] = (char)toupper((u8)name[n]);
        names[i][n] = 0;
        labels[count++] = names[i];
    }
    labels[count++] = "PACK";
    this->portByOwner = true;
    this->portSection = gPartyPicker < PARTY->PartySize ? gPartyPicker : 0;
    if (this->TitleWidget) {
        this->TitleWidget->width = (u16)(this->TitleWidget->width * 0.72f);
        this->TitleWidget->height = (u16)(this->TitleWidget->height * 0.72f);
        this->TitleWidget->SetCoords(158, 85);
    }
    // (U101b, Jeremy's report 2026-12-03-204759: "shift the (Y) to the right and give it a little space": the shop's
    // panel and its shadow cover the list's first 8 or so; the row starts 12 in, at most 142 wide as the font measures
    // it (it draws about 0.88 of that: 122 for a measured 139 in his screenshot, so it ends by x 300), smaller if the
    // names need it: his party (Alaron, Abrecan, Rheda, Brenna) at 0.65, the longest (Abrecan, Donovan, Farris) 0.57)
    this->portTabsLeft = 12;
    this->portTabsMaxW = 142;
    PortMakeTabs(count, 70, PORT_TABS_Y, labels);
    PortRebuild();
}

// PORT (U98): the rows made again from the party and the inventory (a section page as it slides in: what was done on
// another page shows), the highlight kept on the same item when it is still listed.
void WidgetInvShop::PortRebuild() {
    if (!this->scrollMenu) return;
    WSMSub* old = (WSMSub*)this->scrollMenu->substruct;
    ItemInstance* was = old->numChoices && old->highlight < old->numChoices ?
                        (ItemInstance*)old->items[old->highlight]->ZFunc() : NULL;
    u16 wasId = was ? was->id : 0;
    this->Unlink(this->scrollMenu);
    FREEQW(this->scrollMenu);
    this->scrollMenu = NULL;
    this->arrows = NULL;
    InitMenu();
    WSMSub* sub = (WSMSub*)this->scrollMenu->substruct;
    for (u16 i = 0; wasId && i < sub->numChoices; i++)
        if (((ItemInstance*)sub->items[i]->ZFunc())->id == wasId) {
            sub->highlight = i;
            break;
        }
    Tick();
    this->scrollMenu->Update();
    std::string rows;   // (the log: what the page lists, for the scripts and a report)
    for (u16 i = 0; i < sub->numChoices; i++) {
        ItemInstance* item = (ItemInstance*)sub->items[i]->ZFunc();
        if (!rows.empty()) rows += ", ";
        char id[8];
        snprintf(id, sizeof id, "%04X", item->id);
        rows += id;
    }
    const char* page = this->portByOwner && this->portTabs[this->portSection] ?
                       Utilities::GetWidgetText(this->portTabs[this->portSection]) :
                       Port_InvSectionTitle(this->portSection) ? Port_InvSectionTitle(this->portSection) : "ALL";
    Port_Log("inventory page %s: %u rows: %s", page, (unsigned)sub->numChoices, rows.c_str());
}

// Fill the list (only the first time; later just update it).
void WidgetInvShop::InitMenu() {
    this->partyPicker = gPartyPicker;
    if (this->scrollMenu) {
        this->scrollMenu->Update();
        return;
    }
    u32 isShop = this->inventory == gGlobals.pause.shopInv;
    this->pricedItem = NULL;
    this->scrollMenu = new WidgetFastScrollMenu(this->inventory->GetMaxQuantity() + PARTY->PartySize * MEMBER_ITEMS);
    WSMSub* sub = (WSMSub*)this->scrollMenu->substruct;
    this->scrollMenu->SetColors(COLOR_BROWN2, COLOR_PORT_SELECT, 20);
    this->Link(this->scrollMenu);
    SetArrows();
    if (!isShop) {
        // what the party members carry, starting with the chosen one
        for (u8 i = 0; i < PARTY->PartySize; i++) {
            u8 member = (this->partyPicker + i) % PARTY->PartySize;
            // written this way to match the original: two empty asm (last resort, no code) make the loop
            // counter live 2 insns longer, so &gGlobals's copy outranks it for $s4 like in the ROM.
            // PORT (U98): each only on a page that lists it (PortShows)
            if (PARTY->Members[member]->weapons && PortShows(&PARTY->Members[member]->weapons->base, member))
                this->scrollMenu->Append(new SMIItem(&PARTY->Members[member]->weapons->base, 1, member));
            if (PARTY->Members[member]->armor[0] && PortShows(&PARTY->Members[member]->armor[0]->base, member))
                this->scrollMenu->Append(new SMIItem(&PARTY->Members[member]->armor[0]->base, 1, member));
            if (PARTY->Members[member]->armor[1] && PortShows(&PARTY->Members[member]->armor[1]->base, member))
                this->scrollMenu->Append(new SMIItem(&PARTY->Members[member]->armor[1]->base, 1, member));
            CharGear* gear = PARTY->Members[member]->pItemList;
            for (u32 n = 0; n < MEMBER_ITEMS && n < gear->maxItems; n++) {   // PORT (U13, A-01): every slot
                GearInstance* item = gear->pItem[n];
                if (item && PortShows(&item->base, member)) {
                    SMIItem* entry = new SMIItem(&item->base, 1, member);
                    this->scrollMenu->Append(entry);
                    entry->varU8 = n;
                }
            }
        }
    }
    this->inventorySize = sub->numChoices;
    // the inventory's used slots
    u16* slots;
    ALLOCS(slots, this->inventory->GetQuantity() * sizeof(u16), 341);
    u16 count = 0;
    u32 max = this->inventory->GetMaxQuantity();
    for (u16 i = 0; i < max; i++) {
        if (this->inventory->GetItemEntry(i)) {
            slots[count] = i;
            count++;
        }
    }
    for (u16 i = 0; i < count; i++) {
        ItemInstance* item = &this->inventory->GetItemEntry(slots[i])->base;
        if (item && PortShows(item, 0xFF)) {   // PORT (U98)
            u8 quantity = this->inventory->GetItemQuantity(slots[i]);
            if (isShop && gGlobals.pause.Shopkeep != (ItemID)Item_NONE) quantity = 0;   // shops have plenty
            SMIItem* entry = new SMIItem(item, quantity, 0xFF);
            this->scrollMenu->Append(entry);
            entry->varU8 = slots[i];
        }
    }
    HFREE(slots, 395);
    if (sub->numChoices) {
        Quicksort::Sort((void**)sub->items, sub->numChoices, sizeof(BaseWidget*), (Sorter)CompareEntries);
        this->Tick();
        this->scrollMenu->Update();
    }
}

// (Not used by this list: always 0.)
u32 WidgetInvShop::unk() {
    return 0;
}

// Draws the children.
Gfx* WidgetInvShop::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    // PORT (U98g): the tabs' (Y) in the page's brown, as the painted DETAILS's (K) (port/button_icons.h)
    Port_ButtonIconTintScope tint(127, 71, 61);
    RENDERCHILDREN();
}

// Runs the list part, then the children.
u8 WidgetInvShop::Tick() {
    WidgetTrainShop::Tick();   // (PORT U98d: it places the tabs too)
    return TickChildren();
}

// (Not used by the inventory list: the trainers use it.)
void WidgetInvShop::Confirm(u16 a, u16 b) {}

// (Not used by the inventory list: the trainers use it.)
void WidgetInvShop::Purchase(u16 a, u8 b) {}

// Items cost no XP.
s32 WidgetInvShop::GetExpPrice(u16 x) {
    return 0;
}

// What the highlighted item costs: buying at a shop costs more, selling brings
// less, both depending on the barter skill (gBarterFloat).
u32 WidgetInvShop::GetGoldPrice(u16 index) {
    BaseWidget* entry = this->scrollMenu->AFunc();
    u32 selling = this->inventory != gGlobals.pause.shopInv;
    if (entry == NULL) return 0;
    ItemInstance* item = (ItemInstance*)entry->ZFunc();
    u32 price = item->price;
    float barter = gBarterFloat;
    // written this way to match the original: the ROM computes the price in $v1 and copies it
    // to $v0 at the end; no source shape gave that (u16/s32/u32 result, a ternary, a copy
    // before the return, the permuter), so the result is pinned (PROCEDURES 1.4, last resort).
    u32 ret IN_REG("$3");
    // PORT (stage L0, E01): with the potion-prices enhancement a potion sells from a base capped by its ingredients
    if (selling) price = Port_EnhancePotionSellBase(item->id, price, Port_EnhanceLevel(PORT_ENH_POTION_PRICES));
    if (selling) ret = (u16)(price * (1.0f - barter) * 0.5f);
    else {
        float gold = price;
        // PORT (U13, sweep 3 C-03): held at 65,535 (the ROM wrapped a marked-up price past it)
        float cost = barter * gold + gold;
        ret = cost > 65535.0f ? 65535 : (u16)cost;
    }
    this->pricedItem = item;
    return ret;
}

// Highlight the entry with this item (owner 0xFF: in the inventory, else
// carried by that member) and take quantity of it.
u8 WidgetInvShop::SetHighlight(ItemID id, u8 quantity, u8 owner) {
    WSMSub* sub = (WSMSub*)this->scrollMenu->substruct;
    if (owner == 0xFF) {
        for (u16 i = this->inventorySize; i < sub->numChoices; i++) {
            if (sub->items[i]->varU16 == id) {
                sub->highlight = i;
                return TakeItem(quantity);
            }
        }
    } else {
        for (u16 i = 0; i < this->inventorySize; i++) {
            BaseWidget* entry = sub->items[i];
            if (entry->AFunc()->varU16 == owner && entry->varU16 == id) {
                sub->highlight = i;
                return TakeItem(quantity);
            }
        }
    }
    return false;
}

// Take quantity of the highlighted entry; remove it when none is left.
bool WidgetInvShop::TakeItem(u8 quantity) {
    if (quantity == 0) return true;
    WSMSub* sub = (WSMSub*)this->scrollMenu->substruct;
    BaseWidget* entry = sub->items[sub->highlight];
    BaseWidget* count = entry->BFunc();
    if (count->varU16 < quantity) count->varU16 = quantity;
    count->varU16 -= quantity;
    if (count->varU16) {
        char buff[64];
        sprintf(buff, "%d", count->varU16);
        Utilities::ChangeWidgetText(count, buff, true);
        return true;
    }
    // none left: drop the entry
    if (entry->AFunc()) this->inventorySize--;
    FREEQW(entry);
    for (u16 i = sub->highlight; i < sub->numChoices - 1; i++) sub->items[i] = sub->items[i + 1];
    sub->numChoices--;
    return true;
}

// Add an entry for an item (owner 0xFF: in the inventory).
bool WidgetInvShop::NewItem(ItemInstance* item, u8 quantity, u8 owner) {
    if (!PortShows(item, owner)) return true;   // PORT (U98): not this page's
    this->scrollMenu->Append(new SMIItem(item, quantity, owner));
    if (owner != 0xFF) this->inventorySize++;
    return true;
}

// PORT FIX: the gear slot of a piece `id` that `member` wears and no row of the list shows yet, or -1. Two of the same ring
// (or three of a scroll) can be worn, and the new one's row was looked up by its ID: every row showed the first of them, and
// with that one taken off the other rows held freed memory (a crash when the list was sorted next).
static s32 PortUnlistedGear(WSMSub* sub, CharSheet* member, u16 id) {
    CharGear* gear = member->pItemList;
    for (u32 slot = 0; gear && slot < gear->maxItems; slot++) {
        GearInstance* piece = gear->pItem[slot];
        if (!piece || piece->base.id != id) continue;
        bool listed = false;
        for (s32 i = 0; i < sub->numChoices && !listed; i++)
            listed = sub->items[i]->AFunc() && (ItemInstance*)sub->items[i]->ZFunc() == &piece->base;
        if (!listed) return slot;
    }
    return -1;
}

// An item was added (owner 0xFF: to the inventory, else equipped by that
// member): update its count or add an entry.
bool WidgetInvShop::AddItem(u16 id, u8 quantity, u8 owner, const char* script, u16 line) {
    ItemInstance* item;
    WSMSub* sub = (WSMSub*)this->scrollMenu->substruct;
    if (owner == 0xFF) {
        // PORT (U14, sweep 4 C4-03): an item put back may join its stack or (K10a: a used wand or scroll) take a slot
        // of its own; the ROM updated the first row of that ID. Match the pack's rows to their slots (varU8): each
        // slot of this item gets its count, a slot without a row gets a new one.
        bool any = false;
        s32 max = this->inventory->GetMaxQuantity();
        for (s32 slot = 0; slot < max; slot++) {
            Inventory_item* at = this->inventory->GetItemEntry(slot);
            if (!at || at->base.id != id) continue;
            any = true;
            if (!PortShows(&at->base, 0xFF)) continue;   // PORT (U98): not this page's
            u32 have = this->inventory->GetItemQuantity(slot);
            BaseWidget* row = NULL;
            for (s32 i = 0; i < sub->numChoices && !row; i++)
                if (!sub->items[i]->AFunc() && sub->items[i]->varU8 == slot &&
                    ((ItemInstance*)sub->items[i]->ZFunc())->id == id)
                    row = sub->items[i];
            if (row) {
                BaseWidget* count = row->BFunc();
                if (count->varU16 != have) {
                    char buff[64];
                    sprintf(buff, "%d", have);
                    Utilities::ChangeWidgetText(count, buff, true);
                    count->varU16 = have;
                }
            } else {
                SMIItem* added = new SMIItem(&at->base, (u8)have, 0xFF);
                this->scrollMenu->Append(added);
                added->varU8 = (u8)slot;
            }
        }
        return any;
    } else {
        item = Entity::HasItemEquipped(PARTY->Members[owner], id);
        s32 slot = PortUnlistedGear(sub, PARTY->Members[owner], id), rows = sub->numChoices;
        if (slot != -1) item = &PARTY->Members[owner]->pItemList->pItem[slot]->base;
        NewItem(item, quantity, owner);
        if (slot != -1 && sub->numChoices > rows) sub->items[rows]->varU8 = (u8)slot;   // (its own slot, for taking it off)
        return true;
    }
    return true;
}

// Sort the carried items (owner, then item).
void WidgetInvShop::SortA() {
    if (this->inventorySize) {
        Quicksort::Sort((void**)((WSMSub*)this->scrollMenu->substruct)->items, this->inventorySize,
                        sizeof(BaseWidget*), (Sorter)CompareCarried);
        this->Tick();
        this->scrollMenu->Update();
    }
}

// Sort the whole list.
void WidgetInvShop::SortB() {
    WSMSub* sub = (WSMSub*)this->scrollMenu->substruct;
    Quicksort::Sort((void**)sub->items, sub->numChoices, sizeof(BaseWidget*), (Sorter)CompareEntries);
}

// Highlight the entry with this item (owner 0xFF: in the inventory); false if there is none.
bool WidgetInvShop::m8003d674(u16 id, u8 owner) {
    WSMSub* sub = (WSMSub*)this->scrollMenu->substruct;
    if (owner == 0xFF) {
        for (u16 i = this->inventorySize; i < sub->numChoices; i++) {
            if (sub->items[i]->varU16 == id) {
                sub->highlight = i;
                return true;
            }
        }
    } else {
        for (u16 i = 0; i < this->inventorySize; i++) {
            BaseWidget* entry = sub->items[i];
            if (entry->BFunc()->varU16 == (u16)owner && entry->varU16 == id) {
                sub->highlight = i;
                return true;
            }
        }
    }
    return false;
}

// The widget kind for the handler: a plain menu part.
u32 WidgetInvShop::GetNumber() {
    return WidgetN_Other;
}
