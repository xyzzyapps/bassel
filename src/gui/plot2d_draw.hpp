// Drawing for the Bessel tab: the head's live mode shapes.
//
// Two panels, because a membrane mode is a function of TWO coordinates and the
// previous single-panel version plotted only the radial half:
//
//   left  - the radial profile J_n(j_nm rho) for each mode, scaled by its current
//           amplitude. This is where the zeros are visible, and the zeros are the
//           mode frequencies.
//   right - a top-down view of the composite surface, i.e. the actual thing the
//           ear hears: the same modes summed with their angular parts
//           cos(n(phi - strike_phi)). This is what shows that n is the number of
//           nodal diameters and why a centre strike excites only n = 0.
//
// Plotting the radial part alone was misleading rather than merely incomplete: the
// curves carry no angular information, so modes that sound completely different
// looked like the same family of squiggles.
//
// raylib-facing, so it must not include windows.h.
#pragma once

#include "core/synth.hpp"
#include "gui/ui.hpp"

namespace bassel::gui {

// How the radial panel scales its curves.
//
// Mixing "what shape is this mode" with "how loud is it right now" made the panel
// unreadable: at any moment 18 of the 24 curves were under 15% of the tallest, so
// they sat visually flat on the axis and the tab looked like it was showing five
// curves. The shape and the level are separate questions, so they get separate
// controls.
enum class CurveScale {
    Normalised, // every curve at full height, shapes only (level is in the opacity)
    Amplitude,  // height proportional to the current envelope
};

// Draws the live mode-shape view inside `area`.
// `loudest_only` isolates the strongest mode in the top-down panel instead of
// summing them all, because the true sum is usually dominated by the axial
// fundamental and reads as a featureless dome.
// `scale` selects how the radial curves are sized.
void draw_bessel_plot(const UiRect &area, float scale, const core::Snapshot &snap,
                      float dt_seconds, bool loudest_only, CurveScale curve_scale);

} // namespace bassel::gui
