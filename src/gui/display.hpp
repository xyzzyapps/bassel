#pragma once

namespace bassel::gui {

struct DisplayBlend {
    float live = 0.0f;

    void update(float energy, float dt_seconds);
};

inline constexpr float kLiveEnergyHigh = 0.02f;
inline constexpr float kLiveEnergyLow = 0.004f;

}
