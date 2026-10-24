// PORT (A3 D6-D17): the Borg converters, one per type (src/port/borg/convert_bN.cpp). Registered in
// src/port/borg_convert.cpp. Each reads the file by offset (the layouts in docs/formats/) and writes the
// runtime struct from include/borg/.

#pragma once

#include "port/borg_convert.h"

extern const PortBorgConverter kBorg4Converter;   // lights
extern const PortBorgConverter kBorg8Converter;   // pictures
