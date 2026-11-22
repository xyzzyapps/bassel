// Tests for the Bessel tab's sampling and axis mapping. The drawing is not
// tested here (it needs a GL context); everything that could be wrong
// numerically is.
#include "core/bessel.hpp"
#include "gui/plot2d.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>

using namespace bassel::gui;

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
    std::printf("curve set\n");
    {
        const Curve *c = bessel_curves();
        check(c[0].order == 0 && c[1].order == 1 && c[2].order == 2 && c[3].order == 3,
              "curves are J0..J3 in order");
        for (int i = 0; i < kCurveCount; ++i) {
            check(c[i].label != nullptr && c[i].label[0] != '\0', "curve has a legend label");
        }
        // Distinct colours, so the four curves remain tellable apart.
        bool distinct = true;
        for (int i = 0; i < kCurveCount; ++i)
            for (int j = i + 1; j < kCurveCount; ++j)
                if (c[i].rgba == c[j].rgba) distinct = false;
        check(distinct, "curve colours are distinct");
    }

    std::printf("sampling\n");
    {
        constexpr int kN = 400;
        float buf[kN];
        const int n = sample_bessel(0, kPlotXMin, kPlotXMax, kN, buf);
        check(n == kN, "sample count honoured", n);
        check(std::fabs(buf[0] - 1.0f) < 1e-6f, "J0 starts at 1", buf[0]);
        check(std::fabs(buf[kN - 1] - bassel::core::bessel_j(0, kPlotXMax)) < 1e-6f,
              "last sample is at xmax", buf[kN - 1]);

        // Every sample must agree with the reference implementation.
        bool agrees = true;
        for (int i = 0; i < kN; ++i) {
            const double x = kPlotXMin + (kPlotXMax - kPlotXMin) * i / (kN - 1);
            if (std::fabs(buf[i] - bassel::core::bessel_j(0, x)) > 1e-6) agrees = false;
        }
        check(agrees, "samples match the core J0");

        // J1 starts at zero, J2 too; J0 does not.
        sample_bessel(1, kPlotXMin, kPlotXMax, kN, buf);
        check(std::fabs(buf[0]) < 1e-6f, "J1 starts at 0", buf[0]);
        sample_bessel(2, kPlotXMin, kPlotXMax, kN, buf);
        check(std::fabs(buf[0]) < 1e-6f, "J2 starts at 0", buf[0]);

        // Degenerate requests must not write or crash.
        check(sample_bessel(0, 0.0, 1.0, 1, buf) == 0, "count < 2 rejected");
        check(sample_bessel(0, 1.0, 0.0, 100, buf) == 0, "inverted range rejected");
        check(sample_bessel(0, 0.0, 1.0, 100, nullptr) == 0, "null output rejected");
    }

    std::printf("cosine reference\n");
    {
        constexpr int kN = 200;
        float buf[kN];
        check(sample_cosine_reference(kPlotXMin, kPlotXMax, kN, buf) == kN, "reference sampled");
        check(std::fabs(buf[0] - 0.5f) < 1e-6f, "0.5*cos(0) = 0.5", buf[0]);
        const double x = kPlotXMin + (kPlotXMax - kPlotXMin) * 37 / (kN - 1);
        check(std::fabs(buf[37] - 0.5 * std::cos(x)) < 1e-5, "reference matches 0.5*cos");
    }

    std::printf("axis mapping\n");
    {
        check(std::fabs(plot_normalise_y(kPlotYMin) - 0.0) < 1e-12, "ymin maps to 0");
        check(std::fabs(plot_normalise_y(kPlotYMax) - 1.0) < 1e-12, "ymax maps to 1");
        check(plot_normalise_y(1.0) > 0.9 && plot_normalise_y(1.0) < 1.0, "1.0 is near the top");
        check(plot_normalise_y(0.0) > 0.0 && plot_normalise_y(0.0) < 1.0, "zero is interior");

        check(std::fabs(plot_normalise_x(kPlotXMin)) < 1e-12, "xmin maps to 0");
        check(std::fabs(plot_normalise_x(kPlotXMax) - 1.0) < 1e-12, "xmax maps to 1");
        check(std::fabs(plot_normalise_x(15.0) - 0.5) < 1e-12, "midpoint maps to 0.5");

        // The plotting range must actually contain the curves it claims to show.
        check(kPlotYMin <= -0.45 && kPlotYMax >= 1.0, "y range holds the curves");
    }

    std::printf("zero markers\n");
    {
        // The zeros found must be real zeros of the function.
        for (int order = 0; order <= 3; ++order) {
            double zeros[24];
            const int n = plot_zeros(order, kPlotXMin, kPlotXMax, zeros, 24);
            char buf[64];
            std::snprintf(buf, sizeof(buf), "J%d has zeros in range", order);
            check(n > 0, buf, n);

            bool all_roots = true;
            bool ascending = true;
            for (int i = 0; i < n; ++i) {
                if (std::fabs(bassel::core::bessel_j(order, zeros[i])) > 1e-8) all_roots = false;
                if (i > 0 && zeros[i] <= zeros[i - 1]) ascending = false;
                if (zeros[i] < kPlotXMin || zeros[i] > kPlotXMax) all_roots = false;
            }
            std::snprintf(buf, sizeof(buf), "J%d zeros are true roots", order);
            check(all_roots, buf);
            std::snprintf(buf, sizeof(buf), "J%d zeros ascend", order);
            check(ascending, buf);

            // Against the known first zeros of the core table.
            std::snprintf(buf, sizeof(buf), "J%d first zero matches core", order);
            check(std::fabs(zeros[0] - bassel::core::bessel_zero(order, 1)) < 1e-6, buf, zeros[0]);
        }

        // J0's tenth zero is 30.63, just outside the plotted range, so 9 zeros.
        double zeros[24];
        check(plot_zeros(0, kPlotXMin, kPlotXMax, zeros, 24) == 9, "J0 has 9 zeros in 0..30");
        check(plot_zeros(1, kPlotXMin, kPlotXMax, zeros, 24) == 9, "J1 has 9 zeros in 0..30");

        check(plot_zeros(0, 0.0, 1.0, zeros, 0) == 0, "zero capacity rejected");
        check(plot_zeros(0, 0.0, 1.0, nullptr, 8) == 0, "null output rejected");
        // A range with no zero must report none, not a spurious root at the edge.
        check(plot_zeros(0, 0.0, 2.0, zeros, 24) == 0, "no zero below the first root");
    }

    std::printf("caption\n");
    {
        const char *caption = bessel_tab_caption();
        check(caption != nullptr && std::strlen(caption) > 40, "caption is present");
    }

    std::printf("\n%s (%d failures)\n", g_fails == 0 ? "ALL PASS" : "FAILURES", g_fails);
    return g_fails == 0 ? 0 : 1;
}
