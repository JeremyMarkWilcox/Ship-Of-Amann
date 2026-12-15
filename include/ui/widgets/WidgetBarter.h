// The barter (trading) menu.
// Code: src/ui/menus/shops/Barter.cpp, src/ui/menus/shops/BarterConfirm.cpp

#pragma once

#include "ui/widgets/Utilities.h"
#include "ui/widgets/WidgetTrainShop.h"

class WidgetBarter: public WidgetMenu{
    public:
    u8 partyPicker;
    WidgetInvShop *itemWidget;
    WidgetInvShop *partyList;   // the party's list (itemWidget is the other side's)
    WidgetInvShop *description;
    u8 invType;
    u8 pad8d[3];   // (unused: alignment)
    BaseWidget *background;
    WidgetClipText *goldText;
    u32 unused98;   // (no code we have reads or writes it, AFunc's ROM bytes included)
    WidgetClipText *portNote;   // PORT (N3, Q13): the haggle's line under the value (PRICE DETAILS)
    void PortHintRefresh();   // PORT: the hint below, when what it says changes
    WidgetClipText *portEquipHint = NULL;   // PORT (U99, Q90): "EQUIP" and Z under the party's list (port/shop_equip.h)
    WidgetBarter(WidgetTrainShop* shop, ItemID merchantID);
    ~WidgetBarter();
    void UpdateGoldText();
    Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);
    u8 Tick();
    void m80044a94();
    u32 GetNumber();
    BaseWidget* UpFunc();
    BaseWidget* DownFunc();
    BaseWidget* LeftFunc();
    BaseWidget* RightFunc();
    BaseWidget* BFunc();
    BaseWidget* AFunc();
    BaseWidget* CUpFunc();
    BaseWidget* PortAppraise();      // PORT (U100): the ROM's C-up (Z with the shop's tabs)
    void PortSectionShown();         // PORT (U100)
    BaseWidget* CDownFunc();
};

BaseWidget* WidgetBarter_ACallback(BaseWidget* w0, BaseWidget* w1);


class DollBarterConfirm: public WidgetMenu {
    public:
    WidgetInvShop* currShop;
    BaseWidget* bg;
    WidgetScrollMenu *scroll;
    int salePrice;
    u8 quant;
    DollBarterConfirm(WidgetInvShop *shop,u32 sellPrice);
    ~DollBarterConfirm();
    Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);
    u8 Tick();
    BaseWidget* UpFunc();
    BaseWidget* DownFunc();
    BaseWidget* AFunc();
    u32 GetNumber();
};

extern float gBarterFloat;