// =============================================================================
// Menus: the party menu's health/gold box (WidgetHealthGold)
//
// The chosen member's health bar, HP, level and the party's gold; when another
// member is chosen the numbers fade over and the bar slides to the new length.
//
// Used by: WidgetDollMenu (the party menu).
//
// ROM: 0x3C650-0x3CF30 (Rev 1), yaml piece widget/HealthGoldWidget (a border
// inside widget/HealthGold; DollMenuPortraits comes first).
// Rev 1 notes: Update fades the OLD numbers out (the pseudocode had the new);
// it matches thanks to support's patch-mode win.
// =============================================================================
// BUILD: widget/HealthGoldWidget 3c650   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/widgets/DollMenu.h"
#include "ui/widgets/WidgetBorg8.h"
#include "ui/widgets/WidgetClipText.h"
#include "ui/GuiAnimation.h"
#include "ui/menuImages.h"
#include "gameclasses/entity.h"
#include "gameclasses/party.h"
#include "ui/font.h"
#include "lib/stringN64.h"
#include "port/battle_info.h"   // PORT (N6)
#include "gameclasses/CharStats.h"
#include "port/mods.h"   // PORT: the numbers' size with a mod's party page
#include "port/port_log.h"
#include "borg/Borgindecies.h"
#include <vector>

// PORT (Jeremy, 2026-12-12): with a mod's party page (its labels smaller, in the redrawn letters), the numbers beside
// them 30% smaller (20%, then 10% more), on the same baseline (asked once: the mods are chosen at start)
static void PortPartyNumber(WidgetClipText* t) {
    static int small = -1;
    if (small < 0) {
        std::vector<u8> bytes;
        small = Port_ModBorgFile(BORG8_PauseBGStats, 8, &bytes) ? 1 : 0;
    }
    if (!small) return;
    WidgetSubstruct_ClipText* sub = (WidgetSubstruct_ClipText*)t->substruct;
    sub->scale.x = sub->scale.y = 0.7f;
    t->posY += 1;   // (on the labels' baselines, Jeremy's screenshot; and the gold clear of the tabs under it)
}

#define BIG_PORTRAIT 40            // the chosen member's portrait size
#define SMALL_PORTRAIT 24          // the others'
#define HP_BAR_WIDTH 80
#define FADE_TIME 15
#define PORT_ROPE_ICON_H 12      // PORT: the rope's end marks' height, in game pixels

// PORT: a mod's mark (picture `index`) at one end of the rope (220, 27, HP_BAR_WIDTH x 10), or NULL: none
static WidgetBorg8* PortRopeIcon(WidgetMenu* page, s32 index, s16 ropeW, bool right) {
    if (!Port_ModHasPicture(index)) return NULL;
    WidgetBorg8* icon = WidgetB8(index);
    if (!icon || !icon->borg8) return NULL;
    float aspect = (float)icon->borg8->dat.Width / icon->borg8->dat.Height;
    s16 h = PORT_ROPE_ICON_H;
    s16 w = (s16)(h * aspect + 0.5f);
    icon->SetWidth(w);
    icon->SetHeight(h);
    icon->SetColor(0xFF, 0xFF, 0xFF, 0xFF);
    // (right: past a full rope, as far from it as the left one: Jeremy's report 2026-12-13-222108)
    icon->SetCoords(right ? 220 + ropeW + 1 : 220 - w - 1, 27 + 5 - h / 2);
    page->Link(icon);
    return icon;
}

// The box for this member.
WidgetHealthGold::WidgetHealthGold(CharSheet* chara) : WidgetMenu(), aniManage(7) {
    char buff[64];
    this->HpPercent = 0;
    this->HpPercent = (float)Entity::getHPCurrent(chara) / Entity::getHPMax(chara) * 80.0f;
    this->HPBar = WidgetB8(BORG8_HealthBar);
    this->HPBar->SetWidth(HP_BAR_WIDTH);
    this->HPBar->SetHeight(10);
    this->HPBar->SetCoords(220, 27);
    this->Link(this->HPBar);
    // PORT (Jeremy, 2026-12-13): a mod's marks at the rope's ends (his red potion left: HitPoints; his green one
    // right: Stamina), outside the rope and centred on its height; each drawn at its own shape
    s16 ropeW = HP_BAR_WIDTH;   // (a full rope's length: the faded rope behind is only the lost HP, Jeremy)
    this->portHpIcon = PortRopeIcon(this, PORT_PICTURE_ROPE_HP, ropeW, false);
    this->portStamIcon = PortRopeIcon(this, PORT_PICTURE_ROPE_STAM, ropeW, true);
    // PORT (N6): the stamina slice: a tinted band over the bar's right end (damage takes the stamina first), sized each Tick
    this->portChara = chara;
    this->portShownHp = Entity::getHPCurrent(chara);
    this->portStamina = NULL;
    this->portRingIcon = NULL;
    this->portRingBroken = NULL;
    // (U72: the rope itself in the stamina colour, not a flat band: a grey copy of the rope, tinted; U72b: a child
    // after the bar, so it is clipped with the page and fades with the bar)
    if (Port_BattleInfoOn()) {
        if (Borg8Header* rope = Port_BattleInfoStaminaRope(this->HPBar->borg8)) {
            this->portStamina = new WidgetBorg8(rope);
            this->portStamina->SetWidth(HP_BAR_WIDTH);
            this->portStamina->SetHeight(10);
            this->portStamina->SetCoords(220, 27);
            // (U105, Jeremy: the blue over the parchment was ugly: a notch in the rope instead, the rope's own braid
            // darkened, where the Stamina part (to its right, lost first) meets the rest)
            Color32 c;
            Port_BattleInfoNotchColor(&c);
            this->portStamina->SetColor(c.R, c.G, c.B, this->HPBar->col.A);
            this->portStamina->boundX0 = this->portStamina->boundX1 = 220;   // (nothing until the first Tick)
            this->Link(this->portStamina);
            // PORT (Jeremy, 2026-12-13): a mod's iron ring in the notch's place (over it: the notch is then kept empty);
            // placed each Tick, hidden where the notch would be
            this->portRingIcon = PortRopeIcon(this, PORT_PICTURE_ROPE_RING, ropeW, false);
            if (this->portRingIcon) this->portRingIcon->col.A = 0;
            // (Jeremy, 2026-12-14: no Stamina left: a broken ring, not none, so it reads as a cue, not a bug)
            this->portRingBroken = PortRopeIcon(this, PORT_PICTURE_ROPE_RING_BROKEN, ropeW, false);
            if (this->portRingBroken) this->portRingBroken->col.A = 0;
        }
    }
    sprintf(buff, "%u", Entity::GetLevel(chara));
    this->LevelText = new WidgetClipText(buff, 5);
    this->LevelText->SetCoords(223, 55);
    PortPartyNumber(this->LevelText);
    this->LevelText->SetColor(COLOR_RED1);
    this->Link(this->LevelText);
    sprintf(buff, "%d", PARTY->Gold);
    this->GoldText = new WidgetClipText(buff, 12);   // PORT FIX: 12 (was 10): room for any number
    this->GoldText->SetCoords(223, 69);
    PortPartyNumber(this->GoldText);
    this->GoldText->SetColor(COLOR_RED1);
    this->Link(this->GoldText);
    sprintf(buff, "%d", Entity::getHPCurrent(chara));
    this->CurrHPText = new WidgetClipText(buff, 4);
    this->CurrHPText->SetCoords(223, 41);
    PortPartyNumber(this->CurrHPText);
    this->CurrHPText->SetColor(COLOR_RED1);
    this->Link(this->CurrHPText);
    sprintf(buff, "%d", Entity::getHPMax(chara));
    this->MaxHPText = new WidgetClipText(buff, 4);
    this->MaxHPText->SetCoords(255, 41);
    PortPartyNumber(this->MaxHPText);
    this->MaxHPText->SetColor(COLOR_RED1);
    this->Link(this->MaxHPText);
}

// Nothing of its own to free (the base class frees the children).
WidgetHealthGold::~WidgetHealthGold() {
    if (this->portStamina) this->portStamina->borg8 = NULL;   // PORT (U72b): the grey rope is battle_info's, not a Borg
}

// Another member: slide the bar and fade the old numbers out and the new in.
void WidgetHealthGold::Update(CharSheet* chara) {
    GuiAnimationManager* fades = &this->aniManage;
    if (fades->present) {
        // finish the running fades first
        fades->Tick(10000);
        fades->Tick(10);
        fades->Tick(10);
    }
    this->portChara = chara;   // PORT (N6)
    this->portShownHp = Entity::getHPCurrent(chara);
    float ratio = (float)Entity::getHPCurrent(chara) / Entity::getHPMax(chara);
    s16 width = ratio * this->HPBar->GetWidth();
    if (this->HpPercent != width) fades->AddItem(new GuiAnimatorS16(&this->HpPercent, width, FADE_TIME, &double_array_0));
    char buff[64];
    // each number: the new text fades in, the old one out (and is then freed).
    // (old and fadeOut are new locals in each block, as the ROM's registers show)
    {
        WidgetClipText* old = this->LevelText;
        sprintf(buff, "%u", Entity::GetLevel(chara));
        this->LevelText = new WidgetClipText(buff, 3);
        this->LevelText->SetCoords(223, 55);
        PortPartyNumber(this->LevelText);
        this->LevelText->posX += this->posX;
        this->LevelText->boundX0 += this->posX;
        this->LevelText->boundX1 += this->posX;
        this->LevelText->SetColor(COLOR_RED1);
        this->LevelText->col.A = 0;
        fades->AddItem(new GuiAnimatorU8(&this->LevelText->col.A, 0xFF, FADE_TIME, &double_array_0));
        this->Link(this->LevelText);
        GuiAnimator* fadeOut = new GuiAnimatorU8(&old->col.A, 0, FADE_TIME, &double_array_0);
        fades->AddItem(new GuiAnimatorL(fadeOut, old));
    }
    {
        WidgetClipText* old = this->CurrHPText;
        sprintf(buff, "%u", Entity::getHPCurrent(chara));
        this->CurrHPText = new WidgetClipText(buff, 4);
        this->CurrHPText->SetCoords(223, 41);
        PortPartyNumber(this->CurrHPText);
        this->CurrHPText->posX += this->posX;
        this->CurrHPText->boundX0 += this->posX;
        this->CurrHPText->boundX1 += this->posX;
        this->CurrHPText->SetColor(COLOR_RED1);
        this->CurrHPText->col.A = 0;
        fades->AddItem(new GuiAnimatorU8(&this->CurrHPText->col.A, 0xFF, FADE_TIME, &double_array_0));
        this->Link(this->CurrHPText);
        GuiAnimator* fadeOut = new GuiAnimatorU8(&old->col.A, 0, FADE_TIME, &double_array_0);
        fades->AddItem(new GuiAnimatorL(fadeOut, old));
    }
    {
        WidgetClipText* old = this->MaxHPText;
        sprintf(buff, "%u", Entity::getHPMax(chara));
        this->MaxHPText = new WidgetClipText(buff, 4);
        this->MaxHPText->SetCoords(255, 41);
        PortPartyNumber(this->MaxHPText);
        this->MaxHPText->posX += this->posX;
        this->MaxHPText->boundX0 += this->posX;
        this->MaxHPText->boundX1 += this->posX;
        this->MaxHPText->SetColor(COLOR_RED1);
        this->MaxHPText->col.A = 0;
        fades->AddItem(new GuiAnimatorU8(&this->MaxHPText->col.A, 0xFF, FADE_TIME, &double_array_0));
        this->Link(this->MaxHPText);
        GuiAnimator* fadeOut = new GuiAnimatorU8(&old->col.A, 0, FADE_TIME, &double_array_0);
        fades->AddItem(new GuiAnimatorL(fadeOut, old));
    }
}

// Run the fades and cut the bar to its length.
u8 WidgetHealthGold::Tick() {
    // PORT (Jeremy's report 2026-12-14-182633): HP that changed with the page open (a shop's haggle takes the best
    // Merchant's Stamina as it opens, after this box was made) moved the ring but not the numbers or the rope
    if (this->portChara && !this->aniManage.present && Entity::getHPCurrent(this->portChara) != this->portShownHp)
        this->Update(this->portChara);
    this->aniManage.Tick(1);
    this->HPBar->boundX0 = this->HPBar->posX;
    this->HPBar->boundX1 = this->HPBar->posX + this->HpPercent;
    if (this->portStamina && this->portChara) {   // PORT (N6, U72b, U105): the notch where the Stamina part begins
        float stamW = (float)CharStats::getModded(this->portChara->Stats, STAT_STAM) / Entity::getHPMax(this->portChara) *
                      this->HPBar->GetWidth();
        if (stamW > this->HpPercent) stamW = this->HpPercent;
        if (stamW < 0) stamW = 0;
        WidgetBorg8* s = this->portStamina;
        s->SetCoords(this->HPBar->posX, this->HPBar->posY);   // (the whole rope's place: only the notch is inside the bounds)
        s16 at = this->HPBar->posX + this->HpPercent - (s16)(stamW + 0.5f);   // HP to the left, Stamina to the right
        bool shown = stamW >= 1.0f && at > this->HPBar->posX;   // (no Stamina left, or nothing but Stamina: no notch)
        s->boundX0 = shown ? at - 1 : at;
        s->boundX1 = shown ? at + 1 : at;
        if (WidgetBorg8* ring = this->portRingIcon) {   // PORT: the ring centred on the split; the notch left empty
            ring->SetCoords(at - ring->GetWidth() / 2, ring->posY);
            ring->col.A = shown ? this->HPBar->col.A : 0;
            s->boundX0 = s->boundX1 = at;
        }
        if (WidgetBorg8* broken = this->portRingBroken) {   // PORT: no Stamina left: the broken ring at the HP's end
            bool none = stamW < 1.0f && this->HpPercent >= 1;
            s16 end = this->HPBar->posX + this->HpPercent;
            broken->SetCoords(end - broken->GetWidth() / 2, broken->posY);
            broken->col.A = none ? this->HPBar->col.A : 0;
        }
        s->boundY0 = this->HPBar->boundY0;
        s->boundY1 = this->HPBar->boundY1;
        s->col.A = this->HPBar->col.A;
        // PORT (Jeremy's report 2026-12-14-182932: a line showed behind the broken ring): bounds of no width still
        // draw a column; a notch not wanted (none, or a mod's ring in its place) is see-through instead
        if (!shown || this->portRingIcon) s->col.A = 0;
    }
    if (this->portHpIcon) this->portHpIcon->col.A = this->HPBar->col.A;   // PORT: the marks fade with the rope
    if (this->portStamIcon) this->portStamIcon->col.A = this->HPBar->col.A;
    return TickChildren();
}

// Draws the children.
Gfx* WidgetHealthGold::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    // PORT (Jeremy's report 2026-12-14-174248: the green potion cut off in a shop): the span it is drawn within, in
    // the log when it stops short of the page's edge (the rope's marks reach x 310)
    static s16 lastX0 = -32768, lastX1 = -32768;
    if ((x0 != lastX0 || x1 != lastX1) && x1 > 290 && x1 < SCREEN_WIDTH) {   // (short of the page's edge only)
        lastX0 = x0;
        lastX1 = x1;
        Port_Log("party page: the HitPoints box drawn within x %d to %d", x0, x1);
    }
    RENDERCHILDREN();
}

// Are the fades still running?
u32 WidgetHealthGold::GetAnimationCount() {
    return this->aniManage.present;
}
