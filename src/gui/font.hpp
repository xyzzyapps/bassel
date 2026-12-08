// JetBrains Mono text helpers for the GUI.
//
// raylib's DrawText/MeasureText always use its built-in pixel font. There is no
// SetFontDefault(), so every text call in the GUI goes through these wrappers
// instead. The typeface is embedded in the binary (see tools/embed_font.cmake)
// and loaded from memory, which keeps the CLAP plugin self-contained.
#pragma once

#include <raylib.h>

namespace bassel::gui {

// Which embedded face to draw with. Only two weights are vendored.
enum class FontStyle { Regular = 0, Bold = 1 };

// Loads both faces from the embedded arrays. Call after InitWindow() and before
// the first frame. Returns false if the faces failed to load; the wrappers then
// fall back to raylib's default font so the GUI stays usable.
bool font_load();

// Releases both faces. Must be called while the GL context is still current,
// i.e. before CloseWindow().
void font_unload();

// Draws `s` with JetBrains Mono. Coordinates follow raylib's DrawTextEx: x/y is
// the top-left of the text, and `size` is the requested pixel height.
void draw_text(const char *s, float x, float y, float size, Color colour,
               FontStyle style = FontStyle::Regular);

// Width of `s` at `size`, in pixels, using the same face and tracking as
// draw_text(). Useful for centring labels.
float measure_text(const char *s, float size, FontStyle style = FontStyle::Regular);

} // namespace bassel::gui
