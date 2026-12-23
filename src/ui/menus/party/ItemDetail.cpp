// =============================================================================
// Menus: the item details popup (WidgetItemDetail)
//
// C-down on an item, spell, stat or skill opens this panel on the left side of
// the pause menu: the name and icon, then a description from the ROM's text
// blocks (potions, items, spells, stats, skills) or, for weapons, armor and
// gear, their numbers (damage, protection, strength needed, magic,
// enchantment, resistance). For armor it also compares the party member's
// defence and protection with and without it. The panel fades in and out and
// closes when C-down is let go.
//
// Used by: the party menu lists (C-down), the shops, the crafting menus.
//
// ROM: 0x33370-0x357D0 (Rev 1), yaml piece widget/ItemDetail.
// All 29 functions are C++.
// =============================================================================
// BUILD: widget/ItemDetail 33370   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/widgets/ItemDetails.h"
#include "ui/widgets/WidgetBorg8.h"
#include "ui/widgets/Utilities.h"
#include "data/itemDB.h"
#include "gameclasses/itemInstances.h"
#include "gameclasses/spells.h"
#include "gameclasses/entity.h"
#include "gameclasses/party.h"
#include "ui/menuImages.h"
#include "game/romstring.h"
#include "gameclasses/CharStats.h"
#include "port/skill_details.h"   // PORT (N4, Q14)
#include "port/battle_info.h"   // PORT (N6)
#include "combat/CombatStruct.h"
#include "engine/Controller.h"
#include "ui/font.h"
#include "lib/stringN64.h"
#include "port/rom_offsets.h"   // PORT: ROM positions as offsets
#include "port/pad.h"   // PORT (Q41): the right mouse button

#define DETAIL_RIGHT 149           // the right edge of the panel's text
#define DETAIL_TOP 70              // where the first line goes
#define DETAIL_FOOTER 187          // where footer lines (wizard rank, ingredient) go
#define SFX_DETAIL_OPEN 0x74D
#define SFX_DETAIL_CLOSE 0x74E

// The ROM's text blocks with the descriptions.
static u8* const itemdetails_ROM_START = ROM_PTR(u8, itemdetails_ROM_START_OFFSET);   // items and scrolls  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC
static u8* const itemdetails_ROM_END = ROM_PTR(u8, itemdetails_ROM_END_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC
static u8* const potiondetails_ROM_START = ROM_PTR(u8, potiondetails_ROM_START_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC
static u8* const potiondetails_ROM_END = ROM_PTR(u8, potiondetails_ROM_END_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC
static u8* const spelldetails_ROM_START = ROM_PTR(u8, spelldetails_ROM_START_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC
static u8* const spelldetails_ROM_END = ROM_PTR(u8, spelldetails_ROM_END_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC
static u8* const statdetails_ROM_START = ROM_PTR(u8, statdetails_ROM_START_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC
static u8* const statdetails_ROM_END = ROM_PTR(u8, statdetails_ROM_END_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC
static u8* const skilldetails_ROM_START = ROM_PTR(u8, skilldetails_ROM_START_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC
static u8* const skilldetails_ROM_END = ROM_PTR(u8, skilldetails_ROM_END_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC

// Fade in: 60 more alpha per frame.
u8 widget_left_side_fade_in(BaseWidget* w) {
    if (w->col.A < 0xFF - 60) w->col.A += 60;
    else {
        w->col.A = 0xFF;
        w->state = WidgetS_FadedIn;
    }
    Utilities::SetAlpha(w, w->col.A);
    w->Tick();
    return w->state;
}

// Fade out: 60 less alpha per frame.
u8 widget_left_side_fade_out(BaseWidget* w) {
    if (w->col.A > 60) w->col.A -= 60;
    else {
        w->col.A = 0;
        w->state = WidgetS_Closed;
    }
    Utilities::SetAlpha(w, w->col.A);
    w->Tick();
    return w->state;
}

// A text line on the left, at the current bottom.
WidgetClipText* WidgetItemDetail::AddLeftText(char* txt) {
    WidgetClipText* w = WClipTXT(txt);
    w->SetColor(COLOR_RED1);
    w->SetCoords(this->posX, this->bottom);
    this->Link(w);
    return w;
}

// A text line ending at the right edge, at the current bottom.
WidgetClipText* WidgetItemDetail::AddRightText(char* txt) {
    WidgetClipText* w = WClipTXT(txt);
    w->SetColor(COLOR_RED1);
    w->SetCoords(DETAIL_RIGHT - w->GetWidth(), this->bottom);
    this->Link(w);
    return w;
}

// An item or potion: its description; a scroll also shows the wizard rank its spell needs.
WidgetItemDetail::WidgetItemDetail(ItemInstance* item) : WidgetMenu() {
    u8 i;
    SlimFont;
    this->varU16 = item->id;
    SidePopup();
    PrintNameIcon(item->name);
    if (ITEMIDTYPE(item->id) == DB_POTION) {
        // potion -> its line in the potion descriptions
        u16 potionText[][2] = {
            {Potion_Fire, 0},      {Potion_Inferno, 1},    {Potion_Sleep, 2},
            {Potion_Acid, 3},      {Potion_Healing, 4},    {Potion_Stamina, 5},
            {Potion_Curing, 6},    {Potion_Antidote, 7},   {Potion_Restore, 8},
            // the aspect ("A") and jumping ("J") potions have none
            {Potion_Strength, 9},  {Potion_Dexterity, 10}, {Potion_Clarity, 11},
            {Potion_Charisma, 12}, {Potion_Defence, 13},   {Potion_Steath, 14},
            {0}};
        i = 0;
        // PORT FIX: one without a line of its own (no shop or chest has one): its name alone (the original looked on forever)
        while (potionText[i][0] && potionText[i][0] != item->id) i++;
        if (potionText[i][0]) {
            char** text = RomString::Load(potiondetails_ROM_START, potiondetails_ROM_END - potiondetails_ROM_START);
            WidgetClipText* w = AddLeftText(text[potionText[i][1]]);
            Utilities::SetTextWidgetBoundsX(w, this->posX, DETAIL_RIGHT);
            this->bottom += w->GetHeight();
            RomString::Free(text);
        }
    } else {
        // item -> its line in the item descriptions
        u16 itemText[][2] = {
            {Item_TxominLetter, 0x00},     {Item_Amaranth, 0x01},         {Item_OrianaLetter, 0x02},
            {Item_KitarakLetter, 0x03},    {Item_RabisatAsp, 0x04},       {Item_Sapphire, 0x05},
            {Item_Spice, 0x06},            {Item_Herb, 0x07},             {Item_Gemstone, 0x08},
            {Item_CradawghBody, 0x09},     {Item_GoblinMap, 0x0a},        {Item_HellhoundHide, 0x0b},
            {Item_DarkenbatHide, 0x0c},    {Item_BeastHide, 0x0d},        {Item_Chitlin, 0x0e},
            {Scroll_SenseAura, 0x0f},      {Scroll_Oriana, 0x10},         {Scroll_Wind, 0x11},
            {Scroll_Endurance, 0x12},      {Scroll_Weakness, 0x13},       {Scroll_Teleport, 0x14},
            {Scroll_Strength, 0x15},       {Scroll_RemovePoison, 0x16},   {Scroll_Lightning, 0x17},
            {Scroll_Immolation, 0x18},     {Scroll_Escape, 0x19},         {Scroll_EarthSmite, 0x1a},
            {Scroll_DragonFlames, 0x1b},   {Scroll_Debilitation, 0x1c},   {Scroll_ControlElem, 0x1d},
            {Scroll_AirShield, 0x1e},      {Scroll_Lighthouse, 0x1f},     {Scroll_Fireball, 0x20},
            {Scroll_AcidBolt, 0x21},       {Scroll_AuraOfDeath, 0x22},    {Scroll_SolarWrath, 0x23},
            {Scroll_Banishing, 0x24},      {Scroll_Brilliance, 0x25},     {Scroll_Charming, 0x26},
            {Scroll_CheatDeath, 0x27},     {Scroll_ControlMarquis, 0x28}, {Scroll_ControlZombie, 0x29},
            {Scroll_CrushingDeath, 0x2a},  {Scroll_Darkness, 0x2b},       {Scroll_DetectMoonPhase, 0x2c},
            {Scroll_DetectSunPhase, 0x2d}, {Scroll_Dexterity, 0x2e},      {Scroll_DispelElemental, 0x2f},
            {Scroll_DispelNaming, 0x30},   {Scroll_DispelNecro, 0x31},    {Scroll_DispelStar, 0x32},
            {Scroll_Clumsiness, 0x33},     {Scroll_FrozenDoom, 0x34},     {Scroll_Haste, 0x35},
            {Scroll_Light, 0x36},          {Scroll_Mirror, 0x37},         {Scroll_Stupidity, 0x38},
            {Scroll_Photosynth, 0x39},     {Scroll_ShieldStarlight, 0x3a}, {Scroll_Exhaustion, 0x3b},
            {Scroll_ShieldSpirit, 0x3c},   {Scroll_Stamina, 0x3d},        {Scroll_Stealth, 0x3e},
            {Scroll_StellarGrav, 0x3f},    {Scroll_TapStamina, 0x40},     {Scroll_Teleportation, 0x41},
            {Scroll_VsElemental, 0x42},    {Scroll_VsNaming, 0x43},       {Scroll_VsNecro, 0x44},
            {Scroll_VsStar, 0x45},         {Scroll_WallOfBones, 0x46},    {Scroll_WebOfStarlight, 0x47},
            {Scroll_Whitefire, 0x48},      {Amulet_Pork, 0x49},           {Amulet_Pandara, 0x4a},
            {Amulet_Elisheva, 0x4b},       {Amulet_Shamsuk, 0x4c},        {Amulet_STGem, 0x4d},
            {Amulet_Haste, 0x4e},          {Amulet_Shield, 0x4f},         {Amulet_Mirror, 0x50},
            {Amulet_Marquis, 0x51},        {0}};
        i = 0;
        while (itemText[i][0] && itemText[i][0] != item->id) i++;   // PORT FIX: as above (Sulphur, the scroll of Opening)
        if (itemText[i][0]) {
            char** text = RomString::Load(itemdetails_ROM_START, itemdetails_ROM_END - itemdetails_ROM_START);
            WidgetClipText* w = AddLeftText(text[itemText[i][1]]);
            Utilities::SetTextWidgetBoundsX(w, this->posX, DETAIL_RIGHT);
            this->bottom += w->GetHeight();
            RomString::Free(text);
        }
        if (ITEMIDTYPE(item->id) == DB_SCROLL) {
            Gear_RAM* gear = &gItemDBp->Gear[search_item_array(item->id)];
            s8 spell = gear->spell;
            // PORT (K11n, B20): a scroll with no spell (the Lighthouse Scroll, a key) has no wizard rank to show; the ROM
            // read the rank of "spell -1", the bytes before the spell table (shown as Wizard 11 or 0)
            if (spell >= 0) {
                this->bottom = DETAIL_FOOTER;
                SpellRAM* spellData = &gSpellDBp->spells[spell];
                Gsprintf(Cstring(WinWizard), spellData->wizard);
                AddLeftText(gGlobals.text);
            }
        }
    }
    NormalFont;
}

// A spell: icon, name, description, the wizard rank it needs and the ingredient it uses.
WidgetItemDetail::WidgetItemDetail(SpellInstance* spell) : WidgetMenu() {
    u8 i;
    u32 aspectIcon, schoolIcon, icon;
    SlimFont;
    SidePopup();
    this->varU16 = spell->base.id;
    GetSpellIcons(this->varU16, &aspectIcon, &schoolIcon, &icon);
    // one picture widget variable (the icon, later the ingredient image) and one text widget
    // variable (the name, later the description)
    BaseWidget* picture = WidgetB8(icon);
    picture->SetCoords(this->posX, this->bottom);
    this->Link(picture);
    this->bottom += picture->GetHeight() + 2;
    BaseWidget* textW = AddLeftText(spell->base.name);
    textW->SetCoords(this->posX + picture->GetWidth() + 2, this->bottom - textW->GetHeight());
    this->bottom += 4;
    // spell -> its line in the spell descriptions
    u16 spellText[][2] = {
        {0x0300, 0x00}, {0x0301, 0x01}, {0x0302, 0x02}, {0x0303, 0x03}, {0x0304, 0x04},
        {0x0305, 0x05}, {0x0306, 0x06}, {0x0308, 0x07}, {0x0309, 0x08}, {0x030a, 0x09},
        {0x030c, 0x0a}, {0x030d, 0x0b}, {0x0310, 0x0c}, {0x0312, 0x0d}, {0x0313, 0x0e},
        {0x0314, 0x0f}, {0x0315, 0x10}, {0x0316, 0x11}, {0x0317, 0x12}, {0x0318, 0x13},
        {0x0319, 0x14}, {0x031a, 0x15}, {0x031b, 0x16}, {0x031c, 0x17}, {0x031d, 0x18},
        {0x031e, 0x19}, {0x031f, 0x1a}, {0x0320, 0x1b}, {0x0321, 0x1c}, {0x0322, 0x1d},
        {0x0323, 0x1e}, {0x0324, 0x1f}, {0x0326, 0x20}, {0x0329, 0x21}, {0x032a, 0x22},
        {0x032b, 0x23}, {0x032d, 0x24}, {0x032e, 0x25}, {0x032f, 0x26}, {0x0330, 0x27},
        {0x0331, 0x28}, {0x0332, 0x29}, {0x0333, 0x2a}, {0x0334, 0x2b}, {0x0335, 0x2c},
        {0x0336, 0x2d}, {0x0337, 0x2e}, {0x0338, 0x2f}, {0x0339, 0x30}, {0x033a, 0x31},
        {0x033b, 0x32}, {0x033c, 0x33}, {0x033d, 0x34}, {0x033e, 0x35}, {0x033f, 0x36},
        {0}};
    char buff[128];
    i = 0;
    while (spellText[i][0] && spellText[i][0] != spell->base.id) i++;   // PORT FIX: as above (the two Detect spells, Opening)
    // (last resort, no code: the text widget is read eight times only to raise its
    // allocation priority, so it gets $s4 ahead of the picture widget and this, as in the ROM)
    if (spellText[i][0]) {
        char** text = RomString::Load(spelldetails_ROM_START, spelldetails_ROM_END - spelldetails_ROM_START);
        textW = AddLeftText(text[spellText[i][1]]);
        Utilities::SetTextWidgetBoundsX(textW, this->posX, DETAIL_RIGHT);
        this->bottom += textW->GetHeight();
        RomString::Free(text);
    }
    if (spell->wizard) {
        this->bottom = DETAIL_FOOTER;
        sprintf(buff, Cstring(WinWizard), spell->wizard);
        AddLeftText(buff);
    }
    if (spell->cost != SPELLUSE_NONE) {
        ItemID ingredient;
        switch (spell->cost) {
        case SPELLUSE_Spice:
            ingredient = itemID_array[ItemInd_Spice];
            break;
        case SPELLUSE_Herb:
            ingredient = itemID_array[ItemInd_Herb];
            break;
        case SPELLUSE_Gemstone:
        default:
            ingredient = itemID_array[ItemInd_Gemstone];
        }
        N64strcpy(buff, Cstring(Requires));
        BaseWidget* label = WClipTXT(buff);
        u16 h = label->GetHeight();
        this->bottom = h + DETAIL_FOOTER;
        label->SetColor(COLOR_RED1);
        label->SetCoords(this->posX, this->bottom);
        this->Link(label);
        GetItemImage(ingredient, &icon);
        picture = WidgetB8(icon);
        picture->SetCoords(this->posX + label->GetWidth(), this->bottom);
        s16 size = h - 2;
        picture->SetWidth(size);
        picture->SetHeight(size);
        this->Link(picture);
        char portLine[48];   // PORT (N6): "Spice x3, 14 ST"
        if (Port_BattleInfoOn()) Port_BattleInfoPanelLine(spell, portLine, sizeof(portLine));
        label = WClipTXT(Port_BattleInfoOn() ? portLine : gItemDBp->Gear[search_item_array(ingredient)].name);
        label->SetColor(COLOR_RED1);
        label->SetCoords(picture->posX + picture->GetWidth() + 2, this->bottom);
        this->Link(label);
        this->bottom -= label->GetHeight();   // (sic: the ROM subtracts here)
    } else if (Port_BattleInfoOn()) {   // PORT (N6): no ingredient: the stamina cost alone
        char portLine[48];
        Port_BattleInfoPanelLine(spell, portLine, sizeof(portLine));
        N64strcpy(buff, Cstring(Requires));
        BaseWidget* label = WClipTXT(buff);
        this->bottom = label->GetHeight() + DETAIL_FOOTER;
        label->SetColor(COLOR_RED1);
        label->SetCoords(this->posX, this->bottom);
        this->Link(label);
        BaseWidget* cost = WClipTXT(portLine);
        cost->SetColor(COLOR_RED1);
        cost->SetCoords(this->posX + label->GetWidth() + 2, this->bottom);
        this->Link(cost);
    }
    NormalFont;
}

// A stat (of the member whose stats these are): its description.
WidgetItemDetail::WidgetItemDetail(CharStats_s* stats, u16 stat) : WidgetMenu() {
    SlimFont;
    SidePopup();
    this->varU16 = stat;
    char** text = RomString::Load(statdetails_ROM_START, statdetails_ROM_END - statdetails_ROM_START);
    // PORT (U103, U104): Stamina's description says it is part of the hit points and what spends it (always)
    bool port = this->varU16 == STAT_STAM;
    WidgetClipText* w = AddLeftText(port ? (char*)Port_BattleInfoStaminaText() : text[this->varU16]);
    Utilities::SetTextWidgetBoundsX(w, this->posX, DETAIL_RIGHT);
    this->bottom += w->GetHeight();
    RomString::Free(text);
    NormalFont;
}

// A skill (type: kind << 8 | index; kind 0 = skill, 1 = weapon skill, 2 = shield): its description.
WidgetItemDetail::WidgetItemDetail(CharSkills* sk, u16 type) : WidgetMenu() {
    u32 line = 0;
    SlimFont;
    SidePopup();
    u16 kind = type >> 8;
    u32 index = type & 0xFF;
    this->varU16 = type;
    switch (kind) {
    case 0:
        line = index;
        break;
    case 1: {
        // weapon skill -> its line in the skill descriptions
        u16 weaponText[] = {0, 0, 0, 12, 13, 14, 0, 0, 15, 16, 0};
        line = weaponText[index];
        break;
    }
    case 2:
        line = 17;
        break;
    }
    char** text = RomString::Load(skilldetails_ROM_START, skilldetails_ROM_END - skilldetails_ROM_START);
    // PORT (N4, Q14): the text with the numbers, when asked for; (U104) else the game's with its Stamina sentence
    WidgetClipText* w = AddLeftText((char*)Port_SkillDescription(line, text[line]));
    Utilities::SetTextWidgetBoundsX(w, this->posX, DETAIL_RIGHT);
    this->bottom += w->GetHeight();
    RomString::Free(text);
    NormalFont;
}

// Make a widget a left-side popup: the shadowed background, fading in and out.
void WidgetMenuPopup(BaseWidget* w) {
    w->col.A = 0;
    w->posX = 23;
    w->posY = DETAIL_TOP;
    WidgetBorg8* shadow = WidgetB8(BORG8_BarterBGShadow);
    shadow->SetCoords(5, 60);
    w->Link(shadow);
    WidgetBorg8* background = WidgetB8(BORG8_BarterBG);
    background->SetCoords(0, 58);
    w->Link(background);
    w->SetWidth(140);
    w->fadeIn = widget_left_side_fade_in;
    w->fadeOut = widget_left_side_fade_out;
    PLAYSFX(SFX_DETAIL_OPEN, 0, 1.0f, 60, 0);
}

// The popup window at the side; the text starts at its top.
void WidgetItemDetail::SidePopup() {
    WidgetMenuPopup(this);
    this->bottom = DETAIL_TOP;
}

// The item's icon with its name next to it.
void WidgetItemDetail::PrintNameIcon(char* txt) {
    u32 icon;
    GetItemImage((ItemID)this->varU16, &icon);
    WidgetBorg8* iconW = WidgetB8(icon);
    iconW->SetCoords(this->posX, this->bottom);
    this->Link(iconW);
    this->bottom += iconW->GetHeight() + 2;
    WidgetClipText* name = WClipTXTSafe(txt);
    name->SetCoords(this->posX + iconW->GetWidth() + 2, this->bottom - name->GetHeight());
    name->SetColor(COLOR_RED1);
    this->Link(name);
    this->bottom += 4;
}

// The weapon's skill line.
void WidgetItemDetail::PrintWeaponType(char* name) {
    AddLeftText(Cstring(Skill));
    this->bottom += AddRightText(name)->GetHeight();
}

// The aspect icon (if the item has one).
void WidgetItemDetail::PrintAspect(u8 aspect) {
    u32 icon;
    if (aspect) {
        AddLeftText(Cstring(Aspect));
        getAspectIcon(aspect, &icon);
        BaseWidget* w = WidgetB8(icon);
        w->SetCoords(DETAIL_RIGHT - w->GetWidth(), this->bottom - 2);
        this->Link(w);
        this->bottom += w->GetHeight() + 1;
    }
}

// The strength needed (if any).
void WidgetItemDetail::PrintStrReq(u8 str) {
    char buff[256];
    if (str) {
        AddLeftText(Cstring(MinSTR));
        sprintf(buff, "%u", str);
        this->bottom += AddRightText(buff)->GetHeight();
    }
}

// The base hit chance line.
void WidgetItemDetail::PrintBaseHit(u8 hit) {
    char buff[256];
    AddLeftText(Cstring(BaseHit));
    sprintf(buff, "%u", hit);
    this->bottom += AddRightText(buff)->GetHeight();
}

// The damage line.
void WidgetItemDetail::PrintDamage(u8 dmg) {
    char buff[256];
    AddLeftText(Cstring(Damage));
    sprintf(buff, "%u", dmg);
    this->bottom += AddRightText(buff)->GetHeight();
}

// A stat bonus: "<stat>  (+n)".
void WidgetItemDetail::PrintStatMod(StatMod* mod) {
    char buff[256];
    if (mod) {
        u8 stat = mod->stat;
        if (stat == STAT_STAM) N64strcpy(buff, Cstring(SpellCharges));
        else N64strcpy(buff, Stat_labels[stat]);
        AddLeftText(buff);
        PrintPlus(mod->mod, buff);
        this->bottom += AddRightText(buff)->GetHeight();
    }
}

// A skill bonus: "<skill>  (+n)".
void WidgetItemDetail::PrintSkillInfo(StatMod* mod) {
    char buff[256];
    if (mod) {
        AddLeftText(skill_strings[(u8)mod->stat]);
        PrintPlus(mod->mod, buff);
        this->bottom += AddRightText(buff)->GetHeight();
    }
}

// The spell the item casts.
void WidgetItemDetail::PrintMagicInfo(u8* spell) {
    if (spell) {
        WidgetClipText* w = AddLeftText(Cstring(MagicColon));
        this->bottom += w->GetHeight();
        w = AddLeftText(gSpellDBp->spells[*spell].name);
        w->SetCoords(this->posX + 16, this->bottom);
        this->bottom += w->GetHeight();
    }
}

// The spell the item is enchanted with.
void WidgetItemDetail::PrintEnchantment(SpellCharges* charges) {
    if (charges) {
        WidgetClipText* w = AddLeftText(Cstring(SpellColon));
        this->bottom += w->GetHeight();
        w = AddLeftText(charges->Spell->base.name);
        w->SetCoords(this->posX + 16, this->bottom);
        this->bottom += w->GetHeight();
    }
}

// An element resistance: "<element>  <percent>".
void WidgetItemDetail::PrintResistance(ElemResist* resist) {
    char buff[256];
    if (resist && resist->element != ELEMENT_NONE) {
        // PORT (sweep 2, S2-02): a value above 1 makes the wearer take more damage: the ROM printed it under
        // "Resists:" as a negative number ("Fire -50" on the Ice Stiletto); now "Vulnerable:" and "+50"
        bool weak = 1.0f < resist->percent;
        WidgetClipText* w = AddLeftText(weak ? (char*)"Vulnerable:" : Cstring(ResistsColon));
        this->bottom += w->GetHeight();
        AddLeftText(element_labels[resist->element])->SetCoords(this->posX + 16, this->bottom);
        if (weak) sprintf(buff, "+%.0f", (resist->percent - 1.0f) * 100.0f);
        else sprintf(buff, "%.0f", (1.0f - resist->percent) * 100.0f);
        w = AddRightText(buff);
        this->bottom += w->GetHeight();
    }
}

// A weapon: its numbers.
WidgetItemDetail::WidgetItemDetail(WeaponInstance* wep) : WidgetMenu() {
    SlimFont;
    SidePopup();
    this->varU16 = wep->base.id;
    PrintNameIcon(wep->base.name);
    PrintWeaponType(weapon_strings[wep->weaponType]);
    PrintAspect(wep->base.aspect);
    PrintStrReq(wep->reqStr);
    PrintBaseHit(wep->hit);
    PrintDamage(wep->damage);
    PrintStatMod(wep->base.statMod);
    PrintSkillInfo(wep->SkillMod);
    PrintMagicInfo((u8*)wep->enchantment);
    PrintEnchantment(wep->base.spellCharge);
    PrintResistance(wep->resist);
    PortGearCompare(&wep->base, this->bottom, 213);   // PORT (Q35): GEAR COMPARE (port/gear_compare.h)
    NormalFont;
}

// Armor or a shield: its numbers, then the member's defence and protection
// now (and with it, in brackets: green if better, red if worse).
WidgetItemDetail::WidgetItemDetail(ArmorInstance* armor) : WidgetMenu() {
    char buff[256];
    BaseWidget* w;
    SlimFont;
    SidePopup();
    char* name = armor->base.name;
    this->varU16 = armor->base.id;
    PrintNameIcon(name);
    PrintAspect(armor->base.aspect);
    AddLeftText(Cstring(Protection));
    sprintf(buff, "%u", armor->Protect);
    w = AddRightText(buff);
    this->bottom += w->GetHeight();
    if (ITEMIDTYPE(armor->base.id) == DB_SHIELD) {
        AddLeftText(Cstring(Defense));
        sprintf(buff, "%u", armor->DEF);
        w = AddRightText(buff);
    this->bottom += w->GetHeight();
    }
    AddLeftText(Cstring(Dexterity));
    PrintPlus((s8)armor->dex, buff);
    w = AddRightText(buff);
    this->bottom += w->GetHeight();
    AddLeftText(Cstring(Stealth));
    PrintPlus((s8)armor->stealth, buff);
    w = AddRightText(buff);
    this->bottom += w->GetHeight();
    PrintStatMod(armor->base.statMod);
    PrintSkillInfo((StatMod*)armor->skillmod);
    PrintMagicInfo((u8*)armor->enchantment);
    PrintEnchantment(armor->base.spellCharge);
    PrintResistance(armor->resist);
    u16 portContentEnd = this->bottom;   // PORT (Q35): where the item's own lines end
    CharSheet* member = PARTY->Members[gPartyPicker];
    if (member) {
        this->bottom = 213;
        // written this way to match the original: each barrier keeps the call's result copy
        // right after the call (GCC's scheduler would move the next call's setup first)
        s32 defNow = Entity::GetShieldDefence(member, 0);
        COMPILER_BARRIER();
        s32 defWith = Entity::GetShieldDefence(member, (ItemID)this->varU16);
        COMPILER_BARRIER();   // (as in the ROM, see above)
        sprintf(buff, "(%d)", defWith);
        w = WClipTXT(buff);
        u16 x = DETAIL_RIGHT;
        this->bottom -= w->GetHeight();
        x -= w->GetWidth();
        w->SetCoords(x, this->bottom);
        this->Link(w);
        if (defNow < defWith) w->SetColor(0, 0x80, 0, 0xFF);
        else if (defWith < defNow) w->SetColor(0x80, 0, 0, 0xFF);
        else w->SetColor(COLOR_RED1);
        sprintf(buff, "%d ", defNow);
        w = WClipTXT(buff);
        w->SetColor(COLOR_RED1);
        w->SetCoords((u16)(x - w->GetWidth()), this->bottom);
        this->Link(w);
        w = WClipTXT((char*)"Shield Defense");   // PORT (sweep 2, S2-03): was "Total Defense"; only the shield's is counted
        w->SetColor(COLOR_RED1);
        w->SetCoords(this->posX, this->bottom);
        this->Link(w);
        s32 protNow = Entity::GetArmorProtect(member, 0);
        COMPILER_BARRIER();   // (as in the ROM, see above)
        s32 protWith = Entity::GetArmorProtect(member, this->varU16);
        COMPILER_BARRIER();   // (as in the ROM, see above)
        sprintf(buff, "(%d)", protWith);
        w = WClipTXT(buff);
        x = DETAIL_RIGHT;
        this->bottom -= w->GetHeight();
        x -= w->GetWidth();
        w->SetCoords(x, this->bottom);
        this->Link(w);
        if (protNow < protWith) w->SetColor(0, 0x80, 0, 0xFF);
        else if (protWith < protNow) w->SetColor(0x80, 0, 0, 0xFF);
        else w->SetColor(COLOR_RED1);
        sprintf(buff, "%d ", protNow);
        w = WClipTXT(buff);
        w->SetColor(COLOR_RED1);
        w->SetCoords((u16)(x - w->GetWidth()), this->bottom);
        this->Link(w);
        w = WClipTXT((char*)"Armor Protection");   // PORT (S2-03): was "Total Protection"; armor and shield only (combat adds gear, Warrior, potions, spells)
        w->SetColor(COLOR_RED1);
        w->SetCoords(this->posX, this->bottom);
        this->Link(w);
    }
    PortGearCompare(&armor->base, portContentEnd, member ? this->bottom : 213);   // PORT (Q35): above the two lines
    NormalFont;
}

// Other gear (rings, amulets, wands, ...): its numbers; a wand also its charges.
WidgetItemDetail::WidgetItemDetail(GearInstance* gear) : WidgetMenu() {
    char buff[256];
    WidgetClipText* w;
    SlimFont;
    SidePopup();
    this->varU16 = gear->base.id;
    PrintNameIcon(gear->base.name);
    PrintAspect(gear->base.aspect);
    AddLeftText(Cstring(MinInt));
    sprintf(buff, "%u", (u32)gear->STR);
    w = AddRightText(buff);
    this->bottom += w->GetHeight();
    PrintStrReq(gear->INT);
    AddLeftText(Cstring(Damage));
    PrintPlus2(gear->damage, buff);
    w = AddRightText(buff);
    this->bottom += w->GetHeight();
    AddLeftText(Cstring(Protection));
    PrintPlus2(gear->Protection, buff);
    w = AddRightText(buff);
    this->bottom += w->GetHeight();
    PrintStatMod(gear->base.statMod);
    PrintSkillInfo((StatMod*)gear->skillMod);
    PrintMagicInfo((u8*)gear->enchantment);
    PrintEnchantment(gear->base.spellCharge);
    if (ITEMIDTYPE(gear->base.id) == DB_WAND) {
        SpellCharges* charges = gear->base.spellCharge;
        if (charges && charges->Charges) {
            AddLeftText(Cstring(ChargesColon));
            sprintf(buff, "%d", gear->base.spellCharge->Charges);
            w = AddRightText(buff);
            this->bottom += w->GetHeight();
        }
    }
    PrintResistance(gear->resist);
    PortGearCompare(&gear->base, this->bottom, 213);   // PORT (Q35): GEAR COMPARE (port/gear_compare.h)
    NormalFont;
}

// Drawn in the narrow font.
Gfx* WidgetItemDetail::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    SlimFont;
    Gfx* ret = RenderChildren(g, x0, y0, x1, y1);
    NormalFont;
    return ret;
}

// Runs the children in the slim font.
u8 WidgetItemDetail::Tick() {
    SlimFont;
    u8 state = TickChildren();
    NormalFont;
    return state;
}

// Close when C-down is let go.
BaseWidget* WidgetItemDetail::Control(controller_aidyn* cont) {
    // PORT (Q41): opened with the right mouse button (held now, or pressed in the last 10 frames: a quick click), the
    // panel stays until a second right click or B; the pad's C-down and the keyboard's K hold it as shipped
    if (portMouse == 0) {
        portMouse = Port_PadMouseRightDown() || gGlobals.ticker - Port_PadMouseRightPressedAt() < 10 ? 1 : 2;
        portClicks = Port_PadMouseRightPresses();
    }
    if (portMouse == 1) {
        if (Port_PadMouseRightPresses() != portClicks || (cont->pressed & B_BUTTON)) {
            PLAYSFX(SFX_DETAIL_CLOSE, 0, 1.0f, 60, 0);
            this->state = WidgetS_Closing;
        }
        return NULL;
    }
    if ((cont->held & C_DOWN) == 0) {
        PLAYSFX(SFX_DETAIL_CLOSE, 0, 1.0f, 60, 0);
        this->state = WidgetS_Closing;
    }
    return NULL;
}

// (The destructor and GetNumber are the compiler-made / inline ones from the class.)
