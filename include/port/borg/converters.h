// PORT (A3 D6-D17): the Borg converters, one per type (src/port/borg/convert_bN.cpp). Registered in
// src/port/borg_convert.cpp. Each reads the file by offset (the layouts in docs/formats/) and writes the
// runtime struct from include/borg/.

#pragma once

#include "port/borg_convert.h"

extern const PortBorgConverter kBorg4Converter;   // lights
extern const PortBorgConverter kBorg8Converter;   // pictures
extern const PortBorgConverter kBorg1Converter;   // textures
extern const PortBorgConverter kBorg11Converter;  // samples
extern const PortBorgConverter kBorg12Converter;  // music
extern const PortBorgConverter kBorg13Converter;  // dialogue
extern const PortBorgConverter kBorg3Converter;   // cameras
extern const PortBorgConverter kBorg6Converter;   // animations
extern const PortBorgConverter kBorg7Converter;   // animated objects
extern const PortBorgConverter kBorg2Converter;   // geometry
extern const PortBorgConverter kBorg5Converter;   // models
extern const PortBorgConverter kBorg9Converter;   // maps

// Textures: un-swap the odd rows of every mipmap level (the file's TMEM order to plain row order). It is its own
// inverse. `pixels` is the first level; type, w, h and lods as in Borg1Data (convert_b1.cpp).
void Port_TextureFromTmemOrder(u8* pixels, u16 type, u32 w, u32 h, s32 lods);
