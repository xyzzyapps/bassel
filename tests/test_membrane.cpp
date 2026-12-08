// Membrane geometry tests: radial basis, normalisation and excitation pattern.
#include "core/bessel.hpp"
#include "core/membrane.hpp"

#include <cmath>
#include <cstdio>

using namespace bassel::core;

namespace {
int g_fails = 0;
void check(bool ok, const char *what, double detail = 0.0)
{
    if (!ok) {
        ++g_fails;
        std::printf("  FAIL %s (%.6g)\n", what, detail);
    } else {
        std::printf("  ok   %s\n", what);
    }
}
} // namespace

int main()
{
    std::printf("mode table\n");
    {
        const ModeTable &t = mode_table();
        check(t.ratio_min == 1.0, "min ratio is the fundamental", t.ratio_min);
        check(t.ratio_max > 1.0, "max ratio above fundamental", t.ratio_max);

        bool has_axial = false;
        bool has_angular = false;
        for (int i = 0; i < kModeCount; ++i) {
            if (t.modes[i].n == 0) has_axial = true;
            if (t.modes[i].n > 0) has_angular = true;
            if (t.modes[i].ratio <= 0.0) check(false, "ratio positive", t.modes[i].ratio);
        }
        check(has_axial, "table contains axial modes");
        check(has_angular, "table contains angular modes");
    }

    std::printf("radial basis\n");
    {
        // Clamped at the rim: every mode is zero there.
        for (int n = 0; n <= 4; ++n)
            for (int m = 1; m <= 3; ++m) {
                const double v = radial_shape(n, m, 1.0);
                char buf[64];
                std::snprintf(buf, sizeof(buf), "J%d(%d) vanishes at the rim", n, m);
                check(std::fabs(v) < 1e-12, buf, v);
            }

        // Normalised: the peak magnitude over the head is 1.
        for (int n = 0; n <= 4; ++n)
            for (int m = 1; m <= 3; ++m) {
                double peak = 0.0;
                for (int i = 0; i <= 400; ++i)
                    peak = std::max(peak, std::fabs(radial_shape(n, m, i / 400.0)));
                char buf[64];
                std::snprintf(buf, sizeof(buf), "J%d(%d) normalised peak", n, m);
                check(std::fabs(peak - 1.0) < 1e-3, buf, peak);
            }

        // The fundamental is largest at the centre and monotonic on the way out.
        bool monotonic = true;
        double prev = radial_shape(0, 1, 0.0);
        for (int i = 1; i <= 100; ++i) {
            const double v = radial_shape(0, 1, i / 100.0);
            if (v > prev + 1e-12) monotonic = false;
            prev = v;
        }
        check(monotonic, "fundamental decays monotonically from the centre");
        check(std::fabs(radial_shape(0, 1, 0.0) - 1.0) < 1e-12, "fundamental peaks at 1 at centre");
    }

    std::printf("strike excitation\n");
    {
        // A centre strike must excite only n = 0 modes: J_n(0) = 0 for n > 0.
        for (int n = 1; n <= 4; ++n)
            for (int m = 1; m <= 3; ++m) {
                const double e = strike_excitation(n, m, 0.0);
                char buf[64];
                std::snprintf(buf, sizeof(buf), "centre strike excites no J%d(%d)", n, m);
                check(std::fabs(e) < 1e-12, buf, e);
            }

        // The n = 0, m = 1 mode is excited hardest from the centre.
        const double centre = std::fabs(strike_excitation(0, 1, 0.0));
        const double near_rim = std::fabs(strike_excitation(0, 1, 0.95));
        check(centre > near_rim, "fundamental weakest when struck at the rim", near_rim);

        // A rim strike must excite angular modes.
        double angular = 0.0;
        for (int n = 1; n <= 4; ++n) angular += std::fabs(strike_excitation(n, 1, 0.85));
        check(angular > 0.1, "rim strike excites angular modes", angular);
    }

    std::printf("displacement field\n");
    {
        const ModeTable &t = mode_table();
        double amps[kModeCount] = {};
        amps[0] = 1.0; // fundamental only
        // Fundamental is axisymmetric: displacement cannot depend on phi.
        const double a = displacement_at(t, amps, 0.5, 0.0, 0.0);
        const double b = displacement_at(t, amps, 0.5, 1.234, 0.777);
        check(std::fabs(a - b) < 1e-12, "fundamental is axisymmetric", a - b);
        check(std::fabs(displacement_at(t, amps, 1.0, 0.0, 0.0)) < 1e-12, "rim displacement is zero");

        // An angular mode must rotate with the strike azimuth.
        amps[0] = 0.0;
        for (int i = 0; i < kModeCount; ++i)
            if (t.modes[i].n == 2 && t.modes[i].m == 1) amps[i] = 1.0;
        const double same = displacement_at(t, amps, 0.6, 0.5, 0.5);
        const double rotated = displacement_at(t, amps, 0.6, 0.5 + 3.14159265, 0.5);
        check(std::fabs(same - rotated) < 1e-9, "n=2 pattern is pi-periodic", same - rotated);
    }

    std::printf("\n%s (%d failures)\n", g_fails == 0 ? "ALL PASS" : "FAILURES", g_fails);
    return g_fails == 0 ? 0 : 1;
}
