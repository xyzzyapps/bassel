#include "gui/plot2d.hpp"

#include "core/bessel.hpp"

#include <algorithm>
#include <cmath>

namespace bassel::gui {
namespace {

constexpr unsigned int kFamilyColours[] = {
    0x1f77b4ffu,
    0xff7f0effu,
    0x2ca02cffu,
    0xd62728ffu,
    0x9467bdffu,
    0x8c564bffu,
};
constexpr int kFamilyColourCount = static_cast<int>(sizeof(kFamilyColours) / sizeof(kFamilyColours[0]));

}

unsigned int mode_colour(int n)
{
    const int i = ((n % kFamilyColourCount) + kFamilyColourCount) % kFamilyColourCount;
    return kFamilyColours[i];
}

int sample_mode_shape(int n, int m, double gain, int count, float *out)
{
    if (!out || count < 2) return 0;
    const double step = (kPlotXMax - kPlotXMin) / static_cast<double>(count - 1);
    for (int i = 0; i < count; ++i) {
        const double rho = kPlotXMin + step * static_cast<double>(i);
        out[i] = static_cast<float>(core::radial_shape(n, m, rho) * gain);
    }
    return count;
}

int sample_mode_ghost(int n, int m, int count, float *out)
{
    return sample_mode_shape(n, m, 1.0, count, out);
}

float display_gain(float amplitude, float envelope)
{
    const float g = envelope / kDisplayReference;
    const float sign = (amplitude < 0.0f) ? -1.0f : 1.0f;
    return std::clamp(g, 0.0f, 1.0f) * sign;
}

const char *bessel_tab_caption()
{
    return "Left: each mode's radial shape across the head, where the zeros are "
           "its nodal circles. Right: the same modes summed with their angular "
           "parts, seen from above -- so the lobes you see are the shape that is "
           "actually sounding, and colours group modes by how many diameters they "
           "divide the head into.";
}

}
