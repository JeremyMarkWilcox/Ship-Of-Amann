// The sky.
// Code: src/world/Sky.cpp

#pragma once

#include "borg/n64Borg.h"

struct SkySubstruct {
    Borg8Header *Borg8;
    Color32* Bitmap;
    s16 type; // signed: the ROM loads it with lh
};

struct SkyStruct {
    s16 Type; //use enum SkyType (signed: the ROM loads it with lh)
    SkySubstruct obj4;
    SkySubstruct obj10;
    Color32 *gradient;
    Color32 colors[5];
    float gray;
    float grayDelta;
    float lensFlareVal;
    float brightness;        // multiplies the sky colours (1 = full); fades towards brightnessTarget
    float brightnessTarget;
    float brightnessStep;    // change per frame while fading (0: not fading)
};

enum SkyType{
  SkyType0,//unused?
  SkyType1,
  SkyType2,
  SkyTypeOutdoor,
  SkyType4,
};

extern u32 sResetColorFlag;
extern s16 sStormTimer;

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct Sky {
  static void ResetSubstruct(SkySubstruct* sub);
  static void FreeSubstruct(SkySubstruct *sub);
  static void loadDay(SkySubstruct *sub, s16 type);
  static void AllocGradient(void);
  static void Free();
  static void Reset();
  static int GenerateGradient(Color32 *,Color32 *,float,float,float,Color32 *,float);
  static void GenerateSky(Color32 *day,Color32 *newDay,float time,float gray,s16 row,vec3f *out);
  static void SetColors(Color32 *col0,Color32 *col1,float time,float gray,Color32 *mainTint,
                   Color32 *skyTint,Color32 *fogTint,Color32 *cloudTint,Color32 *sunTint,
                   float extra);
  static void ResetGradient(Color32 *c);
  static Gfx* RenderGradient(Gfx *g,Color32 *cols,u16 h);
  static Gfx* RenderSky(Gfx *gfx,s16 delta);
  static void Set2Floats(float target, float time);
  static void SetBackgroundType(s16 type,s16 obj,float grayDelta);
  static void ClearColors();
  static void ResetColors();
};

void SetPlainBackground(void); // unused: set the plain background and free the sky

#define gMainColor gGlobals.sky.colors[0]
#define gSkyColor gGlobals.sky.colors[1]
#define gFogColor gGlobals.sky.colors[2]
#define gCloudColor gGlobals.sky.colors[3]
#define gSunColor gGlobals.sky.colors[4]