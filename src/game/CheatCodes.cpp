// =============================================================================
// Game: cheat codes
//
// The player can type a secret word into the name entry screen. Check()
// compares it with the cheat words (loaded from a string table in the ROM)
// and runs the matching cheat: big heads, big weapons, flea mode, secret
// weapons, transformations, experience, gold and a version screen.
// A sound tells the player if the cheat worked.
//
// Used by: the text entry menu (name entry).
//
// ROM: 0x3F470-0x3FCE0 (Rev 1)
// =============================================================================
// BUILD: cheatCodes 3f470

#include "globals.h"
#include "game/cheats.h"
#include "game/romstring.h"
#include "game/eventFlag.h"
#include "gameclasses/PlayerData.h"
#include "gameclasses/entity.h"
#include "gameclasses/party.h"
#include "ui/widgets/textPopup.h"
#include "ui/widgets/PauseWidget.h"
#include "ui/widgets/DollMenu.h"
#include "ui/widgets/Utilities.h"
#include "ui/widgets/WidgetTrainShop.h"
#include "port/rom_offsets.h"   // PORT: ROM positions as offsets

// Start and end of the cheat word table in the cartridge ROM (set by the linker).
static u8* const cheatstrings_ROM_START = ROM_PTR(u8, cheatstrings_ROM_START_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC
static u8* const cheatstrings_ROM_END = ROM_PTR(u8, cheatstrings_ROM_END_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC

// Indexes into the cheat word table.
enum CheatString {
    CheatStr_Balloon, CheatStr_BigW, CheatStr_Flea, CheatStr_Slashing,
    CheatStr_Darkside, CheatStr_Crawdaddy, CheatStr_Fatboy, CheatStr_Tweety,
    CheatStr_Cheater, CheatStr_Bingo, CheatStr_Imadoofus,
    CheatStr_ImadoofusText,   // "type keepbusy" message
    CheatStr_Keepbusy,
    CheatStr_KeepbusyText,    // "type imadoofus" message
    CheatStr_Gene,            // two words with no cheat behind them
    CheatStr_Gotmilk,
    CheatStr_Version
};

// One cheat: the word to type, and the function that runs it.
struct StringCheat {
    char* code;
    u8 (*cheat)(void);
};

#define CHEAT_COUNT 13
struct CheatList {
    StringCheat entry[CHEAT_COUNT + 1];   // ends with an empty entry
};

// Run the cheat whose word is `word`. Returns true if `word` is a cheat word.
u8 Cheats::Check(char* word) {
    u8 found = false;
    CheatList cheats;        // the list that is searched (a copy of `built`)
    STACK_PAD(cheats);
    CheatList built;
    STACK_PAD(built);

    cheatStrings_pointer = RomString::Load(cheatstrings_ROM_START,
                                           cheatstrings_ROM_END - cheatstrings_ROM_START);
    CLEAR(&built.entry[0]);
    built.entry[0].code = cheatStrings_pointer[CheatStr_Balloon];
    built.entry[0].cheat = _balloon;
    CLEAR(&built.entry[1]);
    built.entry[1].code = cheatStrings_pointer[CheatStr_BigW];
    built.entry[1].cheat = _Bigw;
    CLEAR(&built.entry[2]);
    built.entry[2].code = cheatStrings_pointer[CheatStr_Flea];
    built.entry[2].cheat = _Flea;
    CLEAR(&built.entry[3]);
    built.entry[3].code = cheatStrings_pointer[CheatStr_Slashing];
    built.entry[3].cheat = _slashing;
    CLEAR(&built.entry[4]);
    built.entry[4].code = cheatStrings_pointer[CheatStr_Darkside];
    built.entry[4].cheat = _darkside;
    CLEAR(&built.entry[5]);
    built.entry[5].code = cheatStrings_pointer[CheatStr_Crawdaddy];
    built.entry[5].cheat = _crawdaddy;
    CLEAR(&built.entry[6]);
    built.entry[6].code = cheatStrings_pointer[CheatStr_Fatboy];
    built.entry[6].cheat = _fatboy;
    CLEAR(&built.entry[7]);
    built.entry[7].code = cheatStrings_pointer[CheatStr_Tweety];
    built.entry[7].cheat = _tweety;
    CLEAR(&built.entry[8]);
    built.entry[8].code = cheatStrings_pointer[CheatStr_Cheater];
    built.entry[8].cheat = _Cheater;
    CLEAR(&built.entry[9]);
    built.entry[9].code = cheatStrings_pointer[CheatStr_Bingo];
    built.entry[9].cheat = _bingo;
    CLEAR(&built.entry[10]);
    built.entry[10].code = cheatStrings_pointer[CheatStr_Imadoofus];
    built.entry[10].cheat = imadoofus;
    CLEAR(&built.entry[11]);
    built.entry[11].code = cheatStrings_pointer[CheatStr_Keepbusy];
    built.entry[11].cheat = keepbusy;
    CLEAR(&built.entry[12]);
    built.entry[12].code = cheatStrings_pointer[CheatStr_Version];
    built.entry[12].cheat = _version;
    CLEAR(&built.entry[13]);
    cheats = built;

    for (u16 i = 0; cheats.entry[i].code != NULL; i++) {
        if (N64strcmp(cheats.entry[i].code, word) == 0) {
            found = true;
            if (gGlobals.pause.BigAssMenu) {   // only play a sound where there is a menu
                if (cheats.entry[i].cheat()) PLAYSFX(BORG12_CheatCorrect, 0, 1.0f, 180, 0);
                else PLAYSFX(BORG12_CheatFail, 0, 1.0f, 180, 0);
                found = true;
            }
            break;
        }
    }
    RomString::Free(cheatStrings_pointer);
    return found;
}

// "!balloon": big heads on or off.
u8 Cheats::_balloon(void) {
    _balloon_flag = (_balloon_flag != 1);
    return true;
}

// "!bigw": big weapons on or off.
u8 Cheats::_Bigw(void) {
    _bigw_flag = (_bigw_flag != 1);
    return true;
}

// "!flea": a tiny, high-jumping player on or off.
u8 Cheats::_Flea(void) {
    _flea_flag = (_flea_flag != 1);
    return true;
}

// "!slashing": puts a hockey stick in Gwernia castle.
u8 Cheats::_slashing(void) {
    setEventFlag(FLAG_Slashing, true);
    return true;
}

// "!darkside": puts a lightsaber in Oriana's hut.
u8 Cheats::_darkside(void) {
    setEventFlag(FLAG_Darkside, true);
    return true;
}

// Turn the player into model `model`, or back into Alaron if already in it.
u8 Cheats::fatboy_crawdaddy_tweety(u32 model) {
    if (!gPlayer) return false;   // no player on the title screen
    Actor::FreePlayerActor(gPlayer);
    if (gGlobals.playerCharStruct.player_form == model) model = BORG7_Alaron;
    gGlobals.playerCharStruct.player_form = model;
    Actor::ChangeAppearance(gPlayer, model);
    return true;
}

// "!crawdaddy": turn into a Chaos Trooper.
u8 Cheats::_crawdaddy(void) { return fatboy_crawdaddy_tweety(BORG7_ChaosTrooper); }

// "!fatboy": turn into an ogre.
u8 Cheats::_fatboy(void) { return fatboy_crawdaddy_tweety(BORG7_Ogre); }

// "tweety": turn into a gryphon.
u8 Cheats::_tweety(void) { return fatboy_crawdaddy_tweety(BORG7_Gryphon); }

// "!cheater": 500000 experience for every party member (once per game).
u8 Cheats::_Cheater(void) {
    if (getEventFlag(FLAG_Cheater)) return false;
    setEventFlag(FLAG_Cheater, true);
    for (u8 i = 0; i < PARTY->PartySize; i++) {
        if (PARTY->Members[i]) Entity::AddExp(PARTY->Members[i], 500000);
    }
    // update the pause menu's numbers for the selected member
    pause_Substruct* pause = PauseSub;
    CharSheet* member = PARTY->Members[gPartyPicker];
    sprintf(Utilities::GetWidgetText(pause->dollmenu->charStats_widget->LevelText), "%u",
            Entity::GetLevel(member));
    sprintf(Utilities::GetWidgetText(pause->dollmenu->charStats_widget->CurrHPText), "%u",
            Entity::getHPCurrent(member));
    sprintf(Utilities::GetWidgetText(pause->dollmenu->charStats_widget->MaxHPText), "%u",
            Entity::getHPMax(member));
    pause->dollmenu->lists->UpdateMenus(gPartyPicker);
    return true;
}

// "!bingo": 100000 gold (once per game).
u8 Cheats::_bingo(void) {
    if (getEventFlag(FLAG_Bingo)) return false;
    setEventFlag(FLAG_Bingo, true);
    BaseWidget* goldText = PauseSub->dollmenu->charStats_widget->GoldText;
    PARTY->Gold += 100000;
    sprintf(Utilities::GetWidgetText(goldText), "%ld", PARTY->Gold);
    return true;
}

// "imadoofus": a message that asks for "keepbusy".
u8 Cheats::imadoofus(void) {
    TextPopup_New(cheatStrings_pointer[CheatStr_ImadoofusText], 200, 30, COLOR_WHITE, 50, 50, 50, 150, true);
    return true;
}

// "keepbusy": a message that asks for "imadoofus".
u8 Cheats::keepbusy(void) {
    TextPopup_New(cheatStrings_pointer[CheatStr_KeepbusyText], 200, 30, COLOR_WHITE, 50, 50, 50, 150, true);
    return true;
}

// "!version": show the version, build date and code size, and turn on the
// position display.
u8 Cheats::_version(void) {
    Gsprintf("Aidyn Chronicles\nVersion: 02.16a-LOT-CHECK\nCompile: %s-%s\nCode: %lu",
             "Feb 16 2001", "16:35:25", CODESIZE);
    TextPopup_New(gGlobals.text, 200, 50, COLOR_WHITE, 50, 50, 50, 150, true);
    version_flag = 1;
    return true;
}
