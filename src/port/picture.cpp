// PORT: the picture's shape (stage H). See include/port/picture.h.

#include "port/picture.h"
#include "port/port_log.h"

namespace {
Port_PictureShape sShape = PORT_PICTURE_4_3;
float sFrameAspect = 4.0f / 3.0f;
float sCameraOverride = 0.0f;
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
    // Measured (H2, Jeremy's screenshots): with its aspect CVar off, Fast3D already shows the wider field through the
    // game's own 4:3 projection, undistorted; multiplying the camera's aspect by the frame's squeezed the picture by
    // that much. So the factor is 1; the test switch stays for another look some day.
    if (sShape != PORT_PICTURE_WIDE) return 1.0f;
    if (sCameraOverride > 0.0f) return sCameraOverride;
    return 1.0f;
}
float Port_PictureWideFactor() {
    return sShape == PORT_PICTURE_WIDE ? sFrameAspect / (4.0f / 3.0f) : 1.0f;
}
void Port_PictureSetCameraOverride(float factor) {
    sCameraOverride = factor;
}
float Port_PictureWideExtra() {
    float f = Port_PictureWideFactor();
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
