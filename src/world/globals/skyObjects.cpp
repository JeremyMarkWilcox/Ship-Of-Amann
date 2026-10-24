// =============================================================================
// Global variables that used to be defined in skyObjects.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// This file is not built yet.
// ROM: Rev 1 RAM addresses, read from the ROM's own instructions (for a variable in .data
// the ROM offset is RAM - 0x7FFFF400; .bss variables have no bytes in the ROM):
//   gLensFlareData: 0x800DDBB0
//   gLensFlarePos: 0x800DDC30
//   gLensflare: 0x800DDC38
//   gCloudCount: 0x800DDC40
//   gCloudBorg8: 0x800DDC44
//   gCloudData: 0x800DDC48
//   gSkyObjectMoonIndex: 0x800DE270
//   gSkyobjectsCount: 0x800DE272
//   moon_phase: 0x800DE274
//   skyobjects_borg8: 0x800DE278
//   gMoonBorg8: 0x800DE27C
//   gSunObjP: 0x800DE280
//   gMoonObjP: 0x800DE284
//   skyobjectStructs: 0x800DE288
//   lensflare_bss: 0x800E68D0
//   gCloudBorg8Base: 0x800E68E0
//   sSkyObjBss: 0x800E68F0
// =============================================================================

#include "world/skyObjects.h"

// PORT: size from the N64 layout: 0x800DDBB0 to gLensFlarePos at 0x800DDC30 = 0x80 bytes / 16 per entry.
// Initial values are in the ROM (A3); zeros until then.
lensflare_data gLensFlareData[8];

vec2f gLensFlarePos;

Borg8Header** gLensflare;

u8 lensflare_bss;

u16 gCloudCount;

Borg8Header** gCloudBorg8;

// PORT: size from the N64 layout: 0x800DDC48 to 0x800DE270 = 0x628 bytes / 28 per entry = 56
// (55 clouds and the CloudTypeEND marker, plus alignment). Initial values are in the ROM (A3):
// with zeros, Clouds::Init's search for CloudTypeEND would run past the end, so A3 must fill it
// before clouds are used.
cloudStruct gCloudData[56];

Borg8Header* gCloudBorg8Base[3];

u16 gSkyObjectMoonIndex;

u16 gSkyobjectsCount;

u8 moon_phase;

Borg8Header** skyobjects_borg8;

void* gMoonBorg8;

SkyobjectStruct* gSunObjP;

SkyobjectStruct* gMoonObjP;

SkyobjectStruct skyobjectStructs[94];

Borg8Header* sSkyObjBss[3];
