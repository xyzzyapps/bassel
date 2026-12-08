#include "gui/plot2d.hpp"

#include "core/bessel.hpp"

#include <algorithm>
#include <cmath>

namespace bassel::gui {
namespace {

// One colour per angular family, cycling if there are more families than
// colours. Chosen to stay distinguishable against white and against each other.
constexpr unsigned int kFamilyColours[] = {
    0x1f77b4ffu, // blue    n=0
    0xff7f0effu, // orange  n=1
    0x2ca02cffu, // green   n=2
    0xd62728ffu, // red     n=3
    0x9467bdffu, // purple  n=4
    0x8c564bffu, // brown   n=5
};
constexpr int kFamilyColourCount = static_cast<int>(sizeof(kFamilyColours) / sizeof(kFamilyColours[0]));

} // namespace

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
    // Magnitude comes from the envelope, which decays smoothly; only the sign is
    // taken from the instantaneous displacement. Using |amplitude| here was a bug
    // that made the curves shimmer: the real part crosses zero at the mode
    // frequency, so the gain jumped between full and zero every cycle.
    //
    // The divisor is a constant, not the frame peak. Dividing by the peak made
    // the plot scale-invariant, so the entire note's decay was invisible.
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

} // namespace bassel::gui
