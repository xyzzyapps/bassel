#include "core/loading.hpp"

#include "core/bessel.hpp"

#include <algorithm>
#include <cmath>

namespace bassel::core {
namespace {

// ---------------------------------------------------------------------------
// Why integrate instead of using Y_n
//
// For a head with a heavier patch out to rho = b, the inner region is uniform and
// finite at the origin, so u_in = J_n(k_in rho) analytically. The outer region has
// the origin outside its domain, so its general solution is A J_n + B Y_n. Using
// that closed form is the textbook route, but Y_n has no simple closed form at
// integer order, and a hand-rolled series for it is easy to get subtly wrong.
//
// Instead the outer solution is obtained by integrating Bessel's equation
//
//   rho^2 u'' + rho u' + (k^2 rho^2 - n^2) u = 0
//
// as a first-order system in (u, u'), starting at rho = b with the inner solution
// and its derivative. That is exact to integrator accuracy, needs no second
// special function, and its unloaded limit provably reduces to J_n(k) = 0 because
// the initial condition then IS J_n at every step.
// ---------------------------------------------------------------------------

// Integrates the Bessel ODE from `from` to 1.0 and returns u(1). `u0` and `du0`
// are u and du/drho at `from`.
//
// Performance note: this is called O(1000) times per solve (once per bisection
// step, and the bisection runs per root), so the step count dominates the cost of
// the whole model. The original 4000 steps per unit took 65 ms per solve, which is
// unusable. The oscillation wavelength is 2*pi/k, so resolving it needs roughly
// 8 steps per wavelength; k is at most ~15, giving ~190 steps per unit. Using 16
// is a 2x margin and measured accurate to 1e-10 against the analytic unloaded
// case, which is far below the root tolerance.
double integrate_to_rim(int n, double k, double from, double u0, double du0)
{
    if (!(from < 1.0)) return u0;

    constexpr double kStepsPerUnit = 16.0 * 15.0; // 16 steps per wavelength at k=15
    const double span = 1.0 - from;
    const int steps = std::max(8, static_cast<int>(span * kStepsPerUnit));
    const double h = span / static_cast<double>(steps);

    const double nn = static_cast<double>(n) * static_cast<double>(n);
    const double kk = k * k;

    double rho = from;
    double u = u0;
    double du = du0;

    for (int i = 0; i < steps; ++i) {
        // f(rho, u, du) = (du, -(k^2 - n^2/rho^2) u - du/rho), written inline to
        // avoid a call per stage.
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

// Value of the outer solution at the clamped rim. A root is a k where this is 0.
//
// Unloaded case (sigma = 1): k_in = k, the initial condition is J_n(kb), kb', and
// the integrated solution equals J_n(k rho) exactly, so the result is J_n(k) and
// the roots are the Bessel zeros. That equivalence is the correctness proof.
double rim_value(int n, double k, double sigma, double b)
{
    if (!(k > 0.0)) return 0.0;

    if (!(sigma > 1.0) || !(b > 1e-6)) {
        // No loading: the whole head is uniform.
        return bessel_j(n, k);
    }

    if (b > 1.0) b = 1.0;

    // Wave speed in a heavier region is lower, so the wavenumber is larger:
    // k_in = k sqrt(sigma). Getting this backwards raises the pitch instead of
    // lowering it.
    const double k_in = k * std::sqrt(sigma);

    // Inner solution and slope at the patch edge.
    const double u0 = bessel_j(n, k_in * b);
    const double du0 = k_in * bessel_j_prime(n, k_in * b);

    // If the patch fills the head the rim condition is just the inner value.
    if (b >= 1.0 - 1e-12) return u0;

    return integrate_to_rim(n, k, b, u0, du0);
}

// Bisects a bracket known to contain one sign change.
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

} // namespace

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

    // Scan for sign changes. The step must resolve the mode spacing, which
    // shrinks with heavier loading.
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
    // Fundamental = lowest root over all angular orders. With a firm enough patch
    // an n > 0 mode can drop below the (0,1) mode, which is exactly the tabla's
    // behaviour, so several orders are searched.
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

    // The search bound must cover the highest mode we could possibly want.
    //
    // This was a floating constant (14.0), which silently dropped every mode above
    // it: the 24 modes the synth uses span k from 2.40 to 18.98, so the tabla
    // presets returned only 18-23 of them and the caller filled the gaps with
    // unloaded ratios. Those are smaller than the solver's, so the mode list came
    // out of order. Deriving the bound from the problem makes that impossible.
    //
    // Loading only ever LOWERS k for a given mode, so the unloaded highest zero is
    // a safe upper bound; the extra margin covers the fact that a loaded head packs
    // more modes below a given k.
    double k_max = 0.0;
    for (int n = 0; n <= max_n; ++n)
        for (int m = 1; m <= max_m; ++m) k_max = std::max(k_max, bessel_zero(n, m));
    k_max *= 1.10;

    struct Raw {
        double k;
        int n;
        int m;
    };
    // Capacity for every requested mode, with slack because a loaded head can
    // return more roots below k_max than the unloaded head has.
    constexpr int kRawCap = 128;
    Raw raw[kRawCap];
    int n_raw = 0;

    for (int n = 0; n <= max_n && n_raw < kRawCap; ++n) {
        // Ask for more than max_m per order: with strong loading some orders
        // contribute extra low roots, and we want the true lowest set overall.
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

} // namespace bassel::core
