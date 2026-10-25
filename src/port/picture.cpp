// PORT: the picture's shape (stage H). See include/port/picture.h.

#include "port/picture.h"
#include "port/port_log.h"

namespace {
Port_PictureShape sShape = PORT_PICTURE_4_3;
float sFrameAspect = 4.0f / 3.0f;
void (*sSaver)(Port_PictureShape) = nullptr;
const char* const kNames[PORT_PICTURE_SHAPES] = {"4:3", "wide"};
} // namespace

void Port_PictureSetSetting(Port_PictureShape shape) {
    sShape = shape < PORT_PICTURE_SHAPES ? shape : PORT_PICTURE_4_3;
}
Port_PictureShape Port_PictureGetSetting() {
    return sShape;
}
bool Port_PictureIsWide() {
    return sShape == PORT_PICTURE_WIDE;
}
void Port_PictureSetFrame(u32 width, u32 height) {
    if (width && height) sFrameAspect = (float)width / (float)height;
}
float Port_PictureFrameAspect() {
    return sFrameAspect;
}
float Port_PictureAspectFactor() {
    if (sShape != PORT_PICTURE_WIDE) return 1.0f;
    return sFrameAspect / (4.0f / 3.0f);
}
float Port_PictureWideExtra() {
    float f = Port_PictureAspectFactor();
    return f > 1.0f ? 160.0f * (f - 1.0f) : 0.0f;
}
const char* Port_PictureOptionText() {
    return sShape == PORT_PICTURE_WIDE ? "Picture: Wide" : "Picture: 4:3";
}
void Port_PictureOptionFlip() {
    sShape = sShape == PORT_PICTURE_WIDE ? PORT_PICTURE_4_3 : PORT_PICTURE_WIDE;
    if (sSaver) sSaver(sShape);
    Port_Log("options: picture %s", kNames[sShape]);
}
void Port_PictureSetSaver(void (*saver)(Port_PictureShape)) {
    sSaver = saver;
}
