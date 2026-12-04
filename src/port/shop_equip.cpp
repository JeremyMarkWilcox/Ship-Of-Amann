// PORT (U99, Q90): equipping in a shop. See include/port/shop_equip.h.
#include "port/shop_equip.h"
#include "port/gear_compare.h"
#include "port/port_log.h"
#include "globals.h"
#include "gameclasses/party.h"
#include "gameclasses/IInventory.h"
#include "ui/widgets/PauseWidget.h"
#include "ui/widgets/DollMenu.h"
#include "ui/widgets/WidgetBarter.h"
#include "ui/widgets/WidgetTrainShop.h"
#include "ui/widgets/WidgetChoiceDia.h"
#include "ui/widgets/WidgetClipText.h"
#include "ui/widgets/textPopup.h"
#include "ui/widgets/handler.h"
#include "ui/widgets/Utilities.h"
#include "ui/font.h"
#include <cstdio>
#include <string>

namespace {
int sCount = 0;
u16 sAsked = 0;   // the item the question is about

bool GearType(u8 type) {
    return type == DB_WEAPON || type == DB_ARMOR || type == DB_SHIELD || type == DB_HELMET || type == DB_CLOAK ||
           type == DB_GLOVE || type == DB_RING || type == DB_WAND || type == DB_BELT || type == DB_BOOTS ||
           type == DB_AMULET;
}

WidgetBarter* Barter() {
    if (!BarterPauseState || !gGlobals.pause.BigAssMenu || !gGlobals.pause.BigAssMenu->substruct) return nullptr;
    WidgetDollMenu* doll = PauseSub->dollmenu;
    return doll ? doll->barter_widget : nullptr;
}

ItemInstance* PackItem(u16 id) {
    if (!PARTY || !PARTY->Inventory->HasItem(id)) return nullptr;
    Inventory_item* at = PARTY->Inventory->GetItemEntry(PARTY->Inventory->GetItemIndex(id));
    return at ? &at->base : nullptr;
}

BaseWidget* Equip(BaseWidget*, BaseWidget*) {
    Port_Log("shop equip: EQUIP chosen for %04X", sAsked);
    Port_ShopEquip(sAsked);
    return NULL;
}
BaseWidget* Keep(BaseWidget*, BaseWidget*) {
    Port_Log("shop equip: kept in the pack (%04X)", sAsked);
    return NULL;
}
} // namespace

bool Port_ShopEquipOffer(u16 id) {
    if (!PARTY || gPartyPicker >= PARTY->PartySize || !GearType(ITEMIDTYPE(id))) return false;
    CharSheet* c = PARTY->Members[gPartyPicker];
    ItemInstance* item = PackItem(id);
    char buf[64];
    return c && item && !Port_GearWhyNot(c, item, buf);
}

bool Port_ShopEquip(u16 id) {
    WidgetBarter* barter = Barter();
    if (!barter || !PARTY) return false;
    u8 member = gPartyPicker;
    CharSheet* c = PARTY->Members[member];
    ItemInstance* item = PackItem(id);
    if (!c || !item) return false;
    char why[64];
    if (!GearType(ITEMIDTYPE(id)) || Port_GearWhyNot(c, item, why)) {
        if (!GearType(ITEMIDTYPE(id))) snprintf(why, sizeof why, "That can't be worn.");
        std::string text = std::string(c->name) + ": " + why;
        ErrPopup(text.c_str());
        Port_Log("shop equip: %04X not on member %d: %s", id, member, why);
        return false;
    }
    ItemID replaced = 0;
    u8 err = PARTY->GetEquipError(member, (char)PARTY->Inventory->GetItemIndex(id), &replaced);
    if (err) {
        ErrPopup(equip_error_labels[err]);
        Port_Log("shop equip: %04X not on member %d: the game's error %d", id, member, err);
        return false;
    }
    // the party's list as the party page's A does it (InvShopControl.cpp): one off the pack's row, what came off into
    // the pack, the new one on the member
    WidgetInvShop* list = barter->partyList;
    list->SetHighlight(id, 1, 0xFF);
    if (replaced) {
        list->AddItem(replaced, 1, 0xFF, __FILE__, __LINE__);
        list->SetHighlight(replaced, 1, member);
    }
    list->AddItem(id, 1, member, __FILE__, __LINE__);
    list->SortB();
    list->Tick();
    list->scrollMenu->Update();
    PauseSub->dollmenu->charStats_widget->Update(c);
    barter->m80044a94();
    barter->UpdateGoldText();
    sCount++;
    Port_Log("shop equip: %04X on member %d (%s)%s%04X", id, member, c->name, replaced ? ", into the pack " : "",
             (unsigned)replaced);
    return true;
}

void Port_ShopEquipAsk(u16 id) {
    if (!Port_ShopEquipOffer(id)) return;
    sAsked = id;
    CharSheet* c = PARTY->Members[gPartyPicker];
    ItemInstance* item = PackItem(id);
    std::string text = std::string("Equip the ") + item->name + "\non " + c->name + "?";
    Port_Log("shop equip: asking about %04X for member %d", id, gPartyPicker);
    Color32 textColor;
    Color32 backColor;
    Color32_Set(&textColor, COLOR_WHITE);
    Color32_Set(&backColor, COLOR_TAN);   // (the shops' question boxes)
    int widest = 0;   // (as Quit Game's box, Q43: the lines and the choices centred as blocks)
    for (size_t at = 0, end; at <= text.size(); at = end + 1) {
        end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        int w = Font::GetWidth(gGlobals.scene.font, text.substr(at, end - at).c_str());
        if (w > widest) widest = w;
    }
    int width = widest + 8 < 150 ? 150 : widest + 8;
    WidgetChoiceDia* box = new WidgetChoiceDia(2, (char*)text.c_str(), width, &textColor, &backColor, 1, 4, 6);   // (B: keep)
    BaseWidget* yes = WClipTXTSafe("Equip");
    yes->AButtonFunc = Equip;
    box->AppendScrollMenu(yes);
    BaseWidget* no = WClipTXTSafe("Keep it");
    no->AButtonFunc = Keep;
    box->AppendScrollMenu(no);
    box->Update();
    if (box->TextWidget) Utilities::MoveWidget(box->TextWidget, (width - widest) / 2, 0);
    int choices = Font::GetWidth(gGlobals.scene.font, "Keep it");
    Utilities::MoveWidget(box->scrollMenu, (width - choices) / 2, 0);
    WHANDLE->AddWidget(box);
}

void Port_ShopEquipZ() {
    WidgetBarter* barter = Barter();
    if (!barter) return;
    // (U100, Q91) the shop's side: with its section tabs Y is theirs, so Appraise (the ROM's C-up) is Z there
    if (barter->description == barter->itemWidget) {
        if (barter->itemWidget->portTabs[0]) barter->PortAppraise();
        return;
    }
    if (barter->description != barter->partyList) return;
    BaseWidget* row = barter->partyList->scrollMenu->AFunc();
    if (!row || row->AFunc()) return;   // (none, or worn: nothing)
    Port_ShopEquip(((ItemInstance*)row->ZFunc())->id);
}

const char* Port_ShopEquipHint() {
    WidgetBarter* barter = Barter();
    if (!barter || barter->invType != 0) return " ";
    // (U100) the shop's side with its tabs: Appraise is Z there
    if (barter->description == barter->itemWidget)
        return barter->itemWidget->portTabs[0] && barter->itemWidget->scrollMenu->AFunc() ? "APPRAISE \x87" : " ";
    if (barter->description != barter->partyList) return " ";
    BaseWidget* row = barter->partyList->scrollMenu->AFunc();
    if (!row || row->AFunc() || !Port_ShopEquipOffer(((ItemInstance*)row->ZFunc())->id)) return " ";
    return "EQUIP \x87";
}

int Port_ShopEquipCount() { return sCount; }
