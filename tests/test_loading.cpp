#include "core/bessel.hpp"
#include "core/loading.hpp"
#include "core/membrane.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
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

double harmonic_error(const double *ratios, int count)
{
    double err = 0.0;
    const int n = std::min(count, 5);
    for (int i = 0; i < n; ++i) {
        const double want = static_cast<double>(i + 1);
        err += std::fabs(ratios[i] - want) / want;
    }
    return n > 0 ? err / static_cast<double>(n) : 1e9;
}
}

int main()
{
    std::printf("unloaded limit\n");
    {
        Loading same;
        same.density_ratio = 1.0;
        same.load_radius = 0.5;
        LoadedMode a[6];
        const int na = solve_loaded_modes(0, same, 6, 20.0, a);
        check(na > 0, "solver returns modes", na);
        check(na > 0 && std::fabs(a[0].k - bessel_zero(0, 1)) < 1e-8,
              "equal-density patch reproduces j(0,1)", a[0].k);

        Loading none;
        bool matches = true;
        int total = 0;
        for (int n = 0; n <= 4; ++n) {
            LoadedMode modes[6];
            const int got = solve_loaded_modes(n, none, 6, 20.0, modes);
            if (got <= 0) matches = false;
            for (int i = 0; i < got; ++i) {
                total++;
                if (std::fabs(modes[i].k - bessel_zero(n, i + 1)) > 1e-8) matches = false;
            }
        }
        check(matches && total >= 20, "zero load reproduces every Bessel zero", total);
    }

    std::printf("loading lowers the pitch\n");
    {
        const double j01 = bessel_zero(0, 1);
        bool all_lower = true;
        for (double sigma : {2.0, 4.0, 8.0, 16.0}) {
            Loading load;
            load.density_ratio = sigma;
            load.load_radius = 0.6;
            LoadedMode modes[4];
            if (solve_loaded_modes(0, load, 4, 20.0, modes) < 1 || !(modes[0].k < j01))
                all_lower = false;
        }
        check(all_lower, "every loading lowers the fundamental");

        double prev = 1e9;
        bool monotone = true;
        for (double sigma : {1.5, 2.0, 4.0, 8.0, 16.0, 32.0}) {
            Loading load;
            load.density_ratio = sigma;
            load.load_radius = 0.55;
            const double r = loaded_fundamental_ratio(load);
            if (!(r < prev)) monotone = false;
            prev = r;
        }
        check(monotone, "heavier loading lowers the fundamental monotonically");

        prev = 1e9;
        monotone = true;
        for (double radius : {0.1, 0.3, 0.5, 0.7, 0.9}) {
            Loading load;
            load.density_ratio = 6.0;
            load.load_radius = radius;
            const double r = loaded_fundamental_ratio(load);
            if (!(r < prev)) monotone = false;
            prev = r;
        }
        check(monotone, "a larger patch lowers the fundamental monotonically");
    }

    std::printf("tabla harmonicity\n");
    {
        double unloaded[16];
        int n_unloaded = 0;
        Loading none;
        loaded_partial_ratios(none, 4, 3, unloaded, &n_unloaded);
        check(n_unloaded >= 5, "unloaded head has partials", n_unloaded);

        double best_ratios[16];
        int best_count = 0;
        double best_error = 1e9;
        double best_sigma = 0.0;
        double best_radius = 0.0;

        for (double sigma : {3.0, 5.0, 8.0, 12.0, 16.0, 24.0, 32.0}) {
            for (double radius : {0.3, 0.4, 0.5, 0.6, 0.7}) {
                Loading load;
                load.density_ratio = sigma;
                load.load_radius = radius;
                double ratios[16];
                int count = 0;
                loaded_partial_ratios(load, 4, 3, ratios, &count);
                if (count < 5) continue;
                const double e = harmonic_error(ratios, count);
                if (e < best_error) {
                    best_error = e;
                    best_count = count;
                    best_sigma = sigma;
                    best_radius = radius;
                    std::copy(ratios, ratios + count, best_ratios);
                }
            }
        }

        const double e_unloaded = harmonic_error(unloaded, n_unloaded);

        char buf[160];
        std::snprintf(buf, sizeof(buf),
                      "best loading is far more harmonic (sigma %.0f, r %.2f: %.3f vs %.3f)",
                      best_sigma, best_radius, best_error, e_unloaded);
        check(best_count >= 5 && best_error < e_unloaded * 0.5, buf, best_error);

        std::printf("    unloaded: ");
        for (int i = 0; i < std::min(n_unloaded, 5); ++i) std::printf("%.3f ", unloaded[i]);
        std::printf("\n    best:     ");
        for (int i = 0; i < std::min(best_count, 5); ++i) std::printf("%.3f ", best_ratios[i]);
        std::printf("\n");

        const double second = best_ratios[1];
        std::snprintf(buf, sizeof(buf), "second partial approaches 2x (%.3f)", second);
        check(second > 1.7 && second < 2.4, buf, second);

        check(std::fabs(best_ratios[0] - 1.0) < 1e-9, "first ratio is 1");
        bool ascending = true;
        for (int i = 1; i < best_count; ++i)
            if (!(best_ratios[i] > best_ratios[i - 1])) ascending = false;
        check(ascending, "ratios ascend");
    }

    std::printf("continuity\n");
    {
        Loading load;
        load.load_radius = 0.5;
        double prev = 0.0;
        bool continuous = true;
        for (double sigma = 1.0; sigma <= 12.0; sigma += 0.25) {
            load.density_ratio = sigma;
            const double r = loaded_fundamental_ratio(load);
            if (!(r > 0.0) || !std::isfinite(r)) continuous = false;
            if (prev > 0.0 && r > prev + 1e-6) continuous = false;
            prev = r;
        }
        check(continuous, "fundamental varies continuously with density");
    }

    std::printf("parameter-space sweep\n");
    {
        std::uint32_t seed = 0x12345678u;
        auto next01 = [&seed] {
            seed = seed * 1664525u + 1013904223u;
            return static_cast<double>(seed >> 8) / static_cast<double>(1u << 24);
        };
        int bad = 0;
        double worst_gap = 1e9;
        for (int trial = 0; trial < 40; ++trial) {
            Loading load;
            load.load_radius = 0.02 + 0.93 * next01();
            load.density_ratio = 1.2 + 58.8 * next01();
            double ratios[64];
            int count = 0;
            loaded_partial_ratios(load, 5, 4, ratios, &count);
            bool ok = count >= 24 && std::fabs(ratios[0] - 1.0) < 1e-12;
            for (int i = 1; ok && i < 24; ++i) {
                const double gap = ratios[i] - ratios[i - 1];
                if (!(std::isfinite(ratios[i]) && gap > 1e-6)) ok = false;
                if (gap < worst_gap) worst_gap = gap;
            }
            if (!ok) {
                ++bad;
                std::printf("    bad point r=%.3f d=%.1f count=%d\n", load.load_radius,
                            load.density_ratio, count);
            }
        }
        char buf[128];
        std::snprintf(buf, sizeof(buf),
                      "40 random loading points are complete and ascending (min gap %.1e)",
                      worst_gap);
        check(bad == 0, buf, worst_gap);
    }

    std::printf("loaded radial shape\n");
    {
        Loading none;
        bool matches = true;
        for (int n = 0; n <= 3 && matches; ++n) {
            for (int m = 1; m <= 3 && matches; ++m) {
                for (int i = 0; i <= 10; ++i) {
                    const double rho = static_cast<double>(i) / 10.0;
                    const double a = loaded_radial_shape(none, n, m, rho);
                    const double b = radial_shape(n, m, rho);
                    if (std::fabs(a - b) > 1e-6) {
                        matches = false;
                        break;
                    }
                }
            }
        }
        check(matches, "unloaded loaded-shape equals the Bessel basis");
    }

    std::printf("loaded shape table\n");
    {
        Loading none;
        LoadedShapes table;
        const bool built = build_loaded_shapes(none, 6, 5, table);
        check(built && table.count == kMaxLoadedShapes, "table builds", table.count);

        bool matches = true;
        for (int i = 0; i < table.count && matches; ++i) {
            for (int q = 0; q <= 10; ++q) {
                const double rho = static_cast<double>(q) / 10.0;
                const double a = table.at(i, rho);
                const double b = radial_shape(table.n[i], table.m[i], rho);
                if (std::fabs(a - b) > 1e-9) {
                    matches = false;
                    break;
                }
            }
        }
        check(matches, "unloaded table shapes equal the Bessel basis");
    }

    std::printf("eccentric loading\n");
    {
        Loading centred;
        centred.load_radius = 0.375;
        centred.density_ratio = 60.0;

        double analytic[32];
        int na = 0;
        loaded_partial_ratios(centred, 6, 5, analytic, &na);

        double galerkin[32];
        const int ng = eccentric_partial_ratios(centred, galerkin, 24);
        check(ng >= 5, "Galerkin solver returns modes", ng);

        double max_err = 0.0;
        for (int i = 0; i < std::min(na, ng) && i < 5; ++i)
            max_err = std::max(max_err, std::fabs(analytic[i] - galerkin[i]) / analytic[i]);
        char buf[128];
        std::snprintf(buf, sizeof(buf),
                      "centred Galerkin matches the analytic solver (%.2f %%)", max_err * 100.0);
        check(max_err < 0.05, buf, max_err);

        Loading offset = centred;
        offset.load_offset = 0.25;
        double moved[32];
        const int nm = eccentric_partial_ratios(offset, moved, 24);
        bool differs = false;
        for (int i = 0; i < std::min(ng, nm); ++i)
            if (std::fabs(moved[i] - galerkin[i]) > 1e-3) differs = true;
        check(nm == ng && differs, "off-centre loading moves the partials");
    }

    std::printf("degenerate input\n");
    {
        LoadedMode modes[4];
        Loading load;
        load.density_ratio = 8.0;
        load.load_radius = 0.5;

        check(solve_loaded_modes(0, load, 0, 20.0, modes) == 0, "zero count");
        check(solve_loaded_modes(0, load, 4, 20.0, nullptr) == 0, "null output");

        load.load_radius = 1.0;
        LoadedMode full[4];
        const int got = solve_loaded_modes(0, load, 4, 20.0, full);
        check(got > 0 && std::isfinite(full[0].k), "full-head patch is finite", full[0].k);

        load.load_radius = 0.5;
        LoadedMode neg[2];
        LoadedMode pos[2];
        const int nn = solve_loaded_modes(-2, load, 2, 20.0, neg);
        const int np = solve_loaded_modes(2, load, 2, 20.0, pos);
        check(nn == np && nn > 0 && std::fabs(neg[0].k - pos[0].k) < 1e-9,
              "negative order matches positive");

        Loading tiny;
        tiny.density_ratio = 32.0;
        tiny.load_radius = 0.01;
        const double r = loaded_fundamental_ratio(tiny);
        check(std::fabs(r - 1.0) < 0.02, "a hair-width patch changes almost nothing", r);
    }

    std::printf("\n%s (%d failures)\n", g_fails == 0 ? "ALL PASS" : "FAILURES", g_fails);
    return g_fails == 0 ? 0 : 1;
}
