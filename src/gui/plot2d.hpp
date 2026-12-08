// 2D curve plotting for the Bessel tab.
//
// The tab shows the head's actual radial mode shapes, live. Every mode (n, m) is
// a curve J_n(j_nm * rho) over normalised radius rho in [0,1]; its height is
// scaled by that mode's current amplitude, so hitting a note makes the curves
// swell and then decay as the partials die. Plotting the static J_n(x) chart was
// truthful but inert: it did not tell you anything about what you were hearing.
//
// Sampling and axis mapping live here and are raylib-free so they can be unit
// tested; drawing is in plot2d_draw.cpp.
#pragma once

#include "core/membrane.hpp"
#include "core/synth.hpp"

#include <cstdint>

namespace bassel::gui {

// x axis is normalised radius; y is scaled displacement.
inline constexpr double kPlotXMin = 0.0;
inline constexpr double kPlotXMax = 1.0;
inline constexpr double kPlotYMin = -1.0;
inline constexpr double kPlotYMax = 1.0;

// Colour for a mode, keyed by its angular order n. Modes with the same n are the
// same family (same number of nodal diameters) and share a colour.
unsigned int mode_colour(int n);

// Fills `out` with the radial shape J_n(j_nm rho) over rho in [0,1], scaled by
// `gain`. `out` must hold `count` floats.
int sample_mode_shape(int n, int m, double gain, int count, float *out);

// The full-amplitude shape, used as a ghost so motion is visible: the real curve
// moves away from this ghost as the mode rings down.
int sample_mode_ghost(int n, int m, int count, float *out);

// Maps a data value to plot-normalised coordinates in [0,1] (y up).
inline double plot_normalise_y(double y) { return (y - kPlotYMin) / (kPlotYMax - kPlotYMin); }
inline double plot_normalise_x(double x) { return (x - kPlotXMin) / (kPlotXMax - kPlotXMin); }

// Reference envelope that maps to full plot height.
//
// This is deliberately a *constant*, not the frame's peak. Normalising by the
// frame peak made the plot scale-invariant: every curve stayed the same height
// for the whole note, so the tab looked frozen. With a fixed reference a hard
// strike fills the plot and the curves visibly shrink as the partials die, which
// is the whole point of the tab being live.
inline constexpr float kDisplayReference = 0.45f;

// Display gain for one mode: the phasor envelope against the fixed reference.
// The sign is carried through from the displacement so a mode whose displacement
// is negative draws inverted, which is physically meaningful, while the magnitude
// comes from the envelope and therefore does not flicker at the mode frequency.
float display_gain(float amplitude, float envelope);

// Human-readable explanation shown under the plot.
const char *bessel_tab_caption();

} // namespace bassel::gui
