// PORT: the port's own volumes (MASTER, AMBIENCE). See include/port/volume.h.
#include "port/volume.h"
#include "port/port_log.h"

float gAmannVolMaster = 1.0f;
float gAmannVolAmbience = 1.0f;

namespace {
void (*sSaver)(float, float) = nullptr;
float sSavedMaster = 1.0f, sSavedAmbience = 1.0f;
float Clamp01(float v) {
    return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
}
} // namespace

void Port_VolumeSetSaver(void (*saver)(float master, float ambience)) {
    sSaver = saver;
}

void Port_VolumeLoaded(float master, float ambience) {
    gAmannVolMaster = sSavedMaster = Clamp01(master);
    gAmannVolAmbience = sSavedAmbience = Clamp01(ambience);
}

void Port_VolumeSaveIfChanged() {
    if (gAmannVolMaster == sSavedMaster && gAmannVolAmbience == sSavedAmbience) return;
    sSavedMaster = gAmannVolMaster;
    sSavedAmbience = gAmannVolAmbience;
    if (sSaver) sSaver(gAmannVolMaster, gAmannVolAmbience);
    Port_Log("volumes: master %.2f, ambience %.2f", gAmannVolMaster, gAmannVolAmbience);
}
