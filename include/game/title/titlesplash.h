// The splash screens at start-up and the intro music.
// Code: src/game/title/TitleSplash.cpp, src/game/title/IntroMusic.cpp

#pragma once

#include "ui/widgets/WidgetBorg8.h"

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct TitleSplash {
    static void ShowVersion(Gfx**,u8);
    static void Noop(u32,u32);
    static void Timer(u16 *fadeState, u8 *alpha, u8 *alpha2, u32 ShowTime, u8 *nextState, u8 next);
    static void Init();
    static void N64Free();
    static void Load();
    static void Free();
    static u8 Show(Gfx**GG);
    static void Borg8(Gfx **GG,u8 alpha,Borg8Header *borg8);
    static u8 ExpansionPak(Gfx** gfx);
    static void Println(Gfx**gfx, s16 *HSpace, char *TXT);
    static u8 Copyright(Gfx **gfx);
    static u8 N64Logo(Gfx**gfx);
    static u8 THQLogo(Gfx** GG);
    static u8 H2OLogo(Gfx**GG);
};
#if DEBUGVER
#define SplashNoop(cont) Noop(cont->held,cont->pressed) //not present in retail, would control something?
#else
#define SplashNoop(cont) ;
#endif


//intromusic protos

void load_intro_music();
s32 appState_0(Gfx **GG);
void noop_intromusic();
extern u8 intro_music_flag; // true: load the intro music on the next frame
extern u8 intro_noop_flag;  // set when the splash screens are done (Ghidra: NOOP_flag)

extern char** copyrightText;
#if DEBUGVER
extern u16 sCodeSizeError;
#endif
extern SceneData* SplashLogoModel;
extern WidgetBorg8* SplashLicence;
extern Borg8Header* sSplashExpPak;
#if DEBUGVER
extern u16 sSplashVersionFlag;
#endif
extern u16 splashscreen_fadeTimer;
extern u8 splashscreen_load_flag;
extern u8 splashscreen_clear_flag;
extern u16 splashscreen_exppakdatA;
extern u8 sSplashExpPakAlpha;
extern u16 sSplashCopyrightState;
extern u8 sSplashCopyrightGray;
extern vec3f n64LogoVec3;
extern float N64LogoRot;
extern u16 sSplashN64state;
extern u8 sSplashN64Alpha;
extern u16 gSplashTHQTimer;
extern u8 sSplashTHQAlpha;
extern u16 gSplashH2OTimer;
extern u8 h20LogoAlpha;
