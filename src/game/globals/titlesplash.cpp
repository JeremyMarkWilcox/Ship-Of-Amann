// =============================================================================
// Global variables that used to be defined in titlesplash.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: game. Globals: copyrightText, sCodeSizeError, SplashLogoModel, SplashLicence, sSplashExpPak, sSplashVersionFlag, splashscreen_fadeTimer, splashscreen_load_flag, splashscreen_clear_flag, splashscreen_exppakdatA, sSplashExpPakAlpha, sSplashCopyrightState, sSplashCopyrightGray, n64LogoVec3, N64LogoRot, sSplashN64state, sSplashN64Alpha, u16_800e98fc, sSplashTHQAlpha, u16_800e9900, h20LogoAlpha, intro_music_flag, intro_noop_flag.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   copyrightText at 0x800DAEE0 (ROM 0xDBAE0)
//   SplashLogoModel at 0x800DAEE4 (ROM 0xDBAE4)
//   SplashLicence at 0x800DAEE8 (ROM 0xDBAE8)
//   sSplashExpPak at 0x800DAEEC (ROM 0xDBAEC)
//   splashscreen_fadeTimer at 0x800DAEF0 (ROM 0xDBAF0)
//   splashscreen_load_flag at 0x800DAEF2 (ROM 0xDBAF2)
//   splashscreen_clear_flag at 0x800DAEF3 (ROM 0xDBAF3)
//   splashscreen_exppakdatA at 0x800DAEF4 (ROM 0xDBAF4)
//   sSplashExpPakAlpha at 0x800DAEF6 (ROM 0xDBAF6)
//   sSplashCopyrightState at 0x800DAEF8 (ROM 0xDBAF8)
//   sSplashCopyrightGray at 0x800DAEFA (ROM 0xDBAFA)
//   n64LogoVec3 at 0x800E6880 (zeroed memory, no bytes in the ROM)
//   N64LogoRot at 0x800DAEFC (ROM 0xDBAFC)
//   sSplashN64state at 0x800DAF00 (ROM 0xDBB00)
//   sSplashN64Alpha at 0x800DAF02 (ROM 0xDBB02)
//   u16_800e98fc at 0x800DAF04 (ROM 0xDBB04)
//   sSplashTHQAlpha at 0x800DAF06 (ROM 0xDBB06)
//   u16_800e9900 at 0x800DAF08 (ROM 0xDBB08)
//   h20LogoAlpha at 0x800DAF0A (ROM 0xDBB0A)
//   intro_music_flag at 0x800DAED0 (ROM 0xDBAD0)
//   intro_noop_flag at 0x800DAED1 (ROM 0xDBAD1)
//   not used by our built code yet, so no address: sCodeSizeError, sSplashVersionFlag
// =============================================================================

#include "game/title/titlesplash.h"

char** copyrightText=NULL;

u16 sCodeSizeError=0;

SceneData* SplashLogoModel=NULL;

WidgetBorg8* SplashLicence=NULL;

Borg8Header* sSplashExpPak=NULL;

u16 sSplashVersionFlag=true;

u16 splashscreen_fadeTimer=0;

u8 splashscreen_load_flag=true;

u8 splashscreen_clear_flag=false;

u16 splashscreen_exppakdatA=0;

u8 sSplashExpPakAlpha=0;

u16 sSplashCopyrightState=0;

u8 sSplashCopyrightGray=0;

vec3f n64LogoVec3;

float N64LogoRot=0;

u16 sSplashN64state=0;

u8 sSplashN64Alpha=0;

u16 gSplashTHQTimer=0;

u8 sSplashTHQAlpha=0;

u16 gSplashH2OTimer=0;

u8 h20LogoAlpha=0;

// these two belong to introMusic.cpp (src/game/IntroMusic.cpp)
u8 intro_music_flag=true;

u8 intro_noop_flag=false;
