// Which mode pattern to display. When the drum is ringing the display shows the
// live modal superposition. When it is silent there is nothing physical to
// show, so the renderer draws one genuine mode shape of this head -- the same
// J_n(j_nm r) cos(n phi) surface a textbook plots. (2,2) gives four lobes plus a
// nodal circle, which reads as a drum head rather than a dome.
#pragma once

#include <cstddef>

namespace bassel::gui {

// The real mode drawn while the head is at rest.
inline constexpr int kIdleModeN = 2; // nodal diameters
inline constexpr int kIdleModeM = 2; // nodal circles
inline constexpr float kIdlePhase = 0.42f;      // fixed azimuth, so lobes are not axis-aligned
inline constexpr float kIdleRotateSpeed = 0.09f; // radians per second
inline constexpr float kIdleTargetPeak = 1.85f;  // world units of relief

// Whether the live data is loud enough to be worth drawing, or whether the idle
// pattern should take over. The crossfade avoids a visible snap when a note
// decays through the threshold.
struct DisplayBlend {
    float live = 0.0f; // 0 = fully idle pattern, 1 = fully live data
    // Advances the blend toward the target implied by `energy`, using a short
    // time constant so it fades rather than pops.
    void update(float energy, float dt_seconds);
};

// Energy at or above this is treated as fully live; below the low threshold the
// idle pattern takes over. The gap is the crossfade band.
inline constexpr float kLiveEnergyHigh = 0.02f;
inline constexpr float kLiveEnergyLow = 0.004f;

} // namespace bassel::gui