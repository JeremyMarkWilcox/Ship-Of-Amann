// Cheat codes.
// Code: src/game/CheatCodes.cpp

#pragma once

#include "typedefs.h"

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct Cheats {
    static u8 Check(char* word);
    static u8 _balloon();
    static u8 _Bigw();
    static u8 _Flea();
    static u8 _slashing();
    static u8 _darkside();
    static u8 fatboy_crawdaddy_tweety(u32 model);
    static u8 _crawdaddy();
    static u8 _fatboy();
    static u8 _tweety();
    static u8 _Cheater();
    static u8 _bingo();
    static u8 imadoofus();
    static u8 keepbusy();
    static u8 _version();
};

extern char** cheatStrings_pointer;  // the cheat word table while Cheats::Check runs
extern u16 version_flag;             // set by "!version": shows the player's position
