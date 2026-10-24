// The check mode's graphics section (stage A5). Called by RunCheckData after the game heap is set up.
// `dir`: a scratch folder (the screenshot check writes a PNG there).

#pragma once

#include <string>

void CheckGfx(const std::string& dir);
// The graphics checks that load assets: called after the Borg checks (which set up the asset listing).
void CheckGfxWithAssets();
