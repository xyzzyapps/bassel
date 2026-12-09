#pragma once

#include <raylib.h>

namespace bassel::gui {

enum class FontStyle { Regular = 0, Bold = 1 };

bool font_load();

void font_unload();

void draw_text(const char *s, float x, float y, float size, Color colour,
               FontStyle style = FontStyle::Regular);

float measure_text(const char *s, float size, FontStyle style = FontStyle::Regular);

}
