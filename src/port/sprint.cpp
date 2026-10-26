// PORT: sprinting (stage I0): see port/sprint.h.
#include "port/sprint.h"
#include "port/port_log.h"

namespace {
bool sAllowed = true;
bool sOn = false;
float sFactor = 1.0f;       // the current pace
const float kTop = 2.0f;    // full sprint: twice the pace
const float kRamp = 1.0f / 30.0f;   // the pace changes by this per frame: 1 -> 2 in half a second
} // namespace

void Port_SprintSetAllowed(bool allowed) {
    sAllowed = allowed;
    if (!allowed) sOn = false;
}
bool Port_SprintAllowed() {
    return sAllowed;
}
static void (*sSaver)(bool) = nullptr;
const char* Port_SprintOptionText() {
    return sAllowed ? "SPRINT: ON" : "SPRINT: OFF";
}
void Port_SprintOptionFlip() {
    Port_SprintSetAllowed(!sAllowed);
    if (sSaver) sSaver(sAllowed);
    Port_Log("options: sprint %s", sAllowed ? "allowed" : "off");
}
void Port_SprintSetSaver(void (*saver)(bool)) {
    sSaver = saver;
}
void Port_SprintToggle() {
    Port_SprintSet(!sOn);
}
void Port_SprintSet(bool on) {
    if (!sAllowed) on = false;
    if (on == sOn) return;
    sOn = on;
    Port_Log("sprint %s", on ? "on" : "off");
}
bool Port_SprintOn() {
    return sOn;
}
float Port_SprintFactor() {
    return sFactor;
}
float Port_SprintStep(s16 delta) {
    if (delta <= 0) return sFactor;
    for (s16 i = 0; i < delta; i++) {
        if (sOn && sFactor < kTop) sFactor = sFactor + kRamp > kTop ? kTop : sFactor + kRamp;
        if (!sOn && sFactor > 1.0f) sFactor = sFactor - kRamp < 1.0f ? 1.0f : sFactor - kRamp;
    }
    return sFactor;
}
