#pragma once

#include "core/synth.hpp"
#include "gui/ui.hpp"

namespace bassel::gui {

enum class CurveScale {
    Normalised,
    Amplitude,
};

void draw_bessel_plot(const UiRect &area, float scale, const core::Snapshot &snap,
                      float dt_seconds, const core::Loading &loading, bool loudest_only,
                      CurveScale curve_scale);

}
