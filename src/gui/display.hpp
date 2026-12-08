// Visibility of the live displacement in the 3D view.
//
// The head is drawn flat when it is at rest, so there is no decorative pattern
// to crossfade to any more. The blend still exists because the surface should
// not pop the instant the first sample of a note arrives, nor vanish the moment
// the ring decays below a threshold: it fades the live relief in and out.
#pragma once

namespace bassel::gui {

struct DisplayBlend {
    float live = 0.0f; // 0 = flat rest, 1 = full live displacement

    // Advances the blend toward the target implied by `energy`, using a short
    // time constant so it fades rather than pops.
    void update(float energy, float dt_seconds);
};

// Energy at or above this is treated as fully live; below the low threshold the
// head is treated as at rest. The gap is the crossfade band.
inline constexpr float kLiveEnergyHigh = 0.02f;
inline constexpr float kLiveEnergyLow = 0.004f;

} // namespace bassel::gui
