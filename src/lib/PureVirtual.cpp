// =============================================================================
// Library: __pure_virtual, the C++ runtime's "called a pure virtual function"
//
// GCC fills the vtable slots of pure virtual functions with this function.
// The retail game's version does nothing.
//
// Used by: every vtable with a pure virtual function (BaseWidget's and others).
//
// ROM: 0xB4DB0-0xB4DC0 (Rev 1); yaml name "other/NOOP"
// =============================================================================
// BUILD: other/NOOP b4db0

#include "globals.h"

// Nothing (the C++ runtime calls it for a pure virtual function).
extern "C" void __pure_virtual() {
}
