// Things in the sky: sun, moons, stars, clouds and lens flare.
// Code: src/world/SkyObjects.cpp, src/world/Lensflare.cpp, src/world/Clouds.cpp

#pragma once

#include "borg/n64Borg.h"

//combine headers for lensflare, cloud and skyobjects scripts

struct lensflare_data {
    u8 imgIndex;
    float f0;
    float f1;
    Color32 col;
};

extern lensflare_data gLensFlareData[];
extern vec2f gLensFlarePos;
extern Borg8Header** gLensflare;

extern u8 lensflare_bss;

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct Lensflare {
    static void Init();
    static void Free();
    static Gfx* Render(Gfx* g);
};

enum CloudType{
    CloudTypeA,CloudTypeB,CloudTypeC,CloudTypeEND
};

struct cloudStruct {
    u8 index; //which image to use for this cloud
    vec3f v3; //y always 10 and never used
    u32 unused; //always 0, never read/written
    Color32 col; //only alpha used, R/G/B drawn instead from gGlobals.sky.colors[3]
    float threshold; // shown while the cloudiness (gGlobals.cloudsFloat) is at least this
};


extern u16 gCloudCount;
extern Borg8Header** gCloudBorg8;
extern cloudStruct gCloudData[];

extern Borg8Header* gCloudBorg8Base[3];

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct Clouds {
    static void Init();
    static void Free();
    static Gfx* Render(Gfx* g);
    static void CalcWind();
};

struct SkyobjectStruct {
    u8 index;
    float scale; // picture scale: stars .2 (then STAR_SCALE), sun/moon 1.0
    vec2f pos;
    Color32 col; //always {250,250,250,250}. Sun uses gGlobals.sky.colors[4]
};

enum SkyObjType{
    SkyObj_Sun,SkyObj_Moon,SkyObj_Star,SkyObjEND
};

extern u16 gSkyObjectMoonIndex;
extern u16 gSkyobjectsCount;
extern u8 moon_phase;
extern Borg8Header** skyobjects_borg8; // one picture per sky object
extern void* gMoonBorg8; // only written. (void*: as a Borg8Header* the compiler thinks the picture-list stores in Skyobjects::Init could change it, and Init stops matching)
extern SkyobjectStruct* gSunObjP;
extern SkyobjectStruct* gMoonObjP;
extern SkyobjectStruct skyobjectStructs[]; // ends with an SkyObjEND entry

extern Borg8Header* sSkyObjBss[3];

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct Skyobjects {
    static void Init();
    static void Free();
    static Gfx* Render(Gfx* g);
    static void UpdateSunMoon();
    static void UpdateSun();
    static void UpdateMoon();
};