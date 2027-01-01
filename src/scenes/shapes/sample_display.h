// A display that means nothing, but has in it what real ones have: titles, hairlines, rows, a chosen one, a limit, a button, marks over the
// picture. To look at the light of the user interface (base/ui_light.h) without a game behind it.
#pragma once

#include <imgui.h>

// Over a picture of this size. behind: ui_backdrop(), or 0. whole: a screen that fills the picture, without the marks beside it.
void sample_display(ImDrawList& list, ImVec2 size, ImTextureID behind, bool whole);
