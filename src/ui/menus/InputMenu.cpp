// =============================================================================
// Menus: the name entry screen (InputMenu)
//
// Lets the player type a name (Alaron's, at the start of a new game or from the
// options in the pause menu). The screen shows:
//   - the "Enter Name" title picture
//   - the name typed so far, up to 10 letters, centered; the letter being
//     typed pulses in brightness
//   - a grid of keys (A-Z, 0-9, symbols, and the special keys backspace "~",
//     cancel "`" and OK "\"), 13 keys per row, with a white square cursor
// The buttons are handled in InputMenuController.cpp.
//
// Used by: the title screen (new game) and the options menu (rename).
//
// ROM: 0x2D940-0x2E390 (Rev 1)
// Data: the constants (.rodata 0x800CF180-0x800CF1DC) are followed directly by
//   InputMenu's vtable (0x800CF1E0).
// =============================================================================
// BUILD: widget/inputmenu 2d940

#include "globals.h"
#include "lib/stringN64.h"
#include "engine/heapN64.h"
#include "ui/widgets/InputMenu.h"
#include "ui/widgets/WidgetClipText.h"
#include "port/mouse_menu.h"   // PORT (B95): the keys are the mouse's

#define FILENAME "./menus/inputmenu.cpp"

// Make a name entry screen; `name` is the text the name is written to.
InputMenu::InputMenu(char* name) : WidgetMenu() {
    InitMenu(name);
}

// Free the name buffer and the screen's data.
InputMenu::~InputMenu() {
    InputWidgetSubStruct* sub = (InputWidgetSubStruct*)substruct;
    FREEPTR(sub->entry, 48);
    delete sub;
    substruct = NULL;
}

// Build the screen: title, key grid, name buffer and cursor.
void InputMenu::InitMenu(char* name) {
    col.R = 150;
    col.G = 150;
    col.B = 150;
    pulseStep = 5;
    InputWidgetSubStruct* sub = new InputWidgetSubStruct;
    substruct = sub;
    sub->entryIndex = 0;
    LeftButtonFunc = InputMenu_LeftButton;
    RightButtonFunc = InputMenu_RightButton;
    UpButtonFunc = InputMenu_UpButton;
    DownButtonFunc = InputMenu_DownButton;
    AButtonFunc = InputMenu_AButton;
    BButtonFunc = InputMenu_BButton;
    StartButtonFunc = InputMenu_StartButton;

    WidgetBorg8* title = WidgetB8(BORG8_TitleEnterName);
    title->SetCoords(SCREEN_CENTERW - (u16)(title->GetWidth() >> 1), 50);
    Link(title);

    // The keys, in grid order. The last three are backspace, cancel and OK.
    char keys[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789<>|*_^\"'()!- ~`\\\0";
    STACK_PAD(keys);
    sub->arrayMenu = new WidgetArrayMenu(strlen(keys));
    sub->arrayMenu->SetCoords(60, 110);
    sub->arrayMenu->boundX0 = 60;
    sub->arrayMenu->boundX1 = 260;
    if (gGlobals.pause.BigAssMenu == NULL) sub->arrayMenu->SetColor(225, 225, 225, col.A);   // title screen: white
    else sub->arrayMenu->SetColor(130, 80, 80, col.A);                                  // pause menu: red
    ((WAMSub*)sub->arrayMenu->substruct)->rowSize = 13;
    for (char* k = keys; *k != '\0'; ) {
        Gsprintf("%c", *k);
        WidgetClipText* key = WClipTXT(gGlobals.text);
        key->varU16 = *k;
        sub->arrayMenu->AddEntry(key);
        k++;
    }
    sub->arrayMenu->Tick();
    // PORT (U62, Jeremy 2026-11-27: "you cannot go back once you enter the rename page ... add a 'Back <-'"): the way
    // out shown under the keys, in their colour: B (the font's B button) or a click on it, as the cancel key does
    portBack = WClipTXTSafe((char*)"\x80 BACK");
    portBack->SetCoords(SCREEN_CENTERW - portBack->GetWidth() / 2, 184);
    if (gGlobals.pause.BigAssMenu == NULL) portBack->SetColor(225, 225, 225, col.A);
    else portBack->SetColor(130, 80, 80, col.A);
    Link(portBack);

    ALLOCS(sub->entry, IMNameLength + 1, 0x77);
    sub->cursor = WidgetB8(BORG8_WhiteSquare15px);
    SetCurrentName(name);
    Link(sub->cursor);
    Link(sub->arrayMenu);
    Controller::GetDelay(0);
}

// Start editing `name` (the current name is copied into the entry buffer).
void InputMenu::SetCurrentName(char* name) {
    InputWidgetSubStruct* sub = (InputWidgetSubStruct*)substruct;
    WAMSub* keys = (WAMSub*)sub->arrayMenu->substruct;
    keys->entryPos = 0;
    N64memset(sub->entry, 0, IMNameLength + 1);
    sub->output = name;
    if (name) {
        u16 i;
        for (i = 0; sub->output[i] != '\0'; i++) sub->entry[i] = sub->output[i];
        if (i < IMNameLength - 1) {
            // type the selected key after the name
            sub->entryIndex = i;
            sub->entry[sub->entryIndex] = keys->entries[keys->entryPos]->varU16;
        }
        else {   // the name is full: put the cursor on OK
            sub->entryIndex = IMNameLength - 1;
            keys->entryPos = keys->entryCount - 1;
        }
    }
    UpdateCursorPos(sub, keys);
}

// Set the font's colour (the u8 parameters turn the float values into bytes).
static inline void SetFontColor(FontStruct* font, u8 r, u8 g, u8 b, u8 a) {
    font->col.R = r;
    font->col.G = g;
    font->col.B = b;
    font->col.A = a;
}

// Draw the name (the letter being typed pulses), then the title, keys and cursor.
Gfx* InputMenu::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    InputWidgetSubStruct* sub = (InputWidgetSubStruct*)substruct;
    s32 i = 0;
    WAMSub* keys = (WAMSub*)sub->arrayMenu->substruct;
    // the selected key is drawn in black
    keys->entries[keys->entryPos]->col.R = 0;
    keys->entries[keys->entryPos]->col.G = 0;
    keys->entries[keys->entryPos]->col.B = 0;
    keys->entries[keys->entryPos]->col.A = col.A;
    s16 x = SCREEN_CENTERW - Font::GetWidth(gGlobals.scene.font, sub->entry) / 2;
    u8 prev = 0;
    do {
        float r = col.R;
        float gr = col.G;
        float b = col.B;
        float a = col.A;
        if (i != sub->entryIndex) {   // the other letters don't pulse
            if (gGlobals.pause.BigAssMenu == NULL) { r = 225.0f; gr = 225.0f; b = 225.0f; }   // title screen: white
            else { r = 130.0f; gr = 80.0f; b = 80.0f; }                                 // pause menu: red
        }
        r *= fadeFloatMirror;
        gr *= fadeFloatMirror;
        b *= fadeFloatMirror;
        a *= fadeFloatMirror;
        SetFontColor(gGlobals.scene.font, r, gr, b, a);
        if (sub->entry[i] == '\0') break;
        u8 c = sub->entry[i];
        // only the first letter of each word is upper case
        if (prev != 0 && prev != ' ' && (u32)(c - 'A') < 26) c += 'a' - 'A';
        Font::PrintCharaWapper(gGlobals.scene.font, &g, c, x + posX, posY + 85, x0, y0, x1, y1);
        i++;
        x += (s16)Font::GetCharWidth(gGlobals.scene.font, c);
        prev = c;
    } while (i < IMNameLength);
    // PORT (B95, Jeremy's playtest 2026-11-26: "I lost the cursor when the name selection comes up"): the keys are
    // the mouse's (modal: the box is the only menu then), so the pointer shows and a key can be pointed at and clicked
    Port_MouseModalBegin();
    for (u16 k = 0; k < keys->entryCount; k++) {
        BaseWidget* key = keys->entries[k];
        if (!key) continue;
        Port_MouseTarget(PORT_MOUSE_NAME_KEY, this, k, key->posX - 3, key->posY - 2, key->posX + key->GetWidth() + 3,
                         key->posY + key->GetHeight() + 2);
    }
    if (portBack)   // (U62)
        Port_MouseTarget(PORT_MOUSE_BACK, portBack, 0, portBack->posX - 4, portBack->posY - 2,
                         portBack->posX + portBack->GetWidth() + 4, portBack->posY + portBack->GetHeight() + 2);
    Port_MouseModalEnd();
    return RenderChildren(g, x0, y0, x1, y1);
}

// PORT (B95): the mouse points at key `key`: selected as the D-pad would (the letter being typed follows it)
void InputMenu::PortMouseKey(u16 key) {
    InputWidgetSubStruct* sub = (InputWidgetSubStruct*)substruct;
    WAMSub* keys = (WAMSub*)sub->arrayMenu->substruct;
    if (key >= keys->entryCount || key == keys->entryPos || !keys->entries[key]) return;
    keys->entryPos = key;
    sub->entry[sub->entryIndex] = keys->entries[key]->varU16;
    UpdateCursorPos(sub, keys);
}

// Pulse the colour between 100 and 225, then update the children.
u8 InputMenu::Tick() {
    if (col.R < 100 || col.R > 225) pulseStep = -pulseStep;
    col.R += pulseStep;
    col.G += pulseStep;
    col.B += pulseStep;
    return TickChildren();
}

// Widget type number.
u32 InputMenu::GetNumber() {
    return WidgetN_Other;
}
