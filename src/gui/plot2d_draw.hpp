// Drawing for the Bessel tab: the head's live radial mode shapes.
// raylib-facing, so it must not include windows.h.
#pragma once

#include "core/synth.hpp"
#include "gui/ui.hpp"

namespace bassel::gui {

// Draws the live mode-shape plot inside `area`. `snap` supplies the current mode
// amplitudes, and `dt_seconds` advances the ghost fade. `scale` is the UI scale.
void draw_bessel_plot(const UiRect &area, float scale, const core::Snapshot &snap,
                      float dt_seconds);

} // namespace bassel::gui