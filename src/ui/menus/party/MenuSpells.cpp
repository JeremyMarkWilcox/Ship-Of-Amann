// =============================================================================
// Menus: the trainer section of the party menu (WidgetMenuSpells)
//
// At a trainer, the party menu shows two training lists side by side with the
// party's own lists: the spells and the skills the trainer teaches. Left/right
// slide between them; under them it shows the XP and gold the highlighted
// lesson costs and the XP the member has left. Lady Oriana trains for free, so
// no gold cost is shown at her place.
//
// Used by: WidgetDollMenu at a trainer (pauseMenuState == Train).
//
// ROM: 0x32640-0x33190 (Rev 1), yaml piece unk_32640.
// =============================================================================
// BUILD: unk_32640 32640   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/widgets/PauseWidget.h"
#include "ui/widgets/DollMenu.h"
#include "ui/widgets/WidgetTrainShop.h"
#include "ui/widgets/WidgetBorg8.h"
#include "ui/widgets/WidgetClipText.h"
#include "ui/widgets/WidgetScrollMenu.h"
#include "ui/widgets/Utilities.h"
#include "ui/GuiAnimation.h"
#include "gameclasses/spells.h"
#include "gameclasses/entity.h"
#include "ui/font.h"
#include "lib/stringN64.h"

#define TRAIN_X 20                 // where the shown training list sits
#define TRAIN_Y 88
#define TRAIN_SLIDE 140            // how far a list slides on left/right

// Builds the trainer section (see InitMenu).
WidgetMenuSpells::WidgetMenuSpells(DollMenuLists* lists, u8 sel) : WidgetMenu(), aniHandle(4) {
    InitMenu(lists, sel);
}

// Also frees the trainer's spell book and skills.
WidgetMenuSpells::~WidgetMenuSpells() {
    PauseVars* pause = &gGlobals.pause;
    // PORT: the trainer's skills and spells come from the game heap (init_skill_trainer's ALLOC). The ROM's `delete`
    // was the game heap's free (it replaced operator delete); the port's `delete` is the system's, and handed these
    // to it: closing any trainer's page crashed (Windows ended the game with no report). Neither class has a
    // destructor, so FREE is what the N64 did.
    if (pause->shopSkills) {
        FREE(pause->shopSkills, 0);
    }
    if (pause->ShopSpells) {
        pause->ShopSpells->Clear();
        FREE(pause->ShopSpells, 0);
    }
}

// Background, title, the two training lists and the cost texts.
void WidgetMenuSpells::InitMenu(DollMenuLists* list, u8 sel) {
    this->lists = list;
    this->selected = sel;
    u8 picker = gPartyPicker;
    this->count = 0;
    this->partyPicker = picker;
    WidgetBorg8* shadow = WidgetB8(BORG8_BarterBGShadow);
    shadow->SetCoords(5, 60);
    this->Link(shadow);
    this->background = WidgetB8(BORG8_BarterBG);
    this->background->SetCoords(0, 58);
    this->Link(this->background);
    WidgetBorg8* title = WidgetB8(BORG8_TitleTrain);
    title->SetCoords(90 - (title->GetWidth() >> 1), 86 - title->GetHeight());
    this->Link(title);
    WidgetSpellTrain* spellList = new WidgetSpellTrain(true);
    this->spells = spellList;
    this->SpellSkills[this->count++] = spellList;
    this->Link(spellList);
    WidgetSkillTrain* skillList = new WidgetSkillTrain(true);
    this->skills = skillList;
    this->SpellSkills[this->count++] = skillList;
    this->Link(skillList);
    this->SpellSkills[this->selected]->SetCoords(TRAIN_X, TRAIN_Y);
    if (this->selected >= this->count) this->selected = 0;
    for (s32 i = 0; i < this->count; i++) {
        if (i != this->selected) this->SpellSkills[i]->SetCoords(-120, TRAIN_Y);
        this->SpellSkills[i]->boundX0 = 20;
        this->SpellSkills[i]->boundX1 = 157;
        this->SpellSkills[i]->boundY0 = TRAIN_Y;
        this->SpellSkills[i]->boundY1 = 166;
        this->SpellSkills[i]->Tick();
        this->SpellSkills[i]->scrollMenu->Update();
    }
    this->expCost = new WidgetClipText(NULL, 32);   // PORT (U113): 32 (was 20), room for "Can't train you further"
    this->expCost->SetColor(COLOR_RED1);
    this->expCost->SetCoords(30, 169);
    this->Link(this->expCost);
    this->expRemain = new WidgetClipText(NULL, 32);   // PORT FIX: 32 (was 20): "XP Remaining: 100000" and its end wrote past it
    this->expRemain->SetColor(COLOR_RED1);
    this->expRemain->SetCoords(30, this->expCost->posY + this->expCost->GetHeight());
    this->Link(this->expRemain);
    this->goldCost = new WidgetClipText(NULL, 32);
    this->goldCost->SetColor(COLOR_RED1);
    this->goldCost->SetCoords(30, this->expRemain->posY + this->expRemain->GetHeight());
    this->Link(this->goldCost);
    GetPrices();
}

// Show the XP and gold the highlighted lesson costs, and the XP left.
void WidgetMenuSpells::GetPrices() {
    BaseWidget* entry = this->SpellSkills[this->selected]->AFunc();
    this->partyPicker = gPartyPicker;
    // PORT (U113, Q95): a lesson the member can't buy says why on the cost lines (the game's own refusal, which it gave
    // only on A; the lines showed "XP Cost: 0"), and the trainer's rows they can't buy are faded
    PortFadeLessons();
    const char* why = NULL;
    if (entry && entry->AFunc())
        why = this->lists->menus[this->lists->menuIndex]->PortWhyNot(entry->varU16, entry->AFunc()->varU16);
    if (why) {
        snprintf(Utilities::GetWidgetText(this->expCost), 32, "%s", why);
        sprintf(Utilities::GetWidgetText(this->goldCost), " ");
    } else if (entry) {
        WidgetTrainShop* list = this->lists->menus[this->lists->menuIndex];
        s32 exp = list->GetExpPrice(entry->varU16);
        s32 gold = this->lists->menus[this->lists->menuIndex]->GetGoldPrice(entry->varU16);
        if (exp == -1) sprintf(Utilities::GetWidgetText(this->expCost), Cstring(ExpCostMax));
        else sprintf(Utilities::GetWidgetText(this->expCost), Cstring(ExpCost), exp);
        if (gGlobals.playerCharStruct.current_shopkeep != entityList[EntInd_Oriana] + (DB_ENTITY << 8))   // Lady Oriana
            sprintf(Utilities::GetWidgetText(this->goldCost), Cstring(GoldCost), gold);
        else sprintf(Utilities::GetWidgetText(this->goldCost), " ");   // Oriana trains for free
    } else {
        sprintf(Utilities::GetWidgetText(this->expCost), " ");
        sprintf(Utilities::GetWidgetText(this->goldCost), " ");
    }
    sprintf(Utilities::GetWidgetText(this->expRemain), Cstring(ExpRemain),
            PARTY->Members[this->partyPicker]->EXP->spending);
}

// PORT (U113): the trainer's shown rows the member can't buy faded (the highlight keeps its own colours).
void WidgetMenuSpells::PortFadeLessons() {
    WidgetTrainShop* lessons = this->SpellSkills[this->selected];
    WidgetTrainShop* own = this->lists ? this->lists->menus[this->lists->menuIndex] : NULL;
    if (!lessons || !lessons->scrollMenu || !own) return;
    WSMSub* sub = (WSMSub*)lessons->scrollMenu->substruct;
    for (u16 i = 0; i < sub->numChoices; i++) {
        BaseWidget* row = sub->items[i];
        if (!row || i == sub->highlight) continue;
        bool no = row->AFunc() && own->PortWhyNot(row->varU16, row->AFunc()->varU16);
        row->SetColor(lessons->scrollMenu->col.R, lessons->scrollMenu->col.G, lessons->scrollMenu->col.B,
                      no ? 110 : lessons->scrollMenu->col.A);
    }
}

// Drawn in the narrow font.
Gfx* WidgetMenuSpells::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    SlimFont;
    Gfx* ret = RenderChildren(g, x0, y0, x1, y1);
    NormalFont;
    return ret;
}

// Runs the slide animation and the children in the slim font.
u8 WidgetMenuSpells::Tick() {
    SlimFont;
    this->aniHandle.Tick(1);
    u8 state = TickChildren();
    NormalFont;
    return state;
}

// Is a list still sliding?
u32 WidgetMenuSpells::isAnimating() {
    return this->aniHandle.present;
}

// Remembers the chosen member.
void WidgetMenuSpells::setPartyPicker() {
    this->partyPicker = gPartyPicker;
}

// Left (dir 0) / right (dir 1): slide to the other training list.
void WidgetMenuSpells::DHorizontal(u8 dir) {
    if (isAnimating()) return;
    s16 slide = TRAIN_SLIDE;
    u8 next;
    if (dir == 0) {
        next = (this->selected + this->count + 1) % this->count;
    } else {
        slide = -TRAIN_SLIDE;
        next = (this->selected + this->count - 1) % this->count;
    }
    this->SpellSkills[next]->posX = TRAIN_X - slide;
    this->aniHandle.AddItem(new GuiAnimatorS16(&this->SpellSkills[next]->posX,
                                               this->SpellSkills[this->selected]->posX, 20, &double_array_0));
    this->aniHandle.AddItem(new GuiAnimatorS16(&this->SpellSkills[this->selected]->posX,
                                               slide + this->SpellSkills[this->selected]->posX, 20,
                                               &double_array_0));
    this->selected = next;
    GetPrices();
    SetHighlight();
}

// Highlight, in the party's own list, the entry that matches the lesson.
BaseWidget* WidgetMenuSpells::SetHighlight() {
    WSMSub* sub = (WSMSub*)this->SpellSkills[this->selected]->scrollMenu->substruct;
    BaseWidget* old = this->lists->menus[this->lists->menuIndex]->scrollMenu->AFunc();
    if (old) {
        old->SetColor(COLOR_RED1);
        old->Tick();
    }
    if (sub->numChoices) return this->lists->menus[this->lists->menuIndex]->SetHighlight(sub->items[sub->highlight]->varU16);
    return this->lists->menus[this->lists->menuIndex]->SetHighlight(0xFFFF);
}

// The widget kind for the handler: a plain menu part.
u32 WidgetMenuSpells::GetNumber() {
    return WidgetN_Other;
}
