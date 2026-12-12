// Shops and trainers: buying items, training skills, spells and stats.
// Code: src/ui/menus/shops/InvShop.cpp, src/ui/menus/shops/SkillTrain.cpp, src/ui/menus/shops/SpellTrain.cpp, src/ui/menus/shops/StatTrain.cpp, src/ui/menus/shops/SkillInfo.cpp, src/ui/menus/shops/SMIItem.cpp

#pragma once

#include "ui/widgets/WidgetMenu.h"
#include "ui/widgets/WidgetScrollArrows.h"
#include "ui/widgets/WidgetClipText.h"
#include "ui/widgets/WidgetScrollMenu.h"
#include "gameclasses/entity.h"
class IInventory;
class WidgetBorg8;


class WidgetTrainShop : public WidgetMenu{
    public:
    BaseWidget *TitleWidget;
    WidgetFastScrollMenu *scrollMenu;
    WidgetScrollArrows* arrows;
    u8 partyPicker;
    WidgetTrainShop(u8 unused = 18);   // every caller in the ROM passes 18; the constructor ignores it
    BaseWidget* SetHighlight(u16 id);
    BaseWidget* UpFunc();
    BaseWidget* DownFunc();
    u8 Tick();
    void SetArrows();
    u32 GetNumber() { return WidgetN_Other; }
    // PORT: pure virtual: in the ROM, WidgetTrainShop's vtable (0x800CF490) points all six at __pure_virtual;
    // WidgetInvShop, WidgetSkillTrain and WidgetSpellTrain supply them.
    virtual void InitMenu() = 0;
    virtual u32 unk() = 0;
    virtual void Confirm(u16,u16) = 0;
    virtual void Purchase(u16,u8) = 0;
    virtual u32 GetGoldPrice(u16) = 0;
    virtual s32 GetExpPrice(u16) = 0;
    // PORT (U98d-U102): a list's section tabs, over its title or under its panel (the inventory's, a shop's lists, the
    // skills'): "(Y)" then the sections' names, the one shown lit; Y (C-up) or a click shows another (PortSetSection,
    // which calls the list's PortSectionChanged for its rows)
    u8 portSection = 0;      // the section shown (0 ALL: everything)
    WidgetClipText* portTabs[6] = {};   // the tabs (none: no tabs)
    WidgetClipText* portTabsHint = NULL;   // the C-up button's icon before them
    u8 portTabsCount = 0;    // how many tabs
    s16 portTabsCX = 70, portTabsY = 78;   // the row's centre (from posX) and its y
    s16 portTabsLeft = -32768, portTabsMaxW = 136;   // where the row may start (from posX), its widest
    s16 portTabsWidth = 0;
    float portTabsScale = 1.0f;
    void PortSetSection(u8 section);
    virtual void PortSectionChanged() {}
    // PORT (U113, Q95): at a trainer, why the member can't buy lesson `id` from a teacher of `teacherLV` (the game's own
    // refusals, as Confirm makes them, in a few words), or NULL when they can (as far as the costs: those show)
    virtual const char* PortWhyNot(u16 id, u16 teacherLV) { return NULL; }
    void PortMakeTabs(u8 count, s16 cx, s16 y, const char* const* labels = NULL);
    void PortTabsLook();
    void PortTabsPlace();
};
//Widget for Inventory item entry
class SMIItem:public BaseWidget{
    public:
    ItemInstance* item;
    u8 quantity;
    u8 userIndex;
    u16 pad82;   // (alignment)
    WidgetBorg8* userPortrait;
    WidgetBorg8* ItemIcon;
    WidgetClipText* QuantityText;
    WidgetClipText* ItemName;
    s16 nameX; // x of ItemName (read back signed)
    u16 unkX; //set during Tick(), but not read?
    SMIItem(ItemInstance *item, u8 quantity, u8 owner);
    ~SMIItem();
    Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);
    u8 Tick();
    u16 GetWidth();
    u16 GetHeight();
    BaseWidget* AFunc();
    BaseWidget* BFunc();
    BaseWidget* ZFunc();
    u32 GetNumber();
};

class WidgetInvShop: public WidgetTrainShop{
    public:
    ItemInstance* pricedItem;
    IInventory* inventory;
    class DollEquipmentMenu* dollMenu;
    u16 inventorySize;
    u16 pad9a;   // (alignment)
    WidgetInvShop(IInventory* inv, class DollEquipmentMenu* doll, u8 portSection = 0);
    void PortRebuild();      // PORT (U98): the rows made again from the party and the inventory
    bool PortShows(ItemInstance* item, u8 owner);   // PORT (U98): does this list show the item? (owner: 0xFF the pack)
    bool portByOwner = false;   // PORT (U101): a shop's party list by owner: portSection a member (or past them: the pack)
    void PortOwnerTabs();
    void PortSectionChanged();   // PORT (U98d): the rows for the section now shown
    ~WidgetInvShop();
    void InitMenu();
    u32 unk();
    Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);
    u8 Tick();
    void Confirm(u16 a, u16 b);
    void Purchase(u16 a, u8 b);
    s32 GetExpPrice(u16 x);
    u32 GetGoldPrice(u16 index);
    u8 SetHighlight(ItemID id, u8 quantity, u8 owner);
    bool TakeItem(u8 quantity);
    bool NewItem(ItemInstance* item, u8 quantity, u8 owner);
    bool AddItem(u16 id, u8 quantity, u8 owner, const char* script, u16 line);
    void SortA();
    void SortB();
    bool m8003d674(u16 id, u8 owner);
    u32 GetNumber();
    BaseWidget* AFunc();
    BaseWidget* CDownFunc();
};
extern u32 UINT_800ed580;

class WidgetSkillTrain:public WidgetTrainShop{
    public:
    u32 isTraining;
    WidgetSkillTrain(bool istrainer);
    void InitMenu();
    ~WidgetSkillTrain();
    u32 unk();
    Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);
    u8 Tick();
    BaseWidget* AFunc();
    BaseWidget* CDownFunc();
    u32 GetGoldPrice(u16 id);
    s32 GetExpPrice(u16 id);
    void Purchase(u16 id, u8 member);
    void Confirm(u16 id, u16 teacherLV);
    u32 GetNumber();
    void PortSectionChanged();   // PORT (U102): ALL, COMBAT or OTHER (both the member's list and the trainer's)
    const char* PortWhyNot(u16 id, u16 teacherLV);   // PORT (U113)
};

class WidgetSkillInfo: public BaseWidget{
    public:
    CharSkills* skills;
    WidgetBorg8* skillIcon;
    WidgetClipText* skillVal;
    WidgetClipText* skillMod;
    WidgetClipText* skillText;
    s16 nameX0, nameX1; // the name's x bounds (s16: read back with lh)
    WidgetSkillInfo(CharSkills *sk,u16 subtype,u8 type);
    ~WidgetSkillInfo();
    Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);
    u8 Tick();
    u16 GetWidth();
    u16 GetHeight();
    BaseWidget* AFunc();
    u32 GetNumber();
};

void get_crafting_menu(BaseWidget *w,u16 sk,u8 val);
BaseWidget* passto_makePotionMenu(BaseWidget *w0, BaseWidget *w1);
BaseWidget* passto_makeHealerMenu(BaseWidget *w0, BaseWidget *w1);
BaseWidget* passto_makeArmorMenu(BaseWidget *w0, BaseWidget *w1);

BaseWidget* WST_AButtonFunc(BaseWidget* w0, BaseWidget* yes);

class WidgetSpellTrain: public WidgetTrainShop{
    public:
    u32 isTraining;
    WidgetSpellTrain(bool hideTitle);
    ~WidgetSpellTrain();
    void InitMenu();
    u32 unk();
    Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);
    u8 Tick();
    BaseWidget* AFunc();
    BaseWidget* CDownFunc();
    u32 GetGoldPrice(u16 id);
    s32 GetExpPrice(u16 id);
    void Purchase(u16 id, u8 slotIndex);
    void Confirm(u16 id, u16 teacherLV);
    u32 GetNumber();
    const char* PortWhyNot(u16 id, u16 teacherLV);   // PORT (U113)
};
bool shopkeepNotOriana();


class WidgetStatTrain: public WidgetTrainShop{
    public:
    WidgetClipText* expToSpendT;
    WidgetClipText* expSpending;
    WidgetClipText* expRemaining;
    WidgetClipText* expTotal;
    WidgetClipText* expPrice;
    WidgetClipText* expTNL;
    WidgetStatTrain();
    ~WidgetStatTrain();
    void InitMenu();
    u32 unk();
    Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);
    u8 Tick();
    u32 GetNumber();
    void Confirm(u16 x, u16 y);
    void Purchase(u16 unused, u8 statInd);
    s32 GetExpPrice(u16 x);
    u32 GetGoldPrice(u16 x);
    BaseWidget* AFunc();
    BaseWidget* CDownFunc();
};

class SMStatItem:public BaseWidget{
    public:
    CharStats_s* stats;
    BaseWidget* icon;   // (never set: always NULL)
    WidgetClipText* baseLevel;
    WidgetClipText* modDiff;
    WidgetClipText* statName;
    s16 nameX0, nameX1; // the name's x bounds (s16: read back with lh)
    SMStatItem(CharStats_s *pStats,u16 statInd);
    ~SMStatItem();
    Gfx* Render(Gfx*g,s16 x0,s16 y0, s16 x1, s16 y1);
    u8 Tick();
    u16 GetWidth();
    u16 GetHeight();
    BaseWidget* AFunc();
    u32 GetNumber();
};

extern u8 gPartyPicker;