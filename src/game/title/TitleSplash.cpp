// =============================================================================
// Game state 0: the title splash screens
//
// Shows the screens before the title menu, one after another:
//   5 Expansion Pak note -> 4 copyright text -> 1 spinning N64 logo
//   -> 2 THQ logo -> 3 H2O logo -> 0 done.
// Each screen fades in, stays for a while, then fades out (Timer). PORT: a press or a click skips them all. The state
// number lives in gGlobals.titleSplashVars.state.
// The retail game has no version text (ShowVersion) and no "code segment
// too big" warning; those are in the debug build only.
// (The original file name was probably ./src/titlesplash.cpp.)
//
// Used by: game state 0 (appState_0 in IntroMusic.cpp calls Show every frame).
//
// ROM: 0x1BD50-0x1CB10 (Rev 1)
// =============================================================================
// BUILD: splahScreens 1bd50

#include "globals.h"
#include "game/title/titlesplash.h"
#include "game/romstring.h"
#include "port/rom_offsets.h"   // PORT: ROM positions as offsets
#include "port/boot.h"         // PORT: the splash skip
#include "port/image2d.h"      // PORT: the 2D filter's kinds (stage F)
#include "port/mouse_menu.h"   // PORT: a click skips the splash screens

// how fast a screen fades in and out (alpha change per controller tick)
#define FADE_STEP 15

// Start and end of the copyright string table in the cartridge ROM (set by the linker).
static u8* const copyright_ROM_START = ROM_PTR(u8, copyright_ROM_START_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC
static u8* const copyright_ROM_END = ROM_PTR(u8, copyright_ROM_END_OFFSET);  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC

// PORT (Jeremy, 2026-12-13): A, B, Start or a click anywhere skips the splash screens: the one showing fades out
// at once and the title follows (the original could not be skipped). Set by Press, read by Timer, reset by Load.
static bool sPortSkipAll = false;
static void PortSplashPress(const controller_aidyn* input) {
    if (input && (input->pressed & (0x8000 | 0x4000 | 0x1000))) sPortSkipAll = true;   // (A, B, Start)
}

// Fade one splash screen in, hold it for `showTime` ticks, then fade it out.
// When it is gone, `*nextState` becomes `next`. `alpha2` (optional) fades in
// while `alpha` fades out.
void TitleSplash::Timer(u16* fadeState, u8* alpha, u8* alpha2, u32 showTime, u8* nextState,
                        u8 next) {
    s16 a2 = 0;
    s16 a = *alpha;
    u16 state = *fadeState;
    if (alpha2) a2 = *alpha2;
    if (sPortSkipAll && state != 2) state = 2;   // PORT: skipped: fade out now
    switch (state) {
        case 0:  // fading in
            a += FADE_STEP;
            if (a >= 0xFF) {
                a = 0xFF;
                state = 1;
                splashscreen_fadeTimer = 0;
                gGlobals.titleSplashVars.timer = 0;
            }
            break;
        case 2:  // fading out, then a short black pause
            a -= FADE_STEP;
            if (alpha2) {
                a2 += FADE_STEP;
                if (a2 >= 0xFF) a2 = 0xFF;
            }
            if (a <= 0) {
                splashscreen_fadeTimer++;
                a = 0;
                if (splashscreen_fadeTimer >= (sPortSkipAll ? 1 : 20)) {   // PORT: no black pause when skipped
                    state = 0;
                    *nextState = sPortSkipAll ? 0 : next;   // PORT: skipped: straight to the title
                }
            }
            break;
        case 1:  // showing
            gGlobals.titleSplashVars.timer++;
            if (gGlobals.titleSplashVars.timer >= showTime) state = 2;
            break;
    }
    if (alpha2) *alpha2 = a2;
    *alpha = a;
    *fadeState = state;
}

// Load the N64 logo scene and the licence text widget.
void TitleSplash::Init() {
    SplashLogoModel = BorgAnimLoadScene(BORG5_N64Logo);
    Scene::SetNearFarPlanes(SplashLogoModel, 1.0f, 256.0f);
    Scene::SetFlag8(SplashLogoModel);
    Scene::SetFlag10(SplashLogoModel);
    Scene::UnsetFlag4(SplashLogoModel);
    Scene::SetModelTint(SplashLogoModel, 0, 0, 0, 0xFF);
    gGlobals.titleSplashVars.UnkC = 0;
    gGlobals.titleSplashVars.timer = 0;
    fadeFloatMirror = 1.0f;
    SplashLicence = WidgetB8(BORG8_TitleLicence);
    SplashLicence->SetColor(0, 0, 0, 0);
    SplashLicence->SetCoords(SCREEN_CENTERW - (SplashLicence->GetWidth() / 2), SCREEN_HEIGHT - 50);
}

// Free the N64 logo scene and the licence widget.
void TitleSplash::N64Free() {
    FREEQSCENE(SplashLogoModel);
    FREEQW(SplashLicence);
    SplashLogoModel = NULL;
    SplashLicence = NULL;
}

// Load everything the splash screens need.
void TitleSplash::Load() {
    gGlobals.titleSplashVars.state = 5;
    sPortSkipAll = false;   // PORT
    gGlobals.titleSplashVars.thqBorg8 = loadBorg8(BORG8_LogoTHQ);
    gGlobals.titleSplashVars.h20Borg8 = loadBorg8(BORG8_LogoH2O);
    if (gExpPakFlag) {
        sSplashExpPak = loadBorg8(BORG8_EXPPakYes);
    } else {
        sSplashExpPak = loadBorg8(BORG8_EXPPakNo);
    }
    Init();
    gGlobals.titleSplashVars.timer = 0;
    gGlobals.titleSplashVars.UnkA = 0;
    gGlobals.titleSplashVars.UnkB = 0xFF;
    gGlobals.titleSplashVars.UnkC = 0xFF;
    gGlobals.titleSplashVars.UnkD = 0;
    copyrightText = RomString::Load(copyright_ROM_START, copyright_ROM_END - copyright_ROM_START);
    Controller::GetDelay(0);
}

// Free everything Load loaded.
void TitleSplash::Free() {
    FREEQB8(gGlobals.titleSplashVars.h20Borg8);
    FREEQB8(gGlobals.titleSplashVars.thqBorg8);
    FREEQB8(sSplashExpPak);
    Font::SetFace(gGlobals.scene.font, BORG8_MainFont);
    RomString::Free(copyrightText);
    N64Free();
}

// Draw this frame's splash screen. Returns false when all screens are done.
u8 TitleSplash::Show(Gfx** gfx) {
    if (splashscreen_load_flag) {
        Load();
        splashscreen_load_flag = false;
        if (Port_SkipSplash()) gGlobals.titleSplashVars.state = 0;   // PORT: straight to the title (port/boot.h)
    }
    u8 running = true;
    // PORT: the whole window is a target while a screen shows: a click is A (wide pictures: the sides too)
    if (gGlobals.titleSplashVars.state != 0) {
        Port_MouseModalBegin();
        Port_MouseTarget(PORT_MOUSE_BUTTON, nullptr, 0x8000, -1000.0f, -1000.0f, 1000.0f, 1000.0f);
        Port_MouseModalEnd();
    }
    *gfx = Graphics::SomeOtherInit(*gfx, FULL_SCREENSPACE, 0, 0, 0, 0);
    // (the cases are in the original's order)
    switch (gGlobals.titleSplashVars.state) {
        case 5:
            gGlobals.titleSplashVars.state = ExpansionPak(gfx);
            break;
        case 4:
            gGlobals.titleSplashVars.state = Copyright(gfx);
            break;
        case 1:
            gGlobals.titleSplashVars.state = N64Logo(gfx);
            break;
        case 2:
            gGlobals.titleSplashVars.state = THQLogo(gfx);
            break;
        case 3:
            gGlobals.titleSplashVars.state = H2OLogo(gfx);
            break;
        case 0:
            splashscreen_clear_flag = true;
            running = false;
            break;
    }
    if (splashscreen_clear_flag) {
        Free();
        splashscreen_load_flag = true;
        splashscreen_clear_flag = false;
    }
    return running;
}

// Draw a Borg 8 image in the middle of the screen (if it isn't invisible).
void TitleSplash::Borg8(Gfx** gfx, u8 alpha, Borg8Header* borg8) {
    Port_Image2DScope port2d(PORT_2D_LOGO);   // PORT (stage F): the 2D filter's kind
    if (alpha) {
        float x = (float)(SCREEN_WIDTH - borg8->dat.Width) * 0.5f;
        float y = (float)(SCREEN_HEIGHT - borg8->dat.Height) * 0.5f;
        Gfx* g = *gfx;
        RSPFUNC6(g);
        *gfx = Borg8_DrawSimple(g, borg8, x, y, 1.0f, 1.0f, 0xFF, 0xFF, 0xFF, alpha);
    }
}

// Splash screen 5: the note about the Expansion Pak.
u8 TitleSplash::ExpansionPak(Gfx** gfx) {
    Gfx* g = *gfx;
    u8 state = gGlobals.titleSplashVars.state;
    controller_aidyn* input;
    while (Controller::GetInput(&input, 0)) {
        Controller::GetDelay(0);
        PortSplashPress(input);   // PORT
        Timer(&splashscreen_exppakdatA, &sSplashExpPakAlpha, NULL, 30, &state, 4);
    }
    Borg8(&g, sSplashExpPakAlpha, sSplashExpPak);
    *gfx = g;
    return state;
}

// Print one centered line of text at height *y, then move *y down one line.
void TitleSplash::Println(Gfx** gfx, s16* y, char* text) {
    Font::print800b44dc(gGlobals.scene.font, gfx, text,
                        (SCREEN_WIDTH - Font::GetWidth(gGlobals.scene.font, text)) / 2, *y);
    *y += gGlobals.scene.font->charH;
}

// Splash screen 4: the copyright text.
u8 TitleSplash::Copyright(Gfx** gfx) {
    Gfx* g = *gfx;
    u8 state = gGlobals.titleSplashVars.state;
    // 12 lines, centered around the middle of the screen
    s16 y = (Graphics::GetVRes() / 2) - 7 - gGlobals.scene.font->charH * 6;
    controller_aidyn* input;
    while (Controller::GetInput(&input, 0)) {
        Controller::GetDelay(0);
        PortSplashPress(input);   // PORT
        Timer(&sSplashCopyrightState, &sSplashCopyrightGray, NULL, 120, &state, 1);
    }
    RSPFUNC6(g);
    g = DrawRectangle(g, 0, 0, Graphics::GetHRes(), Graphics::GetVRes(), 0, 0, 0, 0);
    Font::SetFace(gGlobals.scene.font, BORG8_SlimFont);
    // the text fades with the screen
    u8 gray = sSplashCopyrightGray;
    FontStruct* font = gGlobals.scene.font;
    font->col.R = gray;
    font->col.G = gray;
    font->col.B = gray;
    font->col.A = gray;
    for (u16 i = 0; i < 12; i++) {
        Println(&g, &y, copyrightText[i]);
        // a little extra space after some lines
        if (i == 1 || i == 3 || i == 7) y += 5;
    }
    *gfx = g;
    return state;
}

// Splash screen 1: the spinning N64 logo with the licence text below it.
u8 TitleSplash::N64Logo(Gfx** gfx) {
    vec3f look;  // the point the camera looks at (opposite the camera, through the logo)
    STACK_PAD(look);
    Gfx* g = *gfx;
    u8 state = gGlobals.titleSplashVars.state;
    controller_aidyn* input;
    // (the original sets the colour directly instead of calling SetColor)
    WidgetBorg8* licence = SplashLicence;
    u8 alpha = sSplashN64Alpha;
    licence->col.A = alpha;
    licence->col.B = alpha;
    licence->col.G = alpha;
    licence->col.R = alpha;
    Scene::SetModelTint(SplashLogoModel, sSplashN64Alpha, sSplashN64Alpha, sSplashN64Alpha, 0xFF);
    // the camera circles the logo at this distance
    float distance = 40.0f;
    if (N64LogoRot > 360.0f) N64LogoRot -= 360.0f;
    float angle = N64LogoRot * (float)dtor;
    n64LogoVec3.x = __sinf(angle) * distance;
    n64LogoVec3.y = 15.0f;
    n64LogoVec3.z = __cosf(angle) * distance;
    look.x = -n64LogoVec3.x;
    look.y = -n64LogoVec3.y;
    look.z = -n64LogoVec3.z;
    while (Controller::GetInput(&input, 0)) {
        Controller::GetDelay(0);
        PortSplashPress(input);   // PORT
        Timer(&sSplashN64state, &sSplashN64Alpha, NULL, 120, &state, 2);
        N64LogoRot += 2.0;
    }
    g = Graphics::StartDisplay(g, FULL_SCREENSPACE);
    Scene::LookAt(SplashLogoModel, n64LogoVec3.x, n64LogoVec3.y, n64LogoVec3.z,
                  look.x, look.y, look.z, 0, 1.0f, 0);
    TickSceneAnimation(SplashLogoModel);
    g = gsAnimationDataMtx(g, SplashLogoModel);
    g = BorgAnimDrawScene(g, SplashLogoModel);
    RSPFUNC6(g);
    *gfx = SplashLicence->Render(g, FULL_SCREENSPACE);
    return state;
}

// Splash screen 2: the THQ logo.
u8 TitleSplash::THQLogo(Gfx** gfx) {
    Gfx* g = *gfx;
    u8 state = gGlobals.titleSplashVars.state;
    controller_aidyn* input;
    while (Controller::GetInput(&input, 0)) {
        Controller::GetDelay(0);
        PortSplashPress(input);   // PORT
        Timer(&gSplashTHQTimer, &sSplashTHQAlpha, NULL, 120, &state, 3);
    }
    Borg8(&g, sSplashTHQAlpha, gGlobals.titleSplashVars.thqBorg8);
    *gfx = g;
    if (state == 3) sSplashTHQAlpha = 0;
    return state;
}

// Splash screen 3: the H2O logo (the last one).
u8 TitleSplash::H2OLogo(Gfx** gfx) {
    Gfx* g = *gfx;
    u8 state = gGlobals.titleSplashVars.state;
    controller_aidyn* input;
    while (Controller::GetInput(&input, 0)) {
        Controller::GetDelay(0);
        PortSplashPress(input);   // PORT
        Timer(&gSplashH2OTimer, &h20LogoAlpha, NULL, 120, &state, 0);
    }
    Borg8(&g, h20LogoAlpha, gGlobals.titleSplashVars.h20Borg8);
    *gfx = g;
    if (state == 0) h20LogoAlpha = 0;
    return state;
}
