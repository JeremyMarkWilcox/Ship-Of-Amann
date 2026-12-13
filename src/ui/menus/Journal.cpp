// =============================================================================
// Menus: the journal
//
// The journal lists the story entries the player has unlocked. All entries
// sit in one encrypted block in the ROM: each is a 2-byte length followed by
// its text, and the text starts with the number of the event flag that
// unlocks it ("1234 text..."). The block ends with "*****". Shown entries go
// into a scroll list with scroll arrows; the newest entry is highlighted.
// The list fades out at its top and bottom edges: Render draws strips of the
// background over it with less and less transparency.
// (The original file name was ./menus/journal.cpp.)
//
// Used by: the pause menu (journal page) and the "new journal entry" popup.
//
// ROM: 0x52C20-0x53B30 (Rev 1)
// =============================================================================
// BUILD: widget/Journal 52c20

#include "globals.h"
#include "game/game.h"
#include "lib/stringDecrypt.h"
#include "ui/widgets/JournalWidget.h"
#include "ui/widgets/WidgetBorg8.h"
#include "ui/widgets/WidgetClipText.h"
#include "ui/widgets/WidgetScrollList.h"
#include "game/eventFlag.h"
#include "engine/heapN64.h"
#include "engine/romcopy.h"
#include "lib/stringN64.h"
#include "port/rom_offsets.h"   // PORT: ROM positions as offsets
#include "port/guide.h"         // PORT (V1): the quest guide's "Next:" lines
#include "port/mods.h"          // PORT (2026-12-13): Jeremy's quest icons in front of the guide lines

#define FILENAME "./menus/journal.cpp"

// Start and end of the journal text block in the cartridge ROM (set by the linker).
// PORT (U56, Jeremy 2026-11-26): a quest guide line in the journal: the text in the journal's own ink, its first
// `prefix` characters ("<diamond> Main:" or "<diamond> Side:", a line of their own above the hint) drawn again on top in the step's colour (gold for the
// main quest, blue for a side one; the word too, for colour-blind players). The font's '_' is its diamond.
// (2026-12-13) With a mod's quest icon (port/mods.h), the icon in front of the label, in the page's margin left of
// the line (Jeremy's report: the label's leading spaces don't move it, so the icon sat under the word), 9 game px,
// as drawn; the label without its diamond.
class JournalGuideLine : public WidgetClipText {
public:
    char prefix[16];
    u8 r, g, b;
    WidgetBorg8* icon = nullptr;
    JournalGuideLine(const char* text, const char* pre, u8 red, u8 green, u8 blue, s32 iconIndex = -1)
        : WidgetClipText(text, 400) {
        snprintf(prefix, sizeof prefix, "%s", pre);
        r = red;
        g = green;
        b = blue;
        if (iconIndex >= 0) {   // (at its own size: the scroll 9 x 9, the crown 10 x 8)
            icon = WidgetB8(iconIndex);
            if (icon->borg8) {
                icon->SetWidth(icon->borg8->dat.Width);
                icon->SetHeight(icon->borg8->dat.Height);
            }
        }
    }
    ~JournalGuideLine() { delete icon; }
    Gfx* Render(Gfx* gfx, s16 x0, s16 y0, s16 x1, s16 y1) override {
        gfx = WidgetClipText::Render(gfx, x0, y0, x1, y1);   // the whole line in the ink
        if (icon) {
            icon->posX = posX - (s16)icon->GetWidth() - 2;
            icon->posY = posY + (8 - (s16)icon->GetHeight()) / 2;   // (its middle on the label's)
            // (in the margin: the line's and the list's left edges would clip it away, so they're moved out for it;
            // top and bottom still clip as the line does, for the scrolling)
            icon->boundX0 = icon->posX, icon->boundX1 = posX, icon->boundY0 = boundY0, icon->boundY1 = boundY1;
            icon->SetColor(255, 255, 255, (u8)(col.A * fadeFloatMirror));
            gfx = icon->Render(gfx, icon->posX, y0, x1, y1);
        }
        WidgetSubstruct_ClipText* sub = (WidgetSubstruct_ClipText*)substruct;
        s32 left = boundX0 < x0 ? x0 : boundX0, right = x1 < boundX1 ? x1 : boundX1;
        s32 top = boundY0 < y0 ? y0 : boundY0, bottom = y1 < boundY1 ? y1 : boundY1;
        float a = col.A * fadeFloatMirror;
        if (!font_pointer || a <= 0.0f || right < posX || sub->clipRight < left || bottom < posY) return gfx;
        u8 keep[4] = { font_pointer->col.R, font_pointer->col.G, font_pointer->col.B, font_pointer->col.A };
        font_pointer->col.R = (u8)(r * fadeFloatMirror);
        font_pointer->col.G = (u8)(g * fadeFloatMirror);
        font_pointer->col.B = (u8)(b * fadeFloatMirror);
        font_pointer->col.A = (u8)a;
        Font::PrintMain(font_pointer, &gfx, prefix, posX, posY, sub->clipLeft, sub->clipRight, left, top, right, bottom,
                        sub->scale.x, sub->scale.y);
        font_pointer->col.R = keep[0];
        font_pointer->col.G = keep[1];
        font_pointer->col.B = keep[2];
        font_pointer->col.A = keep[3];
        return gfx;
    }
};

static u8* const journal_ROM_START = ROM_PTR(u8, journal_ROM_START_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC
static u8* const journal_ROM_END = ROM_PTR(u8, journal_ROM_END_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC

// base to the power of exp.
int some_char_to_int_parsing(int base, u32 exp) {
    int result = 1;
    for (u32 i = 0; i < exp; i++) result *= base;
    return result;
}

// Read a decimal number (an event flag) from a string.
u32 StringToFlag(char *str) {
    u16 len = strlen(str);
    u32 flag = 0;
    for (u16 i = 0; i < len; i++) flag += ((u8)str[(len - 1) - i] - '0') * some_char_to_int_parsing(10, i);
    return flag;
}

// Make the journal; `newest` is the entry to highlight (-1: the last one).
Journal::Journal(s16 newest) : WidgetMenu() {
    InitMenu(newest);
}

// Destructor: nothing of its own to free.
Journal::~Journal() {}

// Build the background, the entry list and the scroll arrows.
void Journal::InitMenu(s16 newest) {
    col.A = 0;
    background = WidgetB8(BORG8_JournalBG);
    background->SetCoords(0, 0);
    background->SetColor(0xFF, 0xFF, 0xFF, 0);
    Link(background);
    Load(newest);
    WSLSub *list = (WSLSub *)scrollList->substruct;
    list->vSpace = 4;
    if (list->itemCount == 1) {
        // only the blank first line: say the journal is empty
        BaseWidget *empty = WClipTXT(Cstring(JournalEmpty));
        empty->SetColor(98, 70, 60, 0xFF);
        scrollList->AddEntry(empty);
    }
    // PORT (V1, Q34): the quest guide's current steps after the newest entry. U56 (Jeremy, 2026-11-26): in the
    // journal's ink, each led by a diamond and "Main:" (gold) or "Side:" (blue); were "Next:" / "Also:", the whole line
    // gold or blue
    if (Port_GuideOn()) {
        int cur[16];
        int n = Port_GuideCurrent(cur, 16);
        if (n) scrollList->AddEntry(WClipTXT("  "));
        for (int i = 0; i < n; i++) {
            const PortGuideStep* s = Port_GuideStep(cur[i]);
            s32 icon = s->main ? PORT_PICTURE_QUEST_MAIN : PORT_PICTURE_QUEST_SIDE;
            if (!Port_ModHasPicture(icon)) icon = -1;
            const char* pre = s->main ? (icon >= 0 ? "Main:" : "_ Main:") : (icon >= 0 ? "Side:" : "_ Side:");
            char text[96];
            snprintf(text, sizeof text, "%s\n%s", pre, s->hint);   // (the hint on the line under its label: Jeremy, neater)
            BaseWidget* line = s->main ? new JournalGuideLine(text, pre, 176, 124, 16, icon)
                                       : new JournalGuideLine(text, pre, 40, 70, 160, icon);
            line->SetColor(98, 70, 60, 0xFF);   // (the journal's ink, as its entries)
            scrollList->AddEntry(line);
        }
    }
    scrollList->AddEntry(WClipTXT("  "));
    scrollList->Tick();
    if (newest == -1) list->itemHighlight = list->itemCount - 1;
    else list->items[list->itemHighlight]->SetColor(130, 80, 140, 0xFF);
    // scroll down so the highlighted entry is visible
    BaseWidget *entry = list->items[list->itemHighlight];
    if (entry->posY + entry->GetHeight() - scrollList->posY > scrollList->boundY1 - scrollList->boundY0)
        list->yCurr = list->yTarget = (scrollList->boundY1 - scrollList->boundY0) - scrollList->GetHeight();
    arrowU = WidgetB8(BORG8_LongUpArrow);
    arrowD = WidgetB8(BORG8_LongDownArrow);
    Arrows = new WidgetScrollArrows(scrollList, arrowU, arrowD, -1);
    Arrows->SetCoords(247, 30);
    Arrows->SetColor(COLOR_RED1);
    ((WSA_Sub *)Arrows->substruct)->bottom = 30;
    Link(Arrows);
    fadeIn = Journal_FadeIn;
    fadeOut = Journal_FadeOut;
    Controller::GetDelay(0);
}

// Add an entry if its event flag is set. The text starts with the flag's
// number and a space. Returns true if it was added.
u8 Journal::ShowTriggeredEntry(char *txt) {
    char *text = txt;
    while (*text != ' ') text++;
    *text++ = '\0';
    u32 flag = StringToFlag(txt);
    if (getEventFlag(flag)) {
        WidgetClipText *line = WClipTXT(text);
        line->varU16 = flag;
        line->SetColor(98, 70, 60, 0xFF);
        scrollList->AddEntry(line);
        return true;
    }
    return false;
}

// Read the journal block from the ROM and add the unlocked entries.
void Journal::Load(s32 newest) {
    char *buffer = (char *)HALLOC(journal_ROM_END - journal_ROM_START, 224);
    ROMCOPYS(buffer, journal_ROM_START, journal_ROM_END - journal_ROM_START, 233);
    scrollList = new WidgetScrollList(100);
    scrollList->SetCoords(64, 30);
    scrollList->boundX0 = 64;
    scrollList->boundX1 = 245;
    scrollList->boundY0 = 30;
    scrollList->boundY1 = 220;
    Link(scrollList);
    scrollList->AddEntry(WClipTXT("  "));
    WSLSub *list = (WSLSub *)scrollList->substruct;
    // the entries end at "*****"
    u32 end = 0;
    while (buffer[end] != '*' || buffer[end + 1] != '*' || buffer[end + 2] != '*' || buffer[end + 3] != '*' ||
           buffer[end + 4] != '*')
        end++;
    u16 index = 0;
    for (u32 pos = 0; pos < end; index++) {
        // a big-endian 2-byte length, then the encrypted text
        char *hi = &buffer[pos++];
        char *lo = &buffer[pos++];
        u16 len = (*hi << 8) & ~0xFF;   // (a 16-bit length, as in the original)
        len |= *lo;
        char text[0x2000];
        N64memset(text, 0, sizeof(text));
        for (u16 i = 0; i < len; i++, pos++) text[i] = buffer[pos];
        decrypt_string(text, 0, 0, len);
        if (ShowTriggeredEntry(text) && newest != -1 && index == newest) {
            list->itemHighlight = list->itemCount - 1;
            newestJournal = -1;
        }
    }
    HFREE(buffer, 306);
}

// Pass the journal's transparency on to its parts.
u8 Journal::Tick(void) {
    Arrows->col.A = col.A;
    scrollList->col.A = col.A;
    background->col.A = col.A;
    return TickChildren();
}

// Up and down scroll the list.
BaseWidget *Journal::Control(controller_aidyn *cont) {
    BaseWidget *w = BaseWidget::Control(cont);
    if (w) return w;
    if (cont->held & (ANA_UP | D_UP)) return UpFunc();
    if (cont->held & (ANA_DOWN | D_DOWN)) return DownFunc();
    return NULL;
}

// Draw the journal, then fade the list's top and bottom edges by drawing
// strips of the background over them.
Gfx *Journal::Render(Gfx *g, s16 x0, s16 y0, s16 x1, s16 y1) {
    g = RenderChildren(g, x0, y0, x1, y1);
    // remember the background's bounds and transparency
    u8 alpha = background->col.A;
    s16 bx0 = background->boundX0;
    background->boundX0 = 62;
    s16 bx1 = background->boundX1;
    s16 by1, by0;
    by0 = background->boundY0;
    by1 = background->boundY1;
    background->boundX1 = 245;
    background->col.A = alpha * 0.125;
    background->boundY0 = 37;
    background->boundY1 = 40;
    g = background->Render(g, x0, y0, x1, y1);
    background->col.A = alpha * 0.25;
    background->boundY0 = 35;
    background->boundY1 = 37;
    g = background->Render(g, x0, y0, x1, y1);
    background->col.A = alpha * 0.5;
    background->boundY0 = 33;
    background->boundY1 = 35;
    g = background->Render(g, x0, y0, x1, y1);
    background->col.A = alpha * 0.75;
    background->boundY0 = 28;
    background->boundY1 = 33;
    g = background->Render(g, x0, y0, x1, y1);
    background->col.A = alpha * 0.125;
    background->boundY0 = 210;
    background->boundY1 = 213;
    g = background->Render(g, x0, y0, x1, y1);
    background->col.A = alpha * 0.25;
    background->boundY0 = 213;
    background->boundY1 = 215;
    g = background->Render(g, x0, y0, x1, y1);
    background->col.A = alpha * 0.5;
    background->boundY0 = 215;
    background->boundY1 = 217;
    g = background->Render(g, x0, y0, x1, y1);
    background->col.A = alpha * 0.75;
    background->boundY0 = 217;
    background->boundY1 = 220;
    g = background->Render(g, x0, y0, x1, y1);
    // put the background back
    background->boundX0 = bx0;
    background->boundX1 = bx1;
    background->boundY0 = by0;
    background->boundY1 = by1;
    background->col.A = alpha;
    return g;
}

// Widget type number.
u32 Journal::GetNumber(void) {
    return WidgetN_Other;
}

// Fade the journal in, then mark it as open.
u8 Journal_FadeIn(BaseWidget *w) {
    if (w->col.A < 195) w->col.A += 60;
    else {
        w->col.A = 0xFF;
        w->state = 2;
    }
    w->Tick();
    return w->state;
}

// Fade the journal out, then mark it as closed.
u8 Journal_FadeOut(BaseWidget *w) {
    if (w->col.A > 60) w->col.A -= 60;
    else {
        w->col.A = 0;
        w->state = 6;
    }
    w->Tick();
    return w->state;
}

// Up: scroll the list up.
BaseWidget *Journal::UpFunc(void) {
    return scrollList->UpFunc();
}

// Down: scroll the list down.
BaseWidget *Journal::DownFunc(void) {
    return scrollList->DownFunc();
}

// A closes the journal.
BaseWidget *Journal::AFunc(void) {
    state = 5;
    return NULL;
}

// B closes the journal.
BaseWidget *Journal::BFunc(void) {
    state = 5;
    return NULL;
}

// Start closes the journal.
BaseWidget *Journal::StartFunc(void) {
    state = 5;
    return NULL;
}
