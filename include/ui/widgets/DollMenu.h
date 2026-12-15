// The doll menu (party screen): portraits, equipment, spells and lists.
// Code: src/ui/menus/party/MenuSpells.cpp, src/ui/menus/party/DollMenuControl.cpp, src/ui/menus/party/DollMenuLists.cpp, src/ui/menus/party/DollEquipMenu.cpp, src/ui/menus/shops/SpellEntry.cpp, src/ui/menus/party/DollMenu.cpp

#pragma once

#include "ui/widgets/WidgetMenu.h"
#include "ui/widgets/WidgetClipText.h"
#include "ui/widgets/WidgetBorg8.h"
#include "ui/widgets/WidgetTrainShop.h"
#include "gameclasses/party.h"
#include "ui/GuiAnimation.h"
#include "ui/menuImages.h"

// Forward declarations: these types are used below before their definitions.
class WidgetBarter;

class DollMenuPortraits: public WidgetMenu{
    public:
    u8 partySize;
    u8 selectedMember;
    WidgetBorg8* portraits[4];
    WidgetClipText* names[4];
    s16 Ws[4];   // (Ws before Hs: SetHeight reads 0xA8, SetWidth 0xA0)
    s16 Hs[4];
    WidgetBorg8* aspectIcon;
    WidgetBorg8* schoolIcon;
    GuiAnimationManager aniManage; // constructed as GuiAnimationManager(22) (the old compiler has no default values here)
    DollMenuPortraits(Party *party,u8 size,u8 selected);
    ~DollMenuPortraits();
    u32 AnimationCount();
    void SchoolAspectIcons(u8 dir);
    void PortJumpTo(u8 member);   // PORT (Jeremy, 2026-12-14): straight to a member, every portrait in one slide
    Gfx* Render(Gfx*g,s16 x0,s16 y0,s16 x1,s16 y1);
    u8 Tick();
};

class WidgetHealthGold: public WidgetMenu{
    public:
    WidgetClipText* LevelText;
    WidgetClipText* GoldText;
    WidgetClipText* CurrHPText;
    WidgetClipText* MaxHPText;
    WidgetBorg8* HPBar;
    GuiAnimationManager aniManage; // constructed as GuiAnimationManager(7) (the old compiler has no default values here)
    s16 HpPercent;
    WidgetBorg8* portStamina;   // PORT (N6): the stamina slice over the bar's right end (BATTLE INFO)
    WidgetBorg8* portHpIcon;    // PORT: a mod's mark at the rope's HitPoints end (Jeremy's red potion), or NULL
    WidgetBorg8* portStamIcon;  // PORT: and at its Stamina end (his green potion), or NULL
    WidgetBorg8* portRingIcon;  // PORT: and at the split, in the notch's place (his iron ring; BATTLE INFO), or NULL
    s32 portShownHp;            // PORT: the HP the numbers and rope show (a change since: Update again)
    WidgetBorg8* portRingBroken;   // PORT: his broken ring, at the HitPoints' end when no Stamina is left, or NULL
    CharSheet* portChara;       // PORT (N6): whose bar it is
    WidgetHealthGold(CharSheet* chara);
    ~WidgetHealthGold();
    void Update(CharSheet* chara);
    u8 Tick();
    Gfx* Render(Gfx*g,s16 x0,s16 y0,s16 x1,s16 y1);
    u32 GetAnimationCount();
};

class DollEquipmentMenu: public WidgetMenu{
    public:
    GuiAnimationManager aniManage; // the icons' fades; constructed as GuiAnimationManager(30) (the old compiler has no default values here)
    u32 unused8c;   // (no code we have reads or writes it)
    WidgetBorg8* icons[15];
    ItemID icon_item_ids[15];
    DollEquipmentMenu(CharSheet* chara);
    ~DollEquipmentMenu();
    void GetSlotIcons(CharSheet* chara);
    void GetSlotIcon(u32 slot, ItemID id);
    ItemID GetEntityItemId(CharSheet *chara, u32 slot);
    void SetSlotCoords(u32 slot, BaseWidget *w);
    u8 Tick();
    u32 unkGetter();
};

class DollMenuLists: public WidgetMenu{
    public:
    WidgetTrainShop* menus[4];
    WidgetTrainShop* oldList;   // the list that slid out
    u8 menuIndex;
    u8 partyPicker;
    u8 menuCount;
    WidgetInvShop* invMenu;
    WidgetSpellTrain* spellMenu;
    WidgetSkillTrain* skillMenu;
    WidgetStatTrain* statMenu;
    WidgetBorg8* background;
    WidgetClipText* expCost;
    WidgetClipText* expRemain;
    GuiAnimationManager slides; // constructed as GuiAnimationManager(8) (the old compiler has no default values here)
    DollMenuLists(DollEquipmentMenu *menu, u8 sel);
    ~DollMenuLists();
    void InitMenu(DollEquipmentMenu *menu, u8 sel);
    Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);
    u8 Tick();
    u32 m80038bc0();
    void UpdateMenus(u8 member);
    void LRToggle(u8 dir);
    void ShowEXPCosts();
    u32 GetNumber();
    BaseWidget* UpFunc();
    BaseWidget* DownFunc();
    BaseWidget* LeftFunc();
    BaseWidget* RightFunc();
    BaseWidget* AFunc();
    BaseWidget* CDownFunc();
};
class WidgetSpellEntry:public BaseWidget{
    public:
    SpellInstance* spell;
    WidgetBorg8* aspectIcon;
    WidgetBorg8* SchoolIcon;
    WidgetBorg8* SpellIcon;
    WidgetClipText* SpelllRank;
    WidgetClipText* SpellName;
    s16 nameX0, nameX1; // the name's x bounds (s16: read back with lh)
    WidgetSpellEntry(SpellInstance* spell);
    ~WidgetSpellEntry();
    u8 Tick();
    u16 GetWidth();
    u16 GetHeight();
    Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);
    BaseWidget* AFunc();
    u32 GetNumber();
};

class WidgetMenuSpells: public WidgetMenu{
    public:
    WidgetTrainShop* SpellSkills[2];
    u8 selected;
    u8 partyPicker;
    u8 count;
    WidgetTrainShop* spells;
    WidgetTrainShop* skills;
    GuiAnimationManager aniHandle; // constructed as GuiAnimationManager(4) (the old compiler has no default values here)
    WidgetBorg8* background;
    WidgetClipText* goldCost;
    WidgetClipText* expCost;
    u32 unusedAC;   // (no code we have reads or writes it)
    WidgetClipText* expRemain;
    DollMenuLists* lists;
    WidgetMenuSpells(DollMenuLists* lists, u8 sel);
    ~WidgetMenuSpells();
    void InitMenu(DollMenuLists* list, u8 sel);
    void GetPrices();
    void PortFadeLessons();   // PORT (U113): the trainer's rows the member can't buy faded
    Gfx * Render(Gfx *g,s16 x0,s16 y0,s16 x1,s16 y1);
    u8 Tick();
    u32 isAnimating();
    void setPartyPicker();
    void DHorizontal(u8 dir);
    BaseWidget* SetHighlight();
    u32 GetNumber();
    BaseWidget* UpFunc();
    BaseWidget* DownFunc();
    BaseWidget* LeftFunc();
    BaseWidget* RightFunc();
    BaseWidget* AFunc();
    BaseWidget* CDownFunc();   // (the ROM's vtable has it in the C-down slot)
};

class WidgetDollMenu: public WidgetMenu {
    public:
    DollMenuPortraits* portraits;
    WidgetHealthGold* charStats_widget;
    DollEquipmentMenu* itemslots_widget;
    DollMenuLists* lists;
    WidgetMenuSpells* spells_widget;
    WidgetBarter* barter_widget;
    WidgetBorg8* portPageArrows = nullptr;   // PORT (U46c): the page arrows (the mouse's targets), and both or the left only
    bool portPageArrowsBoth = false;
    WidgetBorg8* portPageArrowR = nullptr;   // PORT (2026-12-15): with a mod's halves, the right one (the left: above)
    WidgetDollMenu(u8 unused, u8 list);
    ~WidgetDollMenu();
    u32 InitMenu(u8 unused, u8 list);   // list: which list to show first
    bool IsAnimated();
    void CHorizontal(u8 dir);
    void PortSelectMember(u8 member);   // PORT: a portrait clicked: that member at once (PortJumpTo)
    void PortMemberChanged();           // PORT: the rest of the page follows gPartyPicker (CHorizontal's tail)
    Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);
    u8 Tick();
    u32 GetNumber();
    BaseWidget* UpFunc();
    BaseWidget* DownFunc();
    BaseWidget* LeftFunc();
    BaseWidget* RightFunc();
    BaseWidget* AFunc();
    BaseWidget* BFunc();
    BaseWidget* CUpFunc();
    BaseWidget* CDownFunc();
    BaseWidget* StartFunc();
    BaseWidget* CRightFunc();
    BaseWidget* CLeftFunc();
};