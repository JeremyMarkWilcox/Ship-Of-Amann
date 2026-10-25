// PORT: the picture's shape (stage H): 4:3 as on the N64 (vanilla, the default), or wide: the 3D fills the window
// at its own aspect. Code: src/port/picture.cpp.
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
// What the camera's 4:3 aspect is multiplied by: the frame's aspect over 4/3 when wide, else 1.
float Port_PictureAspectFactor();
// How far the window reaches past each side of the 320-wide screen, in the game's screen pixels (0 unless wide): a
// rectangle meant to cover the screen is drawn from -extra to 320 + extra with libultraship's wide rectangles
// (Fast3D narrows every x back to the 4:3 centre, so the extra lands on the window's edges).
float Port_PictureWideExtra();
// The options menu's line: "Picture: 4:3" / "Picture: Wide"; Left/Right flip it; the saver writes the CVar and
// switches libultraship's aspect CVars (port/main.cpp).
const char* Port_PictureOptionText();
void Port_PictureOptionFlip();
void Port_PictureSetSaver(void (*saver)(Port_PictureShape shape));
