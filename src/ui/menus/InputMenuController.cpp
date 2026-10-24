// =============================================================================
// Menus: the name entry screen's buttons
//
// The name entry screen (InputMenu, see InputMenu.cpp) shows the name being
// typed and a grid of keys (a WidgetArrayMenu). These are its button
// functions:
//   - the D-pad moves over the key grid; the key under the cursor is shown
//     at the current letter of the name, so the player sees it before typing
//   - A types the key (or uses the special keys: "~" backspace, "`" cancel,
//     "\" OK)
//   - Start jumps to the OK key, or accepts the name if it is already there
//   - B cancels
// Accepting a name writes it to the output text. If the name is a cheat code
// instead, the cheat is switched on and the old name comes back. The return
// value is the InputMenu itself when the menu should close (its varU8 is then
// the name's length, 0 for "cancelled"), otherwise NULL.
//
// Used by: InputMenu::InitMenu (sets these as the menu's button functions).
//
// ROM: 0x2E390-0x2EF80 (Rev 1)
// =============================================================================
// BUILD: widget/inputmenuController 2e390   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "game/cheats.h"
#include "lib/stringN64.h"
#include "ui/widgets/InputMenu.h"
#include "ui/widgets/PauseWidget.h"
#include "ui/widgets/DollMenu.h"
#include "ui/widgets/Utilities.h"

// The special keys at the end of the key grid.
#define KEY_BACKSPACE '~'
#define KEY_CANCEL '`'
#define KEY_OK '\\'

// Make the name's letters lower case, except the first letter of each word.
static inline void LowerCaseName(char* name) {
    for (char* p = name + 1; *p != 0; p++) {
        if ((u32)(*p - 'A') < 26 && p[-1] != ' ') *p += 'a' - 'A';
    }
}

// The name was a cheat code: put the old name back, with the key cursor's
// letter after it.
static inline void RestoreOldName(InputWidgetSubStruct* sub, BaseWidget* key) {
    N64strcpy(sub->entry, sub->output);
    sub->entryIndex = strlen(sub->entry);
    if (sub->entryIndex >= IMNameLength) sub->entryIndex = IMNameLength - 1;
    sub->entry[sub->entryIndex] = key->varU16;
    sub->entry[sub->entryIndex + 1] = '\0';
}

// In the pause menu, show the new name under Alaron's portrait too.
static inline void RenameAlaronPortrait(InputWidgetSubStruct* sub) {
    PauseWidget* pause = gGlobals.pause.BigAssMenu;
    if (pause) {
        WidgetDollMenu* doll = ((pause_Substruct*)pause->substruct)->dollmenu;
        if (doll) {
            DollMenuPortraits* party = doll->portraits;
            for (u8 i = 0; i < party->partySize; i++) {
                if (party->portraits[i]->varU16 == EntInd_Alaron) {
                    Utilities::ChangeWidgetText(party->names[i], sub->entry, true);
                    break;
                }
            }
        }
    }
}

// D-pad left: move to the key on the left.
BaseWidget* InputMenu_LeftButton(BaseWidget* caller, BaseWidget* menu) {
    InputWidgetSubStruct* sub = (InputWidgetSubStruct*)menu->substruct;
    WAMSub* keys = (WAMSub*)sub->arrayMenu->substruct;
    sub->entry[sub->entryIndex] = sub->arrayMenu->LeftFunc()->varU16;
    UpdateCursorPos(sub, keys);
    PLAYSFX(BORG12_CursorChirp, 0, 1.0f, 30, 0);
    return NULL;
}

// D-pad right: move to the key on the right.
BaseWidget* InputMenu_RightButton(BaseWidget* caller, BaseWidget* menu) {
    InputWidgetSubStruct* sub = (InputWidgetSubStruct*)menu->substruct;
    WAMSub* keys = (WAMSub*)sub->arrayMenu->substruct;
    sub->entry[sub->entryIndex] = sub->arrayMenu->RightFunc()->varU16;
    UpdateCursorPos(sub, keys);
    PLAYSFX(BORG12_CursorChirp, 0, 1.0f, 30, 0);
    return NULL;
}

// D-pad up: move to the key above.
BaseWidget* InputMenu_UpButton(BaseWidget* caller, BaseWidget* menu) {
    InputWidgetSubStruct* sub = (InputWidgetSubStruct*)menu->substruct;
    WAMSub* keys = (WAMSub*)sub->arrayMenu->substruct;
    sub->entry[sub->entryIndex] = sub->arrayMenu->UpFunc()->varU16;
    UpdateCursorPos(sub, keys);
    return NULL;
}

// D-pad down: move to the key below.
BaseWidget* InputMenu_DownButton(BaseWidget* caller, BaseWidget* menu) {
    InputWidgetSubStruct* sub = (InputWidgetSubStruct*)menu->substruct;
    WAMSub* keys = (WAMSub*)sub->arrayMenu->substruct;
    sub->entry[sub->entryIndex] = sub->arrayMenu->DownFunc()->varU16;
    UpdateCursorPos(sub, keys);
    return NULL;
}

// B: cancel (close the menu with no name).
BaseWidget* InputMenu_BButton(BaseWidget* caller, BaseWidget* menu) {
    menu->varU8 = 0;
    return menu;
}

// A: type the key under the cursor, or use a special key.
BaseWidget* InputMenu_AButton(BaseWidget* caller, BaseWidget* menu) {
    InputWidgetSubStruct* sub = (InputWidgetSubStruct*)menu->substruct;
    BaseWidget* key = sub->arrayMenu->AFunc();
    if (key->GetNumber() != WidgetN_ClipText) return NULL;
    u16 letter = key->varU16;
    if (letter == KEY_BACKSPACE) {
        sub->entry[sub->entryIndex] = '\0';
        if (sub->entryIndex != 0) sub->entryIndex--;
        sub->entry[sub->entryIndex] = key->varU16;
    }
    else if (letter == KEY_CANCEL) {
        menu->varU8 = 0;
        return menu;
    }
    else if (letter == KEY_OK) {
        if (sub->entry[sub->entryIndex] == KEY_OK) {
            if (sub->entryIndex != 0) sub->entry[sub->entryIndex] = '\0';
        }
        LowerCaseName(sub->entry);
        if (sub->entryIndex == 0) return NULL;
        if (!Cheats::Check(sub->entry)) {   // accept the name
            sprintf(sub->output, sub->entry);
            RenameAlaronPortrait(sub);
            menu->varU8 = sub->entryIndex;
            return menu;
        }
        RestoreOldName(sub, key);   // it was a cheat code
        return NULL;
    }
    else {
        if (sub->entryIndex == 0 && letter == ' ') return NULL;   // no space at the start
        if (sub->entryIndex < IMNameLength - 1) {
            sub->entryIndex++;
            sub->entry[sub->entryIndex] = key->varU16;
        }
        else {   // the name is full: jump to the OK key
            WAMSub* keys = (WAMSub*)sub->arrayMenu->substruct;
            keys->entryPos = keys->entryCount - 1;
            UpdateCursorPos(sub, keys);
        }
    }
    return NULL;
}

// Start: jump to the OK key, or accept the name if the cursor is already on it.
BaseWidget* InputMenu_StartButton(BaseWidget* caller, BaseWidget* menu) {
    InputWidgetSubStruct* sub = (InputWidgetSubStruct*)menu->substruct;
    BaseWidget* key = sub->arrayMenu->AFunc();
    if (key->GetNumber() == WidgetN_ClipText) {
        WAMSub* keys = (WAMSub*)sub->arrayMenu->substruct;
        s32 okKey = keys->entryCount - 1;
        if (keys->entryPos == okKey) {
            LowerCaseName(sub->entry);
            if (sub->entryIndex != 0) {
                if (sub->entry[sub->entryIndex] == KEY_OK) sub->entry[sub->entryIndex] = '\0';
                if (!Cheats::Check(sub->entry)) {   // accept the name
                    sprintf(sub->output, sub->entry);
                    menu->varU8 = sub->entryIndex;
                    RenameAlaronPortrait(sub);
                    return menu;
                }
                RestoreOldName(sub, key);   // it was a cheat code
                return NULL;
            }
        }
        else {
            keys->entryPos = okKey;
            UpdateCursorPos(sub, keys);
            sub->entry[sub->entryIndex] = KEY_OK;
        }
    }
    return NULL;
}
