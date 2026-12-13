// =============================================================================
// Menus: the skill list and the skill trainer (WidgetSkillTrain)
//
// The party menu's list of the chosen member's skills (rows: WidgetSkillInfo),
// or, at a trainer, the skills the trainer teaches. A on a lesson asks for
// confirmation with its price in XP (and gold, except at Lady Oriana's and
// after a battle); "yes" (WST_AButtonFunc) trains the skill one level. A
// newly learned skill also gets the bonuses the member's gear gives to it.
//
// Used by: DollMenuLists (the party menu), WidgetMenuSpells (the trainer).
//
// ROM: 0x38050-0x39190 (Rev 1), yaml piece widget/SkillTrain (the second
// original file in unk_37940).
// =============================================================================
// BUILD: widget/SkillTrain 38050   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "include_rom.h"
#include "ui/widgets/PauseWidget.h"
#include "ui/widgets/DollMenu.h"
#include "ui/widgets/WidgetTrainShop.h"
#include "ui/widgets/WidgetScrollMenu.h"
#include "ui/widgets/WidgetBorg8.h"
#include "ui/widgets/WidgetClipText.h"
#include "ui/widgets/WidgetChoiceDia.h"
#include "ui/widgets/ItemDetails.h"
#include "ui/widgets/textPopup.h"
#include "ui/widgets/handler.h"
#include "ui/widgets/Utilities.h"
#include "borg/freeQueue.h"
#include "gameclasses/CharSkills.h"
#include "gameclasses/party.h"
#include "lib/stringN64.h"
#include "port/inv_sections.h"   // PORT (U102)
#include "port/button_icons.h"
#include "port/port_log.h"
#include "ui/widgets/PauseWidget.h"
#include "ui/widgets/DollMenu.h"

#define LIST_LENGTH 24             // rows the list has room for
#define MEMBER_ITEMS 12            // gear items checked for skill bonuses

// The price of the lesson being confirmed (set by Confirm, paid by Purchase).
// (.data: defined in src/pending_globals/SkillTrain.cpp until build_rom.sh places .data)
extern u32 gold_train_price;
extern u32 exp_train_price;

// PORT (U102, Q93; Jeremy's report 2026-12-03-200823: "With organizing skills maybe we could do a combat skill, verse
// non combat skill sections?"): with INVENTORY SECTIONS the skill lists show ALL, COMBAT (the weapons, the shield and
// Warrior) or OTHER (the rest: Wizard among them, Jeremy: it has its uses outside a battle). The member's list has
// the tabs (the party page, a trainer's, after a battle); the trainer's own list follows it. One section for both.
static u8 sPortSkillSection = 0;
static bool PortSkillShown(u8 kind, s32 index) {   // kind: 0 a skill, 1 a weapon, 2 the shield
    if (sPortSkillSection == 0) return true;
    bool combat = kind != 0 || index == SKILL_Warrior;
    return sPortSkillSection == 1 ? combat : !combat;
}

// The member's skills, or the trainer's (istrainer).
WidgetSkillTrain::WidgetSkillTrain(bool istrainer) : WidgetTrainShop() {
    this->isTraining = istrainer;
    this->partyPicker = gPartyPicker;
    if (!istrainer) {
        sPortSkillSection = 0;   // PORT (U102): each menu opens on ALL
        this->TitleWidget = WidgetB8(BORG8_TitleSkills);
        this->TitleWidget->SetCoords(158, 81);
        this->Link(this->TitleWidget);
        if (Port_InvSectionsOn()) {   // PORT (U102): the tabs over the title, the SKILLS picture smaller between its lines
            static const char* const kTabs[3] = {"ALL", "COMBAT", "OTHER"};
            this->TitleWidget->width = (u16)(this->TitleWidget->width * 0.72f);
            this->TitleWidget->height = (u16)(this->TitleWidget->height * 0.72f);
            this->TitleWidget->SetCoords(158, 85);
            PortMakeTabs(3, 70, 79, kTabs);   // (as the inventory's, PORT_TABS_Y)
        }
    }
    this->SetColor(COLOR_RED1);
    this->scrollMenu = NULL;
    InitMenu();
}

// PORT (U102): another section: this list and, at a trainer, his skills' list again (his spells, then his skills).
void WidgetSkillTrain::PortSectionChanged() {
    sPortSkillSection = this->portSection;
    InitMenu();
    Port_Log("skills section %d: %d rows", this->portSection, (int)((WSMSub*)this->scrollMenu->substruct)->numChoices);
    if (gGlobals.pause.BigAssMenu && gGlobals.pause.BigAssMenu->substruct && PauseSub->dollmenu)
        if (WidgetMenuSpells* trainer = PauseSub->dollmenu->spells_widget)
            if (trainer->count > 1 && trainer->SpellSkills[1] && trainer->SpellSkills[1] != this) {
                ((WidgetSkillTrain*)trainer->SpellSkills[1])->InitMenu();
                trainer->SetHighlight();   // (the lesson for the member's highlighted entry, its costs: as a member change does)
                trainer->GetPrices();
            }
}

// (Re)make the list, keeping the highlight and scroll position.
void WidgetSkillTrain::InitMenu() {
    WSMSub* sub;
    CharSkills* skills;
    this->partyPicker = gPartyPicker;
    if (this->isTraining) skills = gGlobals.pause.shopSkills;
    else skills = PARTY->Members[this->partyPicker]->Skills;
    u32 highlight = 0;
    if (this->scrollMenu) {
        // remake it, keeping the highlight and the scroll position
        sub = (WSMSub*)this->scrollMenu->substruct;
        highlight = sub->highlight;
        s16 xOff = sub->XOff;
        s16 yOff = sub->yOff;
        this->Unlink(this->scrollMenu);
        FREEQW(this->scrollMenu);
        this->scrollMenu = new WidgetFastScrollMenu(LIST_LENGTH);
        sub = (WSMSub*)this->scrollMenu->substruct;
        sub->XOff = xOff;
        sub->yOff = yOff;
    } else {
        this->scrollMenu = new WidgetFastScrollMenu(LIST_LENGTH);
        sub = (WSMSub*)this->scrollMenu->substruct;
    }
    this->scrollMenu->SetColors(COLOR_BROWN2, COLOR_PORT_SELECT, 20);
    this->Link(this->scrollMenu);
    SetArrows();
    if (skills) {
        // (PORT U102: each only in its section, PortSkillShown)
        for (s32 i = 0; i < SKILLCOUNT; i++) {
            if (skills->capSkillBaseMax(i) > 0 && PortSkillShown(0, i)) this->scrollMenu->Append(new WidgetSkillInfo(skills, i, 0));
        }
        for (s32 i = 0; i < WEAPONCOUNT; i++) {
            if (skills->capWeaponBaseMax(i) > 0 && PortSkillShown(1, i)) this->scrollMenu->Append(new WidgetSkillInfo(skills, i, 1));
        }
        if (skills->capSheildBaseMax() > 0 && PortSkillShown(2, 0))
            this->scrollMenu->Append(new WidgetSkillInfo(skills, skills->capSheildBaseMax(), 2));
        if (sub->numChoices) {
            if (highlight) {
                if (sub->numChoices - 1 < (s32)highlight) {
                    sub->highlight = 0;
                    sub->yOff = 0;
                    sub->yTarget = 0;
                } else sub->highlight = highlight;
            }
            this->Tick();
            this->scrollMenu->Update();
        }
    }
}

// Nothing of its own to free (the base class frees the children).
WidgetSkillTrain::~WidgetSkillTrain() {}

// (Not used by this list: always 0.)
u32 WidgetSkillTrain::unk() {
    return 0;
}

// Draws the children.
Gfx* WidgetSkillTrain::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    Port_ButtonIconTintScope tint(127, 71, 61);   // PORT (U102): the tabs' (Y) in the page's brown, as the inventory's
    RENDERCHILDREN();
}

// Runs the list part, then the children.
u8 WidgetSkillTrain::Tick() {
    WidgetTrainShop::Tick();
    return TickChildren();
}

// A: in the normal pause menu, run the row's own A (crafting menus).
BaseWidget* WidgetSkillTrain::AFunc() {
    if (!DefaultPauseState) return this->scrollMenu->AFunc();
    BaseWidget* w = this->scrollMenu->AFunc();
    if (w) w->AFunc();
    return NULL;
}

// C-down: describe the highlighted skill.
BaseWidget* WidgetSkillTrain::CDownFunc() {
    BaseWidget* w = this->scrollMenu->AFunc();
    if (w == NULL) return NULL;
    CharSkills* skills = PARTY->Members[this->partyPicker]->Skills;
    WHANDLE->AddWidget(new WidgetItemDetail(skills, w->varU16));
    return NULL;
}

// The gold a lesson costs (id: type << 8 | sub type).
u32 WidgetSkillTrain::GetGoldPrice(u16 id) {
    u32 price;
    CharSkills* skills = PARTY->Members[this->partyPicker]->Skills;
    u16 type = id >> 8;
    u8 sub = id;
    switch (type) {
    case 0:
        price = skills->GetGoldTrainPrice(sub);
        break;
    case 1:
        price = skills->GetWeaponGoldTrainPrice(sub);
        break;
    case 2:
        price = skills->GetShieldGoldTrainPrice();
        break;
    default:
        price = 0;
    }
    return price;
}

// The XP a lesson costs (-1: can't train further); after a battle full price,
// at a trainer 80%.
s32 WidgetSkillTrain::GetExpPrice(u16 id) {
    u32 price;
    CharSkills* skills = PARTY->Members[this->partyPicker]->Skills;
    u16 type = id >> 8;
    u8 sub = id;
    float discount = 0.8f;
    if (BattleResultsState) discount = 1.0f;
    switch (type) {
    case 0:
        if (skills->isSkillCapped(sub)) return -1;
        price = skills->GetSkillXpMod(sub) * discount;
        break;
    case 1:
        if (skills->isWeaponCapped(sub)) return -1;
        price = skills->GetWeaponXpMod(sub) * discount;
        break;
    case 2:
        if (skills->isShieldCapped()) return -1;
        price = skills->GetShieldXpPrice() * discount;
        break;
    default:
        return 0;
    }
    return price;
}

// "Yes" in the confirmation: buy the lesson (varU16: the lesson, varU8: the member).
BaseWidget* WST_AButtonFunc(BaseWidget* w0, BaseWidget* yes) {
    DollMenuLists* lists = PauseSub->dollmenu->lists;
    lists->menus[lists->menuIndex]->Purchase(yes->varU16, yes->varU8);
    return NULL;
}

// Train a skill one level and pay for it.
void WidgetSkillTrain::Purchase(u16 id, u8 member) {
    CharSheet* chara = PARTY->Members[this->partyPicker];
    u16 type = id >> 8;
    u16 subType = id & 0xFF;
    u32 afterBattle = BattleResultsState;
    CharSkills* skills = chara->Skills;
    s16 before;
    switch (type) {
    case 0:
        if (skills->isSkillCapped(subType)) return;
        before = skills->capSkillBaseMax(subType);
        skills->AddToBaseSkill(subType, 1);
        if (skills->capSkillBaseMax(subType) == before) return;
        if (before == 0) {
            // a new skill: add the bonuses the member's gear gives to it
            if (chara->weapons && chara->weapons->SkillMod && (u8)chara->weapons->SkillMod->stat == subType)
                skills->ModdedSkillAdd(subType, chara->weapons->SkillMod->mod);
            for (u8 i = 0; i < 2; i++) {
                if (chara->armor[i] && chara->armor[i]->skillmod && (u8)chara->armor[i]->skillmod->stat == subType)
                    skills->ModdedSkillAdd(subType, chara->armor[i]->skillmod->mod);
            }
            for (u8 i = 0; i < MEMBER_ITEMS; i++) {
                GearInstance* gear = chara->pItemList->pItem[i];
                if (gear && gear->skillMod && (u8)gear->skillMod->stat == subType)
                    skills->ModdedSkillAdd(subType, gear->skillMod->mod);
            }
        }
        break;
    case 1:
        if (skills->isWeaponCapped(subType)) return;
        before = skills->capWeaponBaseMax(subType);
        skills->AddToBaseWeapon(subType, 1);
        if (skills->capWeaponBaseMax(subType) == before) return;
        break;
    case 2:
        if (skills->isShieldCapped()) return;
        before = skills->capSheildBaseMax();
        skills->AddToBaseShield(1);
        if (skills->capSheildBaseMax() == before) return;
        break;
    }
    chara->EXP->spending -= exp_train_price;
    if (!afterBattle) PARTY->Gold -= gold_train_price;   // after a battle training costs only XP
    pause_Substruct* pause = PauseSub;
    pause->dollmenu->lists->UpdateMenus(this->partyPicker);
    if (pause->dollmenu->spells_widget) {
        pause->dollmenu->spells_widget->SetHighlight();
        pause->dollmenu->spells_widget->GetPrices();
    } else pause->dollmenu->lists->ShowEXPCosts();
    sprintf(Utilities::GetWidgetText(pause->dollmenu->charStats_widget->GoldText), "%d", PARTY->Gold);
    pause->dollmenu->charStats_widget->Update(chara);
}

// A on a lesson: check it can be learned here and paid for, then ask.
// teacherLV: the highest level the trainer teaches.
void WidgetSkillTrain::Confirm(u16 id, u16 teacherLV) {
    float discount = 0.8f;
    CharSheet* chara = PARTY->Members[this->partyPicker];
    u32 teacher = teacherLV;
    CharSkills* skills = chara->Skills;
    s8 level;
    u32 notOriana = shopkeepNotOriana();
    gold_train_price = 200;
    u16 type = id >> 8;
    u16 sub = id & 0xFF;
    exp_train_price = 0;
    u32 afterBattle = BattleResultsState;
    if (afterBattle) discount = 1.0f;
    switch (type) {
    case 0:
        level = skills->capSkillBaseMax(sub);
        if (level > 0) gold_train_price = skills->GetGoldTrainPrice(sub);
        exp_train_price = skills->GetSkillXpMod(sub) * discount;
        break;
    case 1:
        level = skills->capWeaponBaseMax(sub);
        if (level > 0) gold_train_price = skills->GetWeaponGoldTrainPrice(sub);
        exp_train_price = skills->GetWeaponXpMod(sub) * discount;
        break;
    case 2:
        level = skills->capSheildBaseMax();
        if (level > 0) gold_train_price = skills->GetShieldGoldTrainPrice();
        exp_train_price = skills->GetShieldXpPrice() * discount;
        break;
    default:
        return;
    }
    if (level == -1) {
        ErrPopup(Cstring(SkillTrainCant));
        return;
    }
    if (level >= (s32)teacher) {
        ErrPopup(Cstring(SkillTrainCantTeach));
        return;
    }
    if (level >= SKILLMAXBASE) {
        ErrPopup(Cstring(SkillTrainMax));
        return;
    }
    if (!notOriana) gold_train_price = 0;   // Lady Oriana trains for free
    if (!afterBattle) {
        if (chara->EXP->spending < exp_train_price || gold_train_price > PARTY->Gold) {
            if (gold_train_price) Gsprintf(Cstring(SkillTrainExpGCost), exp_train_price, gold_train_price);
            else Gsprintf(Cstring(SkillTrainExpCost), exp_train_price);
            ErrPopup(gGlobals.text);
            return;
        }
    } else {
        // after a battle training costs only XP
        if (chara->EXP->spending < exp_train_price) {
            Gsprintf(Cstring(SkillTrainExpCost), exp_train_price);
            ErrPopup(gGlobals.text);
            return;
        }
        gold_train_price = 0;
    }
    if (gold_train_price) Gsprintf(Cstring(SkillTrainExpGCostConfirm), exp_train_price, gold_train_price);
    else Gsprintf(Cstring(SkillTrainExpCostConfirm), exp_train_price);
    Color32 textColor;
    Color32 backColor;
    Color32_Set(&textColor, COLOR_WHITE);
    Color32_Set(&backColor, COLOR_TAN);
    WidgetChoiceDia* dia = new WidgetChoiceDia(2, gGlobals.text, 150, &textColor, &backColor, 0, 0, 0);
    BaseWidget* yes = WClipTXT(Cstring(Yes00));
    yes->AButtonFunc = WST_AButtonFunc;
    yes->varU16 = id;
    yes->varU8 = this->partyPicker;
    dia->AppendScrollMenu(yes);
    dia->AppendScrollMenu(WClipTXT(Cstring(No00)));
    dia->Update();
    WHANDLE->AddWidget(dia);
}

// The widget kind for the handler: a plain menu part.
u32 WidgetSkillTrain::GetNumber() {
    return WidgetN_Other;
}

// PORT (U113, Q95; Jeremy's report 2026-12-03-200823: "we should label if you can learn a skill or not. At the moment it
// just zeros out the xp cost ... 'Cannot train you further' if their skill lvl training cap is below the character's
// current level"): Confirm's refusals, in Confirm's order, for the trainer's cost lines (WidgetMenuSpells::GetPrices).
const char* WidgetSkillTrain::PortWhyNot(u16 id, u16 teacherLV) {
    CharSkills* skills = PARTY->Members[this->partyPicker]->Skills;
    u16 type = id >> 8;
    u16 sub = id & 0xFF;
    s8 level;
    switch (type) {
    case 0: level = skills->capSkillBaseMax(sub); break;
    case 1: level = skills->capWeaponBaseMax(sub); break;
    case 2: level = skills->capSheildBaseMax(); break;
    default: return NULL;
    }
    if (level == -1) return "Can't learn this";
    if (level >= (s32)teacherLV) return "Can't train you further";
    if (level >= SKILLMAXBASE) return "Already mastered";
    return NULL;
}
