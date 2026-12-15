// =============================================================================
// Menus: the barter screen (WidgetBarter)
//
// Shopping (a merchant's goods) and looting (a chest's or a body's treasure):
// the other side's list on the left, the party's inventory (WidgetInvShop) on
// the right, and under them the gold value of the highlighted item. Left /
// right pick the list, A buys/takes or sells/drops, B leaves (asking first if
// treasure is left behind), C-up has the party appraise an item, C-down shows
// its details. Prices depend on the merchant's and the party's Merchant skill
// (gBarterFloat).
//
// invType: 0 = a merchant, 1 = treasure.
//
// Used by: WidgetDollMenu (the pause menu while shopping or looting).
//
// ROM: 0x3D620-0x3EA60 (Rev 1), yaml piece unk_3d620.
// All 17 functions are C++.
// =============================================================================
// BUILD: unk_3d620 3d620   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "port/button_icons.h"   // PORT: the hint's Z in brown
#include <cstring>
#include "ui/widgets/PauseWidget.h"
#include "ui/widgets/DollMenu.h"
#include "ui/widgets/WidgetBarter.h"
#include "ui/widgets/WidgetTrainShop.h"
#include "ui/widgets/WidgetScrollMenu.h"
#include "ui/widgets/WidgetBorg8.h"
#include "ui/widgets/WidgetClipText.h"
#include "ui/widgets/WidgetChoiceDia.h"
#include "ui/widgets/menuPrompt.h"
#include "ui/widgets/textPopup.h"
#include "ui/widgets/handler.h"
#include "ui/widgets/Utilities.h"
#include "gameclasses/GenericInventory.h"
#include "gameclasses/PartyInventory.h"
#include "gameclasses/entity.h"
#include "gameclasses/party.h"
#include "game/eventFlag.h"
#include "game/Flagindecies.h"
#include "ui/font.h"
#include "lib/stringN64.h"
#include "port/enhance.h"   // PORT (N3, Q13)
#include "port/inv_sections.h"   // PORT (U98)
#include "port/shop_equip.h"   // PORT (U99)
#include "port/shop_switch.h"   // PORT (U114)

#define PORT_EQUIP_HINT_RIGHT 238   // PORT: where the hint under the party list ends (Jeremy, 2026-12-14: 8 further
                                    // left, the page's Details 6 further right: make_titles.py)
#define PORT_EQUIP_HINT_Y 206       // PORT (Jeremy, 2026-12-14): its top, clear of the page's ragged edge (was 209)

#define INV_TREASURE 1
#define ITEM_MAX 99                // the most of one item the party can hold
#define HINT_X 23
#define HINT_Y 70

// "%ld", the format for the party's gold after a purchase.
// PORT: our own copy (was an asm label for the ROM's copy, which sits after the file's vtable).
static const char sBarterGoldFormat[] = "%d";

// Leaving: free the other side's inventory.
WidgetBarter::~WidgetBarter() {
    PauseVars* pause = &gGlobals.pause;
    if (pause->shopInv) {
        delete pause->shopInv;
        pause->shopInv = NULL;
    }
}

// The screen for merchant merchantID (0xFFFF: treasure); shop is the party's list.
WidgetBarter::WidgetBarter(WidgetTrainShop* shop, ItemID merchantID) : WidgetMenu() {
    this->partyList = (WidgetInvShop*)shop;
    this->partyPicker = gPartyPicker;
    this->itemWidget = NULL;
    this->description = NULL;
    this->varU16 = merchantID;
    if (this->varU16 == 0xFFFF) {
        this->invType = INV_TREASURE;
        gBarterFloat = 0.0f;
    } else {
        this->invType = 0;
        EntityRAM* merchant = &gEntityDB->entities[GETINDEX(this->varU16)];
        gBarterFloat = PARTY->Barter(merchant->stats[STAT_INT], merchant->Skills[SKILL_Merchant]);
    }
    // PORT (U98, Q89): the party's list was made before this shop's prices: with INVENTORY SECTIONS made again, so the
    // key items this shop refuses are the ones left out
    if (Port_InvSectionsOn() && this->partyList) {
        if (this->invType == 0) this->partyList->PortOwnerTabs();   // PORT (U101): a shop's: by who has it (rebuilds)
        else this->partyList->PortRebuild();
    }
    WidgetBorg8* shadow = WidgetB8(BORG8_BarterBGShadow);
    shadow->SetCoords(20, 62);
    shadow->SetCoords(5, 60);
    this->Link(shadow);
    this->background = WidgetB8(BORG8_BarterBG);
    this->background->SetCoords(20, 62);
    this->background->SetCoords(0, 58);
    this->Link(this->background);
    WidgetBorg8* title;
    if (this->invType == INV_TREASURE) title = WidgetB8(BORG8_TitleTreasure);
    else title = WidgetB8(BORG8_TitleBuy);
    title->SetCoords(90 - (title->GetWidth() >> 1), 85 - title->GetHeight());
    this->Link(title);
    this->itemWidget = new WidgetInvShop(gGlobals.pause.shopInv, NULL);
    this->itemWidget->SetCoords(20, 88);
    this->Link(this->itemWidget);
    this->goldText = new WidgetClipText(NULL, 10);
    this->goldText->SetColor(COLOR_RED1);
    this->goldText->SetCoords(30, 169);
    this->Link(this->goldText);
    this->portNote = new WidgetClipText(NULL, 32);   // PORT (N3, Q13): the haggle, under the value (" " when none)
    this->portNote->SetColor(COLOR_RED1);
    this->portNote->SetCoords(30, 178);
    this->Link(this->portNote);
    // PORT (U99, Q90): "EQUIP" and the Z button under the party's list while its highlighted pack row could be put on
    // the member shown (port/shop_equip.h), left of the page's painted DETAILS, in its brown
    this->portEquipHint = new WidgetClipText(NULL, 16);
    this->portEquipHint->SetColor(127, 71, 61, 255);
    this->portEquipHint->SetCoords(190, PORT_EQUIP_HINT_Y);
    this->Link(this->portEquipHint);
    this->itemWidget->boundX0 = 20;
    this->itemWidget->boundX1 = 157;
    this->itemWidget->boundY0 = 88;
    this->itemWidget->boundY1 = 166;
    // start on the other side's list, or on the party's if that one is empty
    if (this->itemWidget->scrollMenu->AFunc()) {
        this->description = this->itemWidget;
        this->itemWidget->scrollMenu->SetColors(COLOR_BROWN2, COLOR_PORT_SELECT, 20);
        this->partyList->scrollMenu->SetColors(COLOR_RED1, COLOR_RED1, 1);
    } else {
        this->description = this->partyList;
        this->itemWidget->scrollMenu->SetColors(COLOR_RED1, COLOR_RED1, 1);
        this->partyList->scrollMenu->SetColors(COLOR_BROWN2, COLOR_PORT_SELECT, 20);
    }
    if (this->invType == INV_TREASURE && gGlobals.pause.moneypile)
        PLAYSFX(BORG12_CoinJingle, 0, gGlobals.VolSFX, 300, 60);
    UpdateGoldText();
    this->itemWidget->Tick();
    this->itemWidget->scrollMenu->Update();
    this->itemWidget->SetArrows();
}

// The line under the lists: the gold found, or the highlighted item's value.
void WidgetBarter::UpdateGoldText() {
    BaseWidget* item = this->description->scrollMenu->AFunc();
    this->partyPicker = gPartyPicker;
    if (this->invType == INV_TREASURE) {
        Gsprintf(Cstring(FoundXGold), gGlobals.pause.moneypile);
        Utilities::ChangeWidgetText(this->goldText, gGlobals.text, true);
    } else if (item) {
        s32 price = this->description->GetGoldPrice(item->varU16);
        // PORT (N3, Q13): the text's buffer grown to fit (the ROM wrote "Value: %lu" into the 10 bytes the widget was
        // made with: up to 13 with a five-figure price, saved by the heap's 8-byte rounding), and the haggle's line
        sprintf(gGlobals.text, Cstring(ItemGoldValue), price);
        Utilities::ChangeWidgetText(this->goldText, gGlobals.text, true);
        Utilities::ChangeWidgetText(this->portNote, (char*)Port_PriceDetailsNote(this->description == this->partyList), true);
    } else {
        sprintf(Utilities::GetWidgetText(this->goldText), " ");
        Utilities::ChangeWidgetText(this->portNote, (char*)" ", true);
    }
    PortHintRefresh();   // PORT (U99)
}

// Drawn in the narrow font.
Gfx* WidgetBarter::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    SlimFont;
    // PORT (Jeremy, 2026-12-14: the Z after Appraise was grey): the button labels drawn here in the page's brown, as
    // the tabs' are (InvShop)
    Port_ButtonIconTintScope tint(127, 71, 61);
    Gfx* ret = RenderChildren(g, x0, y0, x1, y1);
    NormalFont;
    return ret;
}

// Runs the children in the slim font.
// PORT (U99): the hint under the party list, set again when what it says changes (Jeremy, 2026-12-14: Appraise
// didn't show as the shop opened: its tabs, which it asks about, are made after the first value line)
void WidgetBarter::PortHintRefresh() {
    if (!this->portEquipHint) return;
    const char* want = Port_ShopEquipHint();
    if (strcmp(Utilities::GetWidgetText(this->portEquipHint), want) == 0) return;
    Utilities::ChangeWidgetText(this->portEquipHint, (char*)want, true);
    // (Jeremy, 2026-12-12: APPRAISE ran into the page's painted DETAILS) its right edge just left of DETAILS
    this->portEquipHint->SetCoords(PORT_EQUIP_HINT_RIGHT - (s16)this->portEquipHint->GetWidth(), PORT_EQUIP_HINT_Y);
}

u8 WidgetBarter::Tick() {
    SlimFont;
    PortHintRefresh();
    u8 state = TickChildren();
    NormalFont;
    return state;
}

// (Not called.)
u32 Barter_Unused0() {
    return 0;
}

// The lists changed: refill them and colour the chosen one.
void WidgetBarter::m80044a94() {
    this->partyPicker = gPartyPicker;
    if (this->invType == INV_TREASURE) {
        this->itemWidget->InitMenu();
        if (this->description == this->itemWidget && this->description->scrollMenu->AFunc() == NULL)
            this->RightFunc();   // the treasure is all taken: go to the party's list
    }
    this->partyList->InitMenu();
    if (this->description == this->itemWidget) {
        this->itemWidget->scrollMenu->SetColors(COLOR_BROWN2, COLOR_PORT_SELECT, 20);
        this->partyList->scrollMenu->SetColors(COLOR_RED1, COLOR_RED1, 1);
    } else {
        this->itemWidget->scrollMenu->SetColors(COLOR_RED1, COLOR_RED1, 1);
        this->partyList->scrollMenu->SetColors(COLOR_BROWN2, COLOR_PORT_SELECT, 20);
    }
}

// The widget kind for the handler: a plain menu part.
u32 WidgetBarter::GetNumber() {
    return WidgetN_Other;
}

// Up: move in the shown list and update the gold line.
BaseWidget* WidgetBarter::UpFunc() {
    this->description->scrollMenu->UpFunc();
    UpdateGoldText();
    return NULL;
}

// Down: move in the shown list and update the gold line.
BaseWidget* WidgetBarter::DownFunc() {
    this->description->scrollMenu->DownFunc();
    UpdateGoldText();
    return NULL;
}

// Left: the other side's list (if it has anything).
BaseWidget* WidgetBarter::LeftFunc() {
    if (this->itemWidget->scrollMenu->AFunc() == NULL) return NULL;
    this->description = this->itemWidget;
    this->itemWidget->scrollMenu->SetColors(COLOR_BROWN2, COLOR_PORT_SELECT, 20);
    this->partyList->scrollMenu->SetColors(COLOR_RED1, COLOR_RED1, 1);
    UpdateGoldText();
    return NULL;
}

// Right: the party's list.
BaseWidget* WidgetBarter::RightFunc() {
    this->description = this->partyList;
    this->itemWidget->scrollMenu->SetColors(COLOR_RED1, COLOR_RED1, 1);
    this->partyList->scrollMenu->SetColors(COLOR_BROWN2, COLOR_PORT_SELECT, 20);
    UpdateGoldText();
    return NULL;
}

// "Yes, leave them": close the pause menu.
BaseWidget* WidgetBarter_ACallback(BaseWidget* w0, BaseWidget* w1) {
    setGlobalsPointer(w1);
    return NULL;
}

// B: leave (returns this: close). At a treasure with items left: ask first (a
// key item can't be left behind).
BaseWidget* WidgetBarter::BFunc() {
    if ((this->invType ^ INV_TREASURE) != 0) return Port_ShopSwitchAsk() ? NULL : this;   // (xor: the ROM's test; PORT U114: his lessons too? ask)
    if (gGlobals.pause.shopInv->GetQuantity() == 0) return this;
    if (!gGlobals.pause.shopInv->HasNoKeyItem()) {
        TextPopup_New(Cstring(GetKeyItem), 155, 40, COLOR_WHITE, COLOR_DARKGRAY_T, true);
    } else {
        Color32 textColor;
        Color32 backColor;
        Color32_Set(&textColor, COLOR_WHITE);
        Color32_Set(&backColor, COLOR_TAN);
        N64strcpy(gGlobals.text, Cstring(LeaveItemsConfirm));
        WidgetChoiceDia* dia = new WidgetChoiceDia(2, gGlobals.text, 150, &textColor, &backColor, 0, 0, 0);
        WidgetClipText* yes = WClipTXT(Cstring(LeaveItemsYes));
        yes->AButtonFunc = WidgetBarter_ACallback;
        dia->AppendScrollMenu(yes);
        dia->AppendScrollMenu(WClipTXT(Cstring(LeaveItemsNo)));
        dia->Update();
        WHANDLE->AddWidget(dia);
    }
    return NULL;
}

// A: buy/take the highlighted item, or sell/drop it (via DollBarterConfirm).
BaseWidget* WidgetBarter::AFunc() {
    u32 price;
    ItemID* id;
    u32 have;
    u32 count;
    PartyInventory* inv;
    u32 isShop = this->invType == 0;
    u32 buying = this->description != this->partyList;
    BaseWidget* w = this->description->scrollMenu->AFunc();
    if (w == NULL) {
        ErrPopup(Cstring(LootNone));
        return NULL;
    } else {
        price = this->description->GetGoldPrice(w->varU16);
        if (buying) {
            if (isShop && PARTY->Gold < price) {
                ErrPopup(Cstring(CantAfford));
                return NULL;
            }
            id = (ItemID*)w->ZFunc();
            have = 0;
            inv = PARTY->Inventory;
            if (inv->HasItem(*id)) {
                have = inv->GetItemQuantity(inv->GetItemIndex(*id));
                if (have >= ITEM_MAX) {
                    ErrPopup(Cstring(ItemFull));
                    return NULL;
                }
            }
            count = 1;
            if (!isShop) {
                // treasure: take the whole pile (as far as there is room)
                count = w->BFunc()->varU16;
                if (ITEM_MAX - have < count) count = ITEM_MAX - have;
            }
            if (!inv->AddItem(*id, count)) {
                ErrPopup(Cstring(InventoryFull));
                return NULL;
            }
            this->partyList->AddItem(*id, count, 0xFF, NULL, 0);
            this->partyList->SortB();
            this->partyList->m8003d674(*id, 0xFF);
            this->partyList->Tick();
            this->partyList->scrollMenu->Update();
            if (!isShop) {
                gGlobals.pause.shopInv->IncItemQuantity(w->varU8, -count);
                this->itemWidget->SetHighlight(*id, count, 0xFF);
                this->itemWidget->Tick();
                this->itemWidget->scrollMenu->Update();
            }
            else PARTY->Gold -= price;
            if (ITEMIDTYPE(*id) == DB_POTION && !getEventFlag(FLAG_GotFirstPotion)) {
                // the first potion ever: explain how to drink one in combat
                setEventFlag(FLAG_GotFirstPotion, true);
                WHANDLE->AddWidget(new WidgetMenuPrompt(Cstring(PotionFirstPrompt), HINT_X, HINT_Y, COLOR_RED1));
            }
            m80044a94();
            UpdateGoldText();
            sprintf(Utilities::GetWidgetText(PauseSub->dollmenu->charStats_widget->GoldText), sBarterGoldFormat, PARTY->Gold);
            if (isShop) Port_ShopEquipAsk(*id);   // PORT (U99, Q90): gear the member shown can wear: equip it now?
        } else if (price < 2 || *(ItemID*)w->ZFunc() == 0x073A) {
            // selling (dropping at a treasure) the party's item
            // PORT (U13, sweep 3 C-05): nor Trahern's Sword (073A), which his quest needs back (dialogue 936; the
            // ROM sold it for 750 and the quest could no longer end)
            if (isShop) {
                ErrPopup(Cstring(MerchantRefuse));
                return NULL;
            } else {
                ErrPopup(Cstring(ItemCantDrop));
                // written this way to match the original: the barrier keeps this popup's call
                // apart (GCC would merge it with the shared one at the end)
                COMPILER_BARRIER();
            }
        } else if (w->AFunc() == NULL) {
            if (!isShop) price = 0;
            WHANDLE->AddWidget(new DollBarterConfirm(this->partyList, price));
        } else if (isShop) {
            ErrPopup(Cstring(UnequipToSell));
            return NULL;
        } else {
            ErrPopup(Cstring(UnequipToDrop));
            return NULL;
        }
    }
    return NULL;
}

// C-up: have the party appraise the other side's item.
BaseWidget* WidgetBarter::CUpFunc() {
    // PORT (U101, Q92): the party's side by owner: the next member's tab, or the pack's
    if (this->description == this->partyList && this->partyList->portTabs[0]) {
        this->partyList->PortSetSection((u8)((this->partyList->portSection + 1) % this->partyList->portTabsCount));
        this->partyList->Tick();
        this->partyList->scrollMenu->Update();
        m80044a94();
        UpdateGoldText();
        PLAYSFX(0x73D, 0, 1.0f, 30, 0);
        return NULL;
    }
    if (this->description != this->itemWidget) return NULL;
    if (this->invType == INV_TREASURE) return NULL;
    // PORT (U100, Q91; Jeremy: Y for the sections, as the inventory's; Appraise to Z, port/shop_equip.h): with the
    // shop's tabs, the next section
    if (this->itemWidget->portTabs[0]) {
        this->itemWidget->PortSetSection((u8)((this->itemWidget->portSection + 1) % this->itemWidget->portTabsCount));
        PortSectionShown();
        return NULL;
    }
    return PortAppraise();
}

// PORT (U100): the section shown changed (Y, a tab clicked): the value line and the highlight's follow-ups again.
void WidgetBarter::PortSectionShown() {
    this->itemWidget->Tick();
    this->itemWidget->scrollMenu->Update();
    m80044a94();
    UpdateGoldText();
    PLAYSFX(0x73D, 0, 1.0f, 30, 0);   // (the party page's lists' slide)
}

// The ROM's C-up: appraise the shop's highlighted item (PORT U100: Z on the shop's side with its tabs).
BaseWidget* WidgetBarter::PortAppraise() {
    if (this->description != this->itemWidget || this->invType == INV_TREASURE) return NULL;
    BaseWidget* w = this->description->scrollMenu->AFunc();
    if (w == NULL) return NULL;
    char* txt = PARTY->ApraisePrice(this->description->pricedItem, (u16)this->description->GetGoldPrice(w->varU16));
    ErrPopup(txt);
    return NULL;
}

// C-down: the highlighted item's details.
BaseWidget* WidgetBarter::CDownFunc() {
    this->description->CDownFunc();
    return NULL;
}
