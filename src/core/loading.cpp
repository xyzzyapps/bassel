#include "core/loading.hpp"

#include "core/bessel.hpp"

#include <algorithm>
#include <cmath>

namespace bassel::core {
namespace {

double integrate_to_rim(int n, double k, double from, double u0, double du0)
{
    if (!(from < 1.0)) return u0;

    constexpr double kStepsPerUnit = 16.0 * 15.0;
    const double span = 1.0 - from;
    const int steps = std::max(8, static_cast<int>(span * kStepsPerUnit));
    const double h = span / static_cast<double>(steps);

    const double nn = static_cast<double>(n) * static_cast<double>(n);
    const double kk = k * k;

    double rho = from;
    double u = u0;
    double du = du0;

    for (int i = 0; i < steps; ++i) {
        const double inv = 1.0 / rho;
        const double c = kk - nn * inv * inv;

        const double k1u = du;
        const double k1d = -c * u - du * inv;

        const double rh = rho + 0.5 * h;
        const double uh = u + 0.5 * h * k1u;
        const double dh = du + 0.5 * h * k1d;
        const double invh = 1.0 / rh;
        const double ch = kk - nn * invh * invh;
        const double k2u = dh;
        const double k2d = -ch * uh - dh * invh;

        const double uh2 = u + 0.5 * h * k2u;
        const double dh2 = du + 0.5 * h * k2d;
        const double k3u = dh2;
        const double k3d = -ch * uh2 - dh2 * invh;

        const double re = rho + h;
        const double ue = u + h * k3u;
        const double de = du + h * k3d;
        const double inve = 1.0 / re;
        const double ce = kk - nn * inve * inve;
        const double k4u = de;
        const double k4d = -ce * ue - de * inve;

        u += (h / 6.0) * (k1u + 2.0 * k2u + 2.0 * k3u + k4u);
        du += (h / 6.0) * (k1d + 2.0 * k2d + 2.0 * k3d + k4d);
        rho = re;
    }

    return u;
}

double rim_value(int n, double k, double sigma, double b)
{
    if (!(k > 0.0)) return 0.0;

    if (!(sigma > 1.0) || !(b > 1e-6)) {
        return bessel_j(n, k);
    }

    if (b > 1.0) b = 1.0;

    const double k_in = k * std::sqrt(sigma);

    const double u0 = bessel_j(n, k_in * b);
    const double du0 = k_in * bessel_j_prime(n, k_in * b);

    if (b >= 1.0 - 1e-12) return u0;

    return integrate_to_rim(n, k, b, u0, du0);
}

double bisect_root(int n, double lo, double hi, double sigma, double b)
{
    double flo = rim_value(n, lo, sigma, b);
    for (int iter = 0; iter < 100; ++iter) {
        const double mid = 0.5 * (lo + hi);
        if (!(mid > lo && mid < hi)) break;
        const double fm = rim_value(n, mid, sigma, b);
        if (fm == 0.0) return mid;
        if ((flo < 0.0) != (fm < 0.0)) {
            hi = mid;
        } else {
            lo = mid;
            flo = fm;
        }
        if (hi - lo < 1e-12 * std::fabs(mid)) break;
    }
    return 0.5 * (lo + hi);
}

}

int solve_loaded_modes(int n, const Loading &loading, int count, double k_max, LoadedMode *out)
{
    if (!out || count <= 0) return 0;
    if (n < 0) n = -n;

    const double sigma = loading.density_ratio;
    double b = loading.load_radius;
    if (b > 1.0) b = 1.0;

    const bool unloaded = !(sigma > 1.0) || !(b > 1e-6);

    if (unloaded) {
        int found = 0;
        for (int m = 1; m <= count && found < count; ++m) {
            const double k = bessel_zero(n, m);
            if (k > k_max) break;
            out[found].n = n;
            out[found].m = m;
            out[found].k = k;
            out[found].ratio = k;
            ++found;
        }
        return found;
    }

    constexpr double kStep = 0.01;
    int found = 0;
    double k_prev = 1e-4;
    double f_prev = rim_value(n, k_prev, sigma, b);

    for (double k = k_prev + kStep; k <= k_max && found < count; k += kStep) {
        const double f = rim_value(n, k, sigma, b);
        if (std::isfinite(f_prev) && std::isfinite(f) && ((f_prev < 0.0) != (f < 0.0))) {
            const double root = bisect_root(n, k_prev, k, sigma, b);
            if (root > 1e-5 && std::isfinite(root) &&
                (found == 0 || root - out[found - 1].k > 1e-6)) {
                out[found].n = n;
                out[found].m = found + 1;
                out[found].k = root;
                out[found].ratio = root;
                ++found;
            }
        }
        k_prev = k;
        f_prev = f;
    }

    return found;
}

double loaded_fundamental_ratio(const Loading &loading)
{
    double best = 0.0;
    for (int n = 0; n <= 3; ++n) {
        LoadedMode modes[2];
        if (solve_loaded_modes(n, loading, 1, 8.0, modes) > 0) {
            if (best == 0.0 || modes[0].k < best) best = modes[0].k;
        }
    }
    const double reference = bessel_zero(0, 1);
    if (!(best > 0.0)) return 1.0;
    return best / reference;
}

void loaded_partial_ratios(const Loading &loading, int max_n, int max_m, double *out,
                           int *out_count)
{
    if (out_count) *out_count = 0;
    if (!out || !out_count || max_n < 0 || max_m < 1) return;

    double k_max = 0.0;
    for (int n = 0; n <= max_n; ++n)
        for (int m = 1; m <= max_m; ++m) k_max = std::max(k_max, bessel_zero(n, m));
    k_max *= 1.10;

    struct Raw {
        double k;
        int n;
        int m;
    };
    constexpr int kRawCap = 128;
    Raw raw[kRawCap];
    int n_raw = 0;

    for (int n = 0; n <= max_n && n_raw < kRawCap; ++n) {
        const int want = std::min(kRawCap - n_raw, max_m * 4);
        LoadedMode modes[24];
        const int got = solve_loaded_modes(n, loading, std::min(want, 24), k_max, modes);
        for (int i = 0; i < got && n_raw < kRawCap; ++i) {
            raw[n_raw].k = modes[i].k;
            raw[n_raw].n = n;
            raw[n_raw].m = i + 1;
            ++n_raw;
        }
    }
    if (n_raw == 0) return;

    std::sort(raw, raw + n_raw, [](const Raw &a, const Raw &b) { return a.k < b.k; });

    const double fundamental = raw[0].k;
    const int wanted = (max_n + 1) * max_m;
    const int take = std::min(n_raw, std::min(wanted, 64));
    for (int i = 0; i < take; ++i) out[i] = raw[i].k / fundamental;
    *out_count = take;
}

}
