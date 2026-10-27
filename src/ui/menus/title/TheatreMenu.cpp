// =============================================================================
// UI menus: the theatre (cinematics replay menu)
//
// The "Theatre" page of the options menu lists the game's cinematics. Each
// one the player has already seen (its event flag is set) can be chosen to
// watch it again; the others show as a row of dashes. The list of titles is
// an encrypted text block in the ROM.
// (The original file name was ./menus/theatermenu.cpp.)
//
// Used by: the options menu (WidgetOptionsMenu::InitTheatreMenu).
//
// ROM: 0x44EE0-0x454A0 (Rev 1); yaml name "theatreMenu"
// All 8 functions match.
// Its button functions are in TheatreMenuControl.cpp (the next file in the ROM).
// =============================================================================
// BUILD: theatreMenu 44ee0

#define FILENAME "./menus/theatermenu.cpp"

#include "globals.h"
#include "ui/widgets/theatreMenu.h"
#include "ui/widgets/JournalWidget.h"
#include "ui/widgets/optionsMenu.h"
#include "lib/stringDecrypt.h"
#include "game/eventFlag.h"
#include "world/ZoneEngine.h"
#include "port/theatre.h"   // PORT (K4, B06)
#include "port/rom_offsets.h"   // PORT: ROM positions as offsets

// The encrypted cinematic titles in the ROM: entries of a length byte and that
// many bytes ("<flag name> <title>"), ended by "*****".
static u8* const cinematic_titles = ROM_PTR(u8, cinematic_titles_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC
static u8* const cinematic_titles_end = ROM_PTR(u8, cinematic_titles_end_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC

// The cinematics that can be replayed, with the event flag that unlocks each
// (ended by a 0 flag; its data is still in the ROM's data block).
theatreFlag gTheatreFlags[8];  // PORT: was extern (N64 data block). initial values from ROM 0xDF710, filled at start-up (port/data_image.h) (size from the N64 layout)

// The menu's own data.
#define TheatreSub ((TMSub*)this->substruct)

// Make the theatre menu.
TheatreMenu::TheatreMenu() : WidgetMenu() {
    InitMenu();
}

// Free the theatre menu (the list itself is one of its children).
TheatreMenu::~TheatreMenu() {
    TMSub* sub = TheatreSub;
    sub->scroll = NULL;
    delete sub;
    substruct = NULL;
}

// Make the title picture and the list of cinematics, and set the buttons.
void TheatreMenu::InitMenu() {
    TMSub* sub = new TMSub;
    substruct = sub;
    Controller::GetDelay(0);
    sub->scroll = new WidgetScrollMenu(10);
    Utilities::SetScrollMenuColors(sub->scroll, 0x67, 0x40, 0x40, 0xFF, 0xC5, 0xAE, 0xB0, 0xFF, 15);
    sub->scroll->SetColor(COLOR_BROWN1);
    WidgetBorg8* title = WidgetB8(BORG8_TitleTheater);
    title->SetCoords(SCREEN_CENTERW - (title->GetWidth() >> 1), 50);
    Link(title);
    sub->scroll->SetCoords(SCREEN_CENTERW, 90);
    LoadOptionStrings();
    // (an empty list says so; it can't really happen, as locked entries show dashes)
    if (((WSMSub*)sub->scroll->substruct)->numChoices == 0)
        sub->scroll->Append(WClipTXT(Cstring(NoCutscenes)));
    Utilities::SetArrayVSpace(sub->scroll, 5);
    sub->scroll->SetFlags(4);
    sub->scroll->Tick();
    Link(sub->scroll);
    LeftButtonFunc = TheatreMenu_LeftFunc;
    RightButtonFunc = TheatreMenu_RightFunc;
    UpButtonFunc = TheatreMenu_UpFunc;
    DownButtonFunc = TheatreMenu_DownFunc;
    StartButtonFunc = TheatreMenu_StartFunc;
    AButtonFunc = TheatreMenu_AFunc;
    BButtonFunc = TheatreMenu_BFunc;
    Tick();
}

// Draw the menu (not while the Controller Pak menu is open).
Gfx* TheatreMenu::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    if (gOptionsMenuContPak) return g;
    return RenderChildren(g, x0, y0, x1, y1);
}

// One frame (nothing while the Controller Pak menu is open).
u8 TheatreMenu::Tick() {
    if (gOptionsMenuContPak) return WidgetS_Running;
    return TickChildren();
}

// Add one entry ("<flag name> <title>"): the title if its flag is set, else dashes.
void TheatreMenu::AddAvailableCinematics(char* str) {
    TMSub* sub = TheatreSub;
    if (sub->scroll == NULL) return;
    // split the flag name from the title (str then points at the title)
    char* name = str;
    while (*str != ' ') str++;
    *str++ = '\0';
    u32 flag = StringToFlag(name);
    if (getEventFlag(flag) || Port_TheatreUnlocked(flag)) {   // PORT (K4, B06): or unlocked beside the pak
        BaseWidget* entry = WClipTXT(str);
        sub->scroll->Append(entry);
        entry->varU16 = flag;
        entry->AButtonFunc = choose_cinematic;
    } else {
        sub->scroll->Append(WClipTXT("----------------"));
    }
}

// Read the cinematic titles from the ROM, decrypt them and add an entry for each.
void TheatreMenu::LoadOptionStrings() {
    char text[256];
    u32 size = cinematic_titles_end - cinematic_titles;
    u8* titles = (u8*)HALLOC(size, 183);
    ROMCOPYS(titles, cinematic_titles, size, 192);
    // the list ends with "*****"
    u32 end = 0;
    while (titles[end] != '*' || titles[end + 1] != '*' || titles[end + 2] != '*' || titles[end + 3] != '*' ||
           titles[end + 4] != '*') {
        end++;
    }
    for (u32 pos = 0; pos < end;) {
        u8 length = titles[pos++];
        N64memset(text, 0, sizeof(text));
        // written this way to match the original: a do/while inside an if (a for loop
        // reads the source byte before it moves i)
        if (length != 0) {
            u8 i = 0;
            do {
                text[i] = titles[pos];
                i++;
                pos++;
            } while (i < length);
        }
        decrypt_string(text, 0, 0, length);
        AddAvailableCinematics(text);
    }
    HFREE(titles, 225);
}

// The widget type number.
u32 TheatreMenu::GetNumber() {
    return WidgetN_Other;
}

// PORT: fills this file's data-block globals at start-up (generated; see port/data_image.h).
#include "port/data/ui_menus_title_TheatreMenu.inc"
