#include "gui/display.hpp"

#include <algorithm>
#include <cmath>

namespace bassel::gui {

void DisplayBlend::update(float energy, float dt_seconds)
{
    float target = 0.0f;
    if (energy >= kLiveEnergyHigh) {
        target = 1.0f;
    } else if (energy > kLiveEnergyLow) {
        target = (energy - kLiveEnergyLow) / (kLiveEnergyHigh - kLiveEnergyLow);
    }

    const float coeff = 1.0f - std::exp(-std::max(dt_seconds, 0.0f) / 0.18f);
    live += (target - live) * coeff;
    live = std::clamp(live, 0.0f, 1.0f);
}

}
