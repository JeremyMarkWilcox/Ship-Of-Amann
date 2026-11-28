// PORT: the picture's shape (stage H). See include/port/picture.h.

#include "port/picture.h"
#include "port/port_log.h"
#include <cmath>

namespace {
Port_PictureShape sShape = PORT_PICTURE_WIDE;   // Q46: always wide for players (4:3 only for the test scripts)
float sFrameAspect = 4.0f / 3.0f;
float sCameraOverride = 0.0f;
float sSpanFactor = 0.0f;   // the span scope's factor while one lives
float sSpanStretch = 0.87f;  // the pause scene's camera factor in wide (tuned by eye at 16:9, H5: the rolls at the window's edges, the pages 4:3 between them)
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
    if (sSpanFactor > 0.0f) return sSpanFactor;
    if (sCameraOverride > 0.0f) return sCameraOverride;
    return 1.0f;
}
float Port_PictureWideFactor() {
    return sShape == PORT_PICTURE_WIDE ? sFrameAspect / (4.0f / 3.0f) : 1.0f;
}
void Port_PictureSetCameraOverride(float factor) {
    sCameraOverride = factor;
}
Port_PictureSpanScope::Port_PictureSpanScope() : saved(sSpanFactor) {
    // the rolls' scene: its camera factor is the stretch itself (below 1 moves the rolls outward; in 4:3 nothing)
    sSpanFactor = Port_PictureWideFactor() > 1.0f ? sSpanStretch : 0.0f;
}
void Port_PictureSetSpanStretch(float stretch) {
    sSpanStretch = stretch > 0.4f && stretch < 2.0f ? stretch : 0.87f;
}
float Port_PictureSpanStretch() {
    return sSpanStretch;
}
Port_PictureSpanScope::~Port_PictureSpanScope() {
    sSpanFactor = saved;
}
float Port_PictureWideExtra() {
    float f = Port_PictureWideFactor();
    return f > 1.0f ? 160.0f * (f - 1.0f) : 0.0f;
}
float sSide = 0.0f;
Port_PictureSideScope::Port_PictureSideScope(float side) : saved(sSide) {
    if (side != 0.0f) sSide = side < -1.0f ? -1.0f : side > 1.0f ? 1.0f : side;
}
Port_PictureSideScope::~Port_PictureSideScope() {
    sSide = saved;
}
float Port_PictureSide() {
    return sSide;
}
// (the pieces keep the game's margin from the window's edge, less a tuck: 20 px of margin looked like padding
// in a wide window, Jeremy)
const float kSideTuck = 10.0f;
float Port_PictureSideShift() {
    float extra = Port_PictureWideExtra();
    // (U67) whole game pixels: the window's extra is rarely whole (64.397 at 2560 x 1369), and text moved part-way
    // into a pixel came out with smeared edges (Jeremy's painted letters in the conversation box, 2026-11-27)
    return extra > 0.0f ? roundf(sSide * (extra + kSideTuck)) : 0.0f;
}

float Port_PictureEdgeSide(int dir) {
    float extra = Port_PictureWideExtra();
    return extra > 0.0f ? (dir < 0 ? -1.0f : 1.0f) * extra / (extra + kSideTuck) : 0.0f;
}

float Port_PictureSideOf(float centreX) {
    // the combat blips' centres sit about 127 pixels off the screen's centre (the enemies' at 33, the party's at
    // 282); a portrait sliding out from the centre moves out in step
    float side = (centreX - 160.0f) / 100.0f;
    return side < -1.0f ? -1.0f : side > 1.0f ? 1.0f : side;
}
float Port_PictureWideX(float x) {
    float f = Port_PictureWideFactor();
    return f > 1.0f ? 160.0f + (x - 160.0f) * f : x;
}
const void* sSnapshot = nullptr;
void Port_PictureMarkSnapshot(const void* h) {
    sSnapshot = h;
}
const void* sHeldPicture = nullptr;
void Port_PictureMarkHeld(const void* h) {
    sHeldPicture = h;
}
bool Port_PictureIsSnapshot(const void* h) {
    return h && (h == sSnapshot || h == sHeldPicture);
}
float Port_PictureViewCos(float gameCos, float angleRadians) {
    float f = Port_PictureWideFactor();
    if (f <= 1.0f) return gameCos;
    // plus 7 degrees: a tree's trunk is what is tested, and its canopy reaches further in (Jeremy still saw
    // pop-in at the exact widening)
    return cosf(atanf(tanf(angleRadians) * f) + 0.122f);
}
void Port_PictureOptionFlip() {
    sShape = sShape == PORT_PICTURE_WIDE ? PORT_PICTURE_4_3 : PORT_PICTURE_WIDE;
    if (sSaver) sSaver(sShape);
    Port_Log("options: picture %s", kNames[sShape]);
}
void Port_PictureSetSaver(void (*saver)(Port_PictureShape)) {
    sSaver = saver;
}
