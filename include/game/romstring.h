// Text strings read from the ROM.
// Code: src/game/RomStrings.cpp

#pragma once

#include "engine/romcopy.h"
#include "lib/stringDecrypt.h"

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct RomString {
static char** Load(void *romAddr,size_t size);
static void Free(char** strings);
};