// PORT: enlarging a 2D picture k times with a filter (the 2D FILTER line's UPSCALED; docs/formats/borg8-image.md).
// Code: src/port/upscale.cpp. Plain C++ (no game headers): pixels in, pixels out.
//
// The game's 2D art is small pre-rendered pictures with soft edges; stretched to a window, point sampling shows
// them as blocks and bilinear as a smear. Here a picture is enlarged once, when it is first drawn:
//   soft    bicubic (Catmull-Rom) of colour and alpha;
//   clean   the same, then the alpha's edges steepened where the picture had a hard edge (lettering, outlines,
//           cut-outs; a slow ramp such as a shadow or a gradient is left as it is), and for full-colour pictures an
//           unsharp mask on the colour. THE DEFAULT, picked by eye (2026-11-23).

#pragma once

#include <cstdint>
#include <vector>

enum Port_UpscaleMode : uint8_t { PORT_UPSCALE_SOFT = 0, PORT_UPSCALE_CLEAN, PORT_UPSCALE_MODES };

// `src`: w x h pixels of 4 bytes (red, green, blue, alpha; alpha not multiplied in), rows top first.
// `out`: (w * k) x (h * k) pixels of the same kind. `sharpenColour`: the colour's unsharp mask (clean mode; off for
// the white pictures the game tints). `cellW`, `cellH`: 0, or the size of a grid's cells (a font sheet): each cell is
// then enlarged on its own, so no letter's edge takes colour from its neighbour's.
void Port_UpscaleRgba(const uint8_t* src, int w, int h, int k, Port_UpscaleMode mode, bool sharpenColour, int cellW,
                      int cellH, std::vector<uint8_t>* out);
