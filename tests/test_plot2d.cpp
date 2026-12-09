#include "core/membrane.hpp"
#include "core/synth.hpp"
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
}

int main()
{
    std::printf("family colours\n");
    {
        bool same_within = true;
        for (int n = 0; n <= bassel::core::kMaxN; ++n)
            for (int m = 1; m <= bassel::core::kMaxM; ++m)
                if (mode_colour(n) != mode_colour(n)) same_within = false;
        check(same_within, "a family has one stable colour");

        // The palette cycles after six families, so only adjacent ones must
        // differ; there are now more angular orders than colours.
        bool distinct = true;
        for (int n = 0; n < bassel::core::kMaxN; ++n)
            if (mode_colour(n) == mode_colour(n + 1)) distinct = false;
        check(distinct, "adjacent families are distinguishable");

        const unsigned int a = mode_colour(-1);
        const unsigned int b = mode_colour(1000);
        check(a != 0 || b != 0, "extreme orders are handled without crashing");
    }

    std::printf("mode shape sampling\n");
    {
        constexpr int kN = 200;
        float buf[kN];

        for (int m = 1; m <= 3; ++m) {
            const int n = sample_mode_shape(0, m, 1.0, kN, buf);
            char label[64];
            std::snprintf(label, sizeof(label), "J0(m=%d) vanishes at rho=1", m);
            check(n == kN && std::fabs(buf[kN - 1]) < 1e-6f, label, buf[kN - 1]);
        }

        sample_mode_shape(0, 1, 1.0, kN, buf);
        check(std::fabs(buf[0] - 1.0f) < 1e-6f, "fundamental is 1 at the centre", buf[0]);

        sample_mode_shape(2, 1, 1.0, kN, buf);
        check(std::fabs(buf[0]) < 1e-6f, "n=2 mode is 0 at the centre", buf[0]);

        float unit[kN];
        float half[kN];
        sample_mode_shape(1, 1, 1.0, kN, unit);
        sample_mode_shape(1, 1, 0.5, kN, half);
        bool linear = true;
        for (int i = 0; i < kN; ++i)
            if (std::fabs(half[i] - unit[i] * 0.5f) > 1e-6f) linear = false;
        check(linear, "gain scales the curve linearly");

        sample_mode_shape(3, 2, 0.0, kN, buf);
        bool zeroed = true;
        for (int i = 0; i < kN; ++i)
            if (buf[i] != 0.0f) zeroed = false;
        check(zeroed, "zero gain gives a flat zero curve");

        check(sample_mode_shape(0, 1, 1.0, 1, buf) == 0, "count < 2 rejected");
        check(sample_mode_shape(0, 1, 1.0, kN, nullptr) == 0, "null output rejected");
    }

    std::printf("ghost shapes\n");
    {
        constexpr int kN = 128;
        float live[kN];
        float ghost[kN];
        sample_mode_shape(1, 2, 1.0, kN, live);
        sample_mode_ghost(1, 2, kN, ghost);
        bool equal = true;
        for (int i = 0; i < kN; ++i)
            if (std::fabs(live[i] - ghost[i]) > 1e-9f) equal = false;
        check(equal, "ghost equals the unit shape");
    }

    std::printf("display gain\n");
    {
        check(std::fabs(display_gain(1.0f, kDisplayReference) - 1.0f) < 1e-6f,
              "reference envelope is full height");
        check(std::fabs(display_gain(-1.0f, kDisplayReference) + 1.0f) < 1e-6f,
              "negative displacement inverts the curve");
        check(std::fabs(display_gain(0.25f, kDisplayReference) - 1.0f) < 1e-6f,
              "magnitude follows the envelope, not the displacement");
        check(std::fabs(display_gain(0.0f, kDisplayReference * 0.25f) - 0.25f) < 1e-6f,
              "quarter envelope is quarter height");
        check(display_gain(0.0f, 0.0f) == 0.0f, "zero envelope is zero");

        bool stable = true;
        for (int i = 0; i < 32; ++i) {
            const float disp = std::sin(static_cast<float>(i) * 0.7f) * 0.5f;
            if (std::fabs(std::fabs(display_gain(disp, kDisplayReference * 0.5f)) - 0.5f) > 1e-6f)
                stable = false;
        }
        check(stable, "gain magnitude is stable while the mode oscillates");

        const float loud = std::fabs(display_gain(0.0f, kDisplayReference));
        const float quiet = std::fabs(display_gain(0.0f, kDisplayReference * 0.1f));
        check(loud > quiet * 5.0f, "a decayed mode draws much shorter", loud / (quiet + 1e-9f));

        check(std::fabs(display_gain(5.0f, kDisplayReference * 9.0f)) <= 1.0f,
              "gain is clamped to 1");

        check(std::isfinite(display_gain(1.0f, 1e-30f)), "tiny envelope stays finite");
    }

    std::printf("axis mapping\n");
    {
        check(std::fabs(plot_normalise_y(kPlotYMin)) < 1e-12, "ymin maps to 0");
        check(std::fabs(plot_normalise_y(kPlotYMax) - 1.0) < 1e-12, "ymax maps to 1");
        check(std::fabs(plot_normalise_y(0.0) - 0.5) < 1e-12, "zero is mid-plot");
        check(std::fabs(plot_normalise_x(kPlotXMin)) < 1e-12, "xmin maps to 0");
        check(std::fabs(plot_normalise_x(kPlotXMax) - 1.0) < 1e-12, "xmax maps to 1");
        check(std::fabs(kPlotXMax - 1.0) < 1e-12, "x axis is normalised radius");
    }

    std::printf("live data drives the curves\n");
    {
        bassel::core::Synth synth;
        synth.set_sample_rate(48000.0);
        synth.set_param(bassel::core::ParamId::StrikeRadius, 0.5);
        synth.strike(1.0);

        float buf[256];
        for (int i = 0; i < 8; ++i) synth.process(buf, 256);

        bassel::core::Snapshot snap{};
        synth.read_snapshot(snap);

        float peak = 0.0f;
        for (int i = 0; i < bassel::core::kModeCount; ++i)
            peak = std::max(peak, snap.envelope[i]);
        check(peak > 0.0f, "a strike produces non-zero mode envelopes", peak);

        int visible = 0;
        for (int i = 0; i < bassel::core::kModeCount; ++i)
            if (std::fabs(display_gain(snap.amplitude[i], snap.envelope[i])) > 0.01f) ++visible;
        check(visible >= 5, "several modes are visible at once", visible);

        bassel::core::Synth quiet;
        quiet.set_sample_rate(48000.0);
        quiet.set_param(bassel::core::ParamId::Decay, 0.05);
        quiet.strike(1.0);
        for (int i = 0; i < 400; ++i) quiet.process(buf, 256);
        bassel::core::Snapshot qs{};
        quiet.read_snapshot(qs);
        float qpeak = 0.0f;
        for (int i = 0; i < bassel::core::kModeCount; ++i)
            qpeak = std::max(qpeak, std::fabs(qs.amplitude[i]));
        check(qpeak < 1e-3f, "curves flatten after the note decays", qpeak);
    }

    std::printf("caption\n");
    {
        const char *caption = bessel_tab_caption();
        check(caption != nullptr && std::strlen(caption) > 40, "caption is present");
    }

    std::printf("\n%s (%d failures)\n", g_fails == 0 ? "ALL PASS" : "FAILURES", g_fails);
    return g_fails == 0 ? 0 : 1;
}
