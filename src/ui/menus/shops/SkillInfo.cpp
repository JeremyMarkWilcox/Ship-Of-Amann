// =============================================================================
// Menus: one row of the skill list (WidgetSkillInfo)
//
// A row of the party menu's skill list: the skill's icon (plain skills only),
// its name, the base level and, when gear changes it, the bonus in brackets
// (green if up, red if down). Rows of the crafting skills (Alchemist, Healer,
// Mechanic) open their crafting menu on A in the normal pause menu.
//
// type: 0 = skill, 1 = weapon skill, 2 = shield.
//
// Used by: WidgetSkillTrain (the skill list and the trainer).
//
// ROM: 0x37940-0x38050 (Rev 1), the first original file of the yaml piece
// unk_37940.
// =============================================================================
// BUILD: unk_37940 37940   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/widgets/PauseWidget.h"
#include "ui/widgets/WidgetTrainShop.h"
#include "ui/widgets/WidgetBorg8.h"
#include "ui/widgets/WidgetClipText.h"
#include "ui/widgets/Utilities.h"
#include "ui/menus/crafting/armor.h"
#include "ui/menus/crafting/potion.h"
#include "ui/menus/crafting/healer.h"
#include "gameclasses/CharSkills.h"
#include "ui/menuImages.h"
#include "lib/stringN64.h"

#define ROW_HEIGHT 13

// The row for skill subType of the given type.
WidgetSkillInfo::WidgetSkillInfo(CharSkills* sk, u16 subType, u8 type) : BaseWidget() {
    char buff[64];
    u32 icon;
    u16 base = 0;
    s16 mod = 0;
    this->skills = sk;
    this->skillIcon = NULL;
    this->skillVal = NULL;
    this->skillText = NULL;
    this->skillMod = NULL;
    this->nameX0 = 0;
    this->nameX1 = 0;
    this->varU8 = subType;
    this->varU16 = subType + (type << 8);
    switch (type) {
    case 0:
        GetSkillIcons(subType, &icon);
        this->skillIcon = WidgetB8(icon);
        this->skillText = WClipTXTSafe(skill_strings[subType]);
        base = this->skills->capSkillBaseMax(subType);
        mod = this->skills->getModdedSkill(subType) - base;
        break;
    case 1:
        this->skillText = WClipTXTSafe(weapon_strings[subType]);
        base = this->skills->capWeaponBaseMax(subType);
        mod = this->skills->getModdedWeapon(subType) - base;
        break;
    case 2:
        this->skillText = WClipTXTSafe("Shield");
        base = this->skills->capSheildBaseMax();
        mod = this->skills->getModdedSheild() - base;
        this->varU16 = 2 << 8;   // (the shield has no sub type)
        break;
    }
    if (this->skillIcon) this->Link(this->skillIcon);
    this->skillText->SetColor(COLOR_RED1);
    this->Link(this->skillText);
    sprintf(buff, "%d", base);
    this->skillVal = WClipTXTSafe(buff);
    this->skillVal->varU16 = base;
    this->skillVal->SetColor(COLOR_RED1);
    this->Link(this->skillVal);
    if (mod) {
        // the gear's bonus: green if up, red if down
        u8 red = 0;
        u8 green, alpha;
        if (mod < 0) {
            red = 0x80;
            green = 0;
            alpha = 0xFF;
            sprintf(buff, "(%d)", mod);
        } else {
            green = 0x80;
            alpha = 0xFF;
            sprintf(buff, "(+%d)", mod);
        }
        this->skillMod = WClipTXTSafe(buff);
        this->skillMod->SetColor(red, green, 0, alpha);
        this->skillMod->varU16 = mod;
        this->Link(this->skillMod);
    }
    get_crafting_menu(this->skillVal, subType, type);
}

// Nothing of its own to free (the base class frees the children).
WidgetSkillInfo::~WidgetSkillInfo() {}

// Draws the children.
Gfx* WidgetSkillInfo::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    RENDERCHILDREN();
}

// Lay out the parts: icon, name, level and bonus.
u8 WidgetSkillInfo::Tick() {
    if (this->skillText) {
        if (this->skillIcon) {
            this->skillIcon->SetCoords(this->posX, this->posY);
            this->skillIcon->SetBounds(this->boundY0, this->boundX0, this->boundX1, this->boundY1);
            this->skillIcon->col.A = this->col.A;
        }
        if (this->skillMod) {
            this->skillMod->SetCoords(this->posX + 95, this->posY);
            this->skillMod->SetBounds(this->boundY0, this->boundX0, this->boundX1, this->boundY1);
            this->skillMod->col.A = this->col.A;
        }
        this->skillVal->SetCoords(this->posX + 79, this->posY);
        this->skillVal->SetBounds(this->boundY0, this->boundX0, this->boundX1, this->boundY1);
        this->skillVal->col.A = this->col.A;
        this->nameX1 = this->posX + 140;
        this->nameX0 = this->posX + 12;
        this->skillText->SetCoords(this->nameX0, this->posY);
        Utilities::SetTextWidgetBoundsX(this->skillText, this->nameX0, this->nameX1);
        this->skillText->SetColor(this->col.R, this->col.G, this->col.B, this->col.A);
        this->skillText->SetBounds(this->boundY0, this->boundX0, this->boundX1, this->boundY1);
    }
    return TickChildren();
}

// As wide as the text's bounds (0 without text).
u16 WidgetSkillInfo::GetWidth() {
    u16 w;
    if (this->skillText) w = this->boundX1 - this->boundX0;
    else w = 0;
    return w;
}

// One list row high.
u16 WidgetSkillInfo::GetHeight() {
    return ROW_HEIGHT;
}

// A: in the normal pause menu, open the skill's crafting menu (if it has one).
BaseWidget* WidgetSkillInfo::AFunc() {
    BaseWidget* ret;
    if (DefaultPauseState) {
        this->skillVal->AFunc();
        ret = NULL;
    } else ret = this->skillVal;
    return ret;
}

// Give the crafting skills' level text the A function that opens their menu.
void get_crafting_menu(BaseWidget* w, u16 sk, u8 type) {
    if (w && type == 0) {
        switch (sk) {
        case SKILL_Alchemist:
            w->AButtonFunc = passto_makePotionMenu;
            return;
        case SKILL_Healer:
            w->AButtonFunc = passto_makeHealerMenu;
            return;
        case SKILL_Mechanic:
            w->AButtonFunc = passto_makeArmorMenu;
            return;
        }
    }
}

// A on the alchemy entry: open the potion menu for the chosen member.
BaseWidget* passto_makePotionMenu(BaseWidget* w0, BaseWidget* w1) {
    makePotionMenu(gPartyPicker);
    return NULL;
}

// A on the healer entry: open the healing menu for the chosen member.
BaseWidget* passto_makeHealerMenu(BaseWidget* w0, BaseWidget* w1) {
    MakeHealerMenu(gPartyPicker);
    return NULL;
}

// A on the armour-craft entry: open the armour menu for the chosen member.
BaseWidget* passto_makeArmorMenu(BaseWidget* w0, BaseWidget* w1) {
    makeArmorMenu(gPartyPicker);
    return NULL;
}

// The widget kind for the handler: a plain menu part.
u32 WidgetSkillInfo::GetNumber() {
    return WidgetN_Other;
}
