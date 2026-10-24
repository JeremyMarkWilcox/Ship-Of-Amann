// Cinematics: scripted scenes, their fades and their text.
// Code: src/dialogue/Cinematic.cpp, src/dialogue/CinematicText.cpp, src/dialogue/WidgetCinematicText.cpp

#pragma once

#include "borg/n64Borg.h"
#include "ui/widgets/Utilities.h"

struct CinematicPointers {
    u32  *borg6;
    u16 *flags;
    u32 *borg12;
    float (*planes)[2];
};

typedef enum CinematicEnum {
    Cinematic_opening,
    Cinematic_Shadow,
    Cinematic_Roog,
    Cinematic_End
} CinematicEnum;

//Widget used for the text during cinematics
class WidgetCinematicText:public WidgetMenu{
    public:
    WidgetText* textW;
    WidgetBorg8* background; // the black box behind the text
    WidgetBorg8* gradient;   // the fade strip above the box
    u16 dimensions[4];
    u16 padX; // text padding x
    u16 padY; // text padding y
    u32 resize; //grow the box for long captions
    WidgetCinematicText(u16 (*dims) [4],u16 padX,u16 padY,Color32 *txtCol,u32 resize);
    ~WidgetCinematicText();
    virtual void SetText(char* txt);
};
//different fade colors for scene transitions
enum CinFadeType{
    CFade_None,
    CFade_Black,
    CFade_White,
    CFade_Red,
};

struct CinematicFade {
    u8 index;
    u8 fadeType; //use CinFadeType
    u16 runtime; /* div 2 */
    u16 fadeTime; /* div 2 */
    u16 exitTime; /* div 2 (lhu in the ROM) */
};
//action to take once cinematic is stopped.
typedef enum enum_cinematic_switch {
    CSwitch_CineDat,
    CSwitch_WorldMap,
    CSwitch_Credits,
    CSwitch_TrueName,
    CSwitch_ToMenu
} enum_cinematic_switch;

struct CinematicStruct {
    SceneData *sceneDat;
    Borg6Header *Borg6;
    Borg12Header *BGM;
    u16 *SeqenceFlags;
    float (*clippingPlanes)[2];
    u32  *borg6enums;
    u32 *borg12enums;
    u16 tally;
    u16 scene_switch;
    u16 Bstart;
    u16 CSwitch;
    s32 BGId;
    u32 nextGameState;
    u8 BGIndex;
};

struct cinematictext_struct {
    int showCaptionTimer;
    WidgetCinematicText *widget;
    u16* captionTable; // the caption table (freed by FreePointer8)
    u16* shortsPointer; //read position in the caption table
    u16 sceneCount; // scenes in the caption table
    u16 caption_scene_max;
    u16 caption_index;
    u16 runtime;
    u16 captionTime;
    char nextCaption[256];
    char AlaronName[256]; /* yeah, for just the player name */
    u16 pad;
};

//data for the cinematics (in the game's data segment)
extern CinematicPointers gCinematicPointers[];
extern u8 cinematic_init_flag;
extern u8 cinematic_skip_flag;
//fade state of the playing cinematic
extern CinematicFade *sCFadePs[]; //fades of each cinematic
extern CinematicFade *sCFadeP; //next fade of the playing cinematic
extern Color32 sCFadeCol;
extern s16 sCFades16; //frames left in the current fade
extern float sCFadeFloat;
extern float sCFadeSpeed;
extern u16 sCFadeRuntime;
extern u16 sCFadeTally; //scene number
void noop_8005cfac(void);

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct Cinematic {
    static void Load(u16 id, u16 cswitch, s32 nextGameState);
    static u16 Tick(Gfx** GG);
    static void FreeScene();
    static u16 GetName();
    static u32 EndCase(); // (returns the game state unmasked)
    static u16 Control();
    static Gfx* Render(Gfx* g, u16 delta);
    static void LoadNextScene();
    static u16 LoadMap();
    static u16 LoadCredits();
    static u16 TrueName();
    static u32 ToMenu();
    static u32 GetSomeDat();
    static void InitFade(u16 id);
    static void NextFadeTally();
    static Gfx * Fade(Gfx *g, u16 delta);
};

extern cinematictext_struct *gCinematicTextP;
extern u32 cinematic_runtime; //caption clock
void NOOP_8005d704(int x);

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct CinematicText {
    static void Init(char *name);
    static void Free();
    static void SetText(char *txt, int time);
    static void Render(Gfx **GG, int delta);
    static void ResetTimer();
    static bool StringEquals(char *str, const char* word);
    static void InsertPlayerName(char *out, char *in, char *name, const char* find);
    static void NextLine();
    static void ClearRuntime();
    static void IncRuntime(Gfx **unused,int delta); // (gets the frame like Render)
    static void LoadNextLine();
    static void AllocPointer8(void);
    static void FreePointer8(void);
    static void Sequence(u32 scene);
};