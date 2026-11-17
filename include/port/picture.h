// PORT: the picture's shape (stage H): wide, the 3D fills the window at its own aspect. Q46 (2026-11-16, Jeremy: "The
// 4:3 isn't good for anything"): the game is always wide; the options line is gone and gAmannPicture is no longer
// read. 4:3 stays only as a test (the script command "picture 4:3", not saved). Code: src/port/picture.cpp.
//
// Fast3D with its aspect-ratio CVar off draws the viewport across the window and narrows every vertex's and
// rectangle's x back to a 4:3 centre, so the game widens its 3D by building its perspective matrix with the window's
// aspect (one place: Anim.cpp's guPerspectiveF, times Port_PictureAspectFactor()), the 2D stays square and centred,
// and the overscan borders (Graphics::EndList) are left out. A rectangle meant to cover the screen is drawn wide
// (stage H2). The program (port/main.cpp) tells the frame's size each frame (Port_PictureSetFrame) and switches
// libultraship's aspect CVars when the setting changes. Saved as CVar gAmannPicture (0 4:3, 1 wide).

#pragma once

#include "typedefs.h"

enum Port_PictureShape : u8 { PORT_PICTURE_4_3 = 0, PORT_PICTURE_WIDE, PORT_PICTURE_SHAPES };

void Port_PictureSetSetting(Port_PictureShape shape);
Port_PictureShape Port_PictureGetSetting();
bool Port_PictureIsWide();   // the setting is wide (the frame may still be 4:3: a 4:3 window)
// The frame Fast3D draws, in pixels (the program, after each frame); the harness leaves 4:3.
void Port_PictureSetFrame(u32 width, u32 height);
float Port_PictureFrameAspect();   // width / height of the frame (4/3 until told)
// What the camera's 4:3 aspect is multiplied by: 1 (Fast3D shows the wider field by itself; measured in H2), unless
// the test switch below sets a factor.
float Port_PictureAspectFactor();
// The frame's aspect over 4/3 when wide (how much wider than 4:3 the picture is), else 1.
float Port_PictureWideFactor();
// (a test: a fixed factor instead of the frame's, --wide-camera <f>; 0 for the frame's)
void Port_PictureSetCameraOverride(float factor);
// A scene drawn to span the window when wide (the pause menu's scroll: its rolls sit at the field's edges, and the
// page under them spans the window, so the field is stretched to the window: the factor 1 / the wide factor while
// the scope lives; its matrices are built inside the draw).
void Port_PictureSetSpanStretch(float stretch);   // a bit more than the wide factor (the rolls' outer edges reach the window's edges; tuned by eye)
float Port_PictureSpanStretch();
struct Port_PictureSpanScope {
    Port_PictureSpanScope();
    ~Port_PictureSpanScope();
    float saved;
};
// How far the window reaches past each side of the 320-wide screen, in the game's screen pixels (0 unless wide): a
// rectangle meant to cover the screen is drawn from -extra to 320 + extra with libultraship's wide rectangles
// (Fast3D narrows every x back to the 4:3 centre, so the extra lands on the window's edges).
float Port_PictureWideExtra();
// 2D at the window's sides (stage H5): a piece that belongs at the screen's edge (the combat portraits and radar,
// a caption box's portrait and text) is moved out to the window's edge when wide: the side scope shifts every
// rectangle drawn inside it by side x extra (side -1 left, +1 right, or a fraction while a portrait slides from
// the centre); nested scopes with side 0 leave the outer one. A widget's portSide (BaseWidget) sets the scope for
// it and its children when the handler draws it. In 4:3 the extra is 0: nothing moves (vanilla bits).
struct Port_PictureSideScope {
    explicit Port_PictureSideScope(float side);
    ~Port_PictureSideScope();
    float saved;
};
float Port_PictureSide();                 // the current scope's side (0 outside one)
float Port_PictureSideShift();            // side x (extra + a 10 px tuck), in the game's screen pixels

float Port_PictureSideOf(float centreX);
// O3b: the side (-1 left, +1 right) for a piece that keeps the game's own margin from the edge when wide (the map's
// sundial and compass, the autosave note): the side scope's shift less its tuck (Jeremy: "on the outside edge but not
// too far"); 0 when not wide.
float Port_PictureEdgeSide(int dir);
float Port_PictureWideX(float x);         // a 4:3 x on the window's span when wide (0 -> -extra, 320 -> 320 + extra); x in 4:3  // the side of a piece centred at x: -1 at the left blips, +1 at the right ones, between near the centre
// The game fades out map objects and actors more than an angle off the camera's aim (ZoneEngine's RenderVoxelScenes,
// Actor's shadows: cos 37.5 and 42.5 degrees, a margin past the 4:3 view's 29). A wide window sees further to the
// sides, so the angle is widened with the picture: the cosine of atan(tan(angle) x the wide factor). In 4:3 the
// game's own cosine is returned untouched (vanilla bits).
float Port_PictureViewCos(float gameCos, float angleRadians);
// The pause snapshot's picture header (the game's 320x240 read-back of the world, drawn behind the pause menu): the
// one picture stretched across a wide window. Marked by the game code that draws it (draw_screenshot_background).
void Port_PictureMarkSnapshot(const void* borg8Header);
bool Port_PictureIsSnapshot(const void* borg8Header);
// U39: the held frame (port/held_frame.h) is drawn as the snapshot is (Port_PictureIsSnapshot is true for it too)
void Port_PictureMarkHeld(const void* borg8Header);
// Flips the shape (the script command "picture"); the saver switches libultraship's aspect CVars (port/main.cpp),
// nothing is saved.
void Port_PictureOptionFlip();
void Port_PictureSetSaver(void (*saver)(Port_PictureShape shape));
