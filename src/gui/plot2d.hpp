#pragma once

#include "core/membrane.hpp"
#include "core/synth.hpp"

#include <cstdint>

namespace bassel::gui {

inline constexpr double kPlotXMin = 0.0;
inline constexpr double kPlotXMax = 1.0;
inline constexpr double kPlotYMin = -1.0;
inline constexpr double kPlotYMax = 1.0;

unsigned int mode_colour(int n);

int sample_mode_shape(int n, int m, double gain, int count, float *out);

int sample_mode_ghost(int n, int m, int count, float *out);

inline double plot_normalise_y(double y) { return (y - kPlotYMin) / (kPlotYMax - kPlotYMin); }
inline double plot_normalise_x(double x) { return (x - kPlotXMin) / (kPlotXMax - kPlotXMin); }

inline constexpr float kDisplayReference = 0.39f;

float display_gain(float amplitude, float envelope);

const char *bessel_tab_caption();

}
