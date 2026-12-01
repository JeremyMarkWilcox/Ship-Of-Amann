// PORT (U87, Q84): OLD CONTROLLERS. See include/port/old_pads.h.
#include "port/old_pads.h"
#include "port/port_log.h"

namespace {
bool sOn = false;
void (*sSaver)(bool) = nullptr;
}   // namespace

void Port_OldPadsSet(bool on) { sOn = on; }
bool Port_OldPadsOn() { return sOn; }
const char* Port_OldPadsOptionText() { return sOn ? "OLD CONTROLLERS: ON" : "OLD CONTROLLERS: OFF"; }
void Port_OldPadsOptionFlip() {
    sOn = !sOn;
    if (sSaver) sSaver(sOn);
    Port_Log("options: old controllers (DirectInput) %s from the next start", sOn ? "on" : "off");
}
void Port_OldPadsSetSaver(void (*saver)(bool)) { sSaver = saver; }
