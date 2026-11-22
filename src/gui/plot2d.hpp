// 2D curve plotting for the Bessel tab. The sampling and axis mapping live here
// and are raylib-free so they can be unit tested; drawing is in plot2d_draw.cpp.
//
// The tab exists because Bessel functions look intimidating and are not: each
// J_n is just a wave that starts at the origin, overshoots, and then dies away
// while oscillating with a period approaching 2*pi. The zeros of these curves
// are exactly the drum's mode frequencies, which is the whole reason the
// instrument sounds inharmonic.
#pragma once

#include <cstdint>

namespace bassel::gui {

// One plotted curve.
struct Curve {
    int order;              // Bessel order n
    const char *label;      // legend text, e.g. "J_1"
    unsigned int rgba;      // packed 0xRRGGBBAA
};

// The curves the Bessel tab shows, in the order of the reference figure.
inline constexpr int kCurveCount = 4;
const Curve *bessel_curves();

// Sampling range of the x axis.
inline constexpr double kPlotXMin = 0.0;
inline constexpr double kPlotXMax = 30.0;
inline constexpr double kPlotYMin = -0.6;
inline constexpr double kPlotYMax = 1.05;

// Samples a curve at `count` evenly spaced x values across [xmin, xmax].
// Returns the number written, which is `count` unless count < 2.
// `out` must hold `count` floats.
int sample_bessel(int order, double xmin, double xmax, int count, float *out);

// The dashed reference curve 0.5 * cos(x), so the reader can see that a Bessel
// function is a wave whose amplitude decays and whose phase drifts.
int sample_cosine_reference(double xmin, double xmax, int count, float *out);

// Maps a data value to plot-normalised coordinates in [0,1] (y up).
// inline: these are defined here because they are trivial, but a header
// definition still needs inline or every including TU emits a symbol.
inline double plot_normalise_y(double y) { return (y - kPlotYMin) / (kPlotYMax - kPlotYMin); }
inline double plot_normalise_x(double x) { return (x - kPlotXMin) / (kPlotXMax - kPlotXMin); }

// The zeros of J_n inside the plotted range, in ascending order. These are the
// drum's radial eigenvalues, so marking them ties the maths to the sound.
// Returns how many were written; `out` must hold `max_out` doubles.
int plot_zeros(int order, double xmin, double xmax, double *out, int max_out);

// Human-readable explanation shown under the plot, chosen so a non-specialist
// can tell what they are looking at.
const char *bessel_tab_caption();

} // namespace bassel::gui