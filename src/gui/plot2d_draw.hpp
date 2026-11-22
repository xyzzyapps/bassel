// Drawing for the Bessel tab: axes, grid, curves, legend and zero markers.
// raylib-facing, so it must not include windows.h.
#pragma once

#include "gui/plot2d.hpp"
#include "gui/ui.hpp"

namespace bassel::gui {

// Draws the 2D Bessel plot inside `area`. `scale` is the UI scale factor.
// `highlight_zero` marks the zero nearest this x value (or negative to skip),
// which the GUI uses to tie the plot to the currently sounding partial.
void draw_bessel_plot(const UiRect &area, float scale);

} // namespace bassel::gui