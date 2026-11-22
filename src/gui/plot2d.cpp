#include "gui/plot2d.hpp"

#include "core/bessel.hpp"

#include <algorithm>
#include <cmath>

namespace bassel::gui {
namespace {

// Colours matching the reference figure: blue, orange, green, red.
const Curve kCurves[kCurveCount] = {
    {0, "J_0", 0x1f77b4ffu},
    {1, "J_1", 0xff7f0effu},
    {2, "J_2", 0x2ca02cffu},
    {3, "J_3", 0xd62728ffu},
};

} // namespace

const Curve *bessel_curves() { return kCurves; }

int sample_bessel(int order, double xmin, double xmax, int count, float *out)
{
    if (!out || count < 2 || !(xmax > xmin)) return 0;
    const double span = xmax - xmin;
    const double step = span / static_cast<double>(count - 1);
    for (int i = 0; i < count; ++i) {
        const double x = xmin + step * static_cast<double>(i);
        out[i] = static_cast<float>(core::bessel_j(order, x));
    }
    return count;
}

int sample_cosine_reference(double xmin, double xmax, int count, float *out)
{
    if (!out || count < 2 || !(xmax > xmin)) return 0;
    const double span = xmax - xmin;
    const double step = span / static_cast<double>(count - 1);
    for (int i = 0; i < count; ++i) {
        const double x = xmin + step * static_cast<double>(i);
        out[i] = static_cast<float>(0.5 * std::cos(x));
    }
    return count;
}

int plot_zeros(int order, double xmin, double xmax, double *out, int max_out)
{
    if (!out || max_out <= 0 || !(xmax > xmin)) return 0;

    // Scan for sign changes on a fine grid, then bisect. The grid is much finer
    // than half the oscillation period (~pi), so no root can be stepped over in
    // the plotted range. Sign changes are compared by sign bit rather than by
    // the product, which underflows for small values (see core/bessel.cpp).
    constexpr int kSamples = 6000;
    const double step = (xmax - xmin) / static_cast<double>(kSamples);

    // Below this, a "root" is the trivial J_n(0) = 0 at the origin, which is not
    // a mode frequency and must not be marked.
    constexpr double kOriginGuard = 1e-9;

    int found = 0;
    double prev_x = xmin;
    double prev_v = core::bessel_j(order, prev_x);

    for (int i = 1; i <= kSamples && found < max_out; ++i) {
        const double x = xmin + step * static_cast<double>(i);
        const double v = core::bessel_j(order, x);

        // A root only counts if it is a genuine sign change away from the
        // origin. An exact zero at a sample is accepted, provided the neighbour
        // has the opposite sign, which distinguishes a real crossing from the
        // flat touch at the origin.
        double root = 0.0;
        bool have_root = false;

        if (std::signbit(prev_v) != std::signbit(v) && prev_v != 0.0 && v != 0.0) {
            double a = prev_x;
            double b = x;
            double fa = prev_v;
            for (int iter = 0; iter < 60; ++iter) {
                const double mid = 0.5 * (a + b);
                const double fm = core::bessel_j(order, mid);
                if (fm == 0.0) {
                    a = b = mid;
                    break;
                }
                if (std::signbit(fa) != std::signbit(fm)) {
                    b = mid;
                } else {
                    a = mid;
                    fa = fm;
                }
                if (b - a < 1e-12) break;
            }
            root = 0.5 * (a + b);
            have_root = true;
        } else if (v == 0.0 && x > kOriginGuard) {
            root = x;
            have_root = true;
        }

        if (have_root && root > kOriginGuard &&
            (found == 0 || std::fabs(root - out[found - 1]) > 1e-9)) {
            out[found++] = root;
        }

        prev_x = x;
        prev_v = v;
    }
    return found;
}

const char *bessel_tab_caption()
{
    return "Each curve is one drum mode. Where a curve crosses zero is a mode "
           "frequency -- that is why a drum is inharmonic, and why its partials "
           "are not whole-number multiples of the fundamental.";
}

} // namespace bassel::gui