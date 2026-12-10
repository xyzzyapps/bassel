#include "core/loading.hpp"

#include "core/bessel.hpp"
#include "core/membrane.hpp"

#include <algorithm>
#include <cmath>

namespace bassel::core {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kTwoPi = 6.283185307179586476925;

double integrate_bessel(int n, double k, double from, double to, double u0, double du0)
{
    if (!(from < to)) return u0;

    constexpr double kStepsPerUnit = 16.0 * 15.0;
    const double span = to - from;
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

    return integrate_bessel(n, k, b, 1.0, u0, du0);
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
            // One sign change can hide an even number of roots inside the step.
            // Peel roots off the bracket until its ends agree in sign again.
            double lo = k_prev;
            double hi = k;
            for (int guard = 0; guard < 8 && found < count; ++guard) {
                const double root = bisect_root(n, lo, hi, sigma, b);
                if (root > 1e-5 && std::isfinite(root) &&
                    (found == 0 || root - out[found - 1].k > 1e-6)) {
                    out[found].n = n;
                    out[found].m = found + 1;
                    out[found].k = root;
                    out[found].ratio = root;
                    ++found;
                }
                lo = root + 1e-7;
                if (!(lo < hi)) break;
                const double flo = rim_value(n, lo, sigma, b);
                if ((flo < 0.0) == (f < 0.0)) break;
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

double loaded_radial_shape(const Loading &loading, int n, int m, double rho)
{
    if (n < 0) n = -n;
    if (m < 1 || m > 24) return 0.0;
    if (rho < 0.0) rho = 0.0;
    if (rho > 1.0) rho = 1.0;

    const double sigma = loading.density_ratio > 1.0 ? loading.density_ratio : 1.0;
    double b = loading.load_radius;
    if (b < 0.0) b = 0.0;
    if (b > 1.0) b = 1.0;
    const bool unloaded = !(sigma > 1.0) || !(b > 1e-6);

    // Loading only lowers a mode's k, so the unloaded zero is a safe bound.
    const double k_max = bessel_zero(n, m) * 1.10;
    LoadedMode found[24];
    const int count = solve_loaded_modes(n, loading, m, k_max, found);
    if (count < m) return 0.0;
    const double k = found[m - 1].k;
    const double k_in = k * std::sqrt(sigma);

    const auto value = [&](double x) {
        if (x < 0.0) x = 0.0;
        if (unloaded || x <= b) return bessel_j(n, (unloaded ? k : k_in) * x);
        return integrate_bessel(n, k, b, x, bessel_j(n, k_in * b),
                                k_in * bessel_j_prime(n, k_in * b));
    };

    // Normalise to peak 1, on the same grid membrane.cpp uses, so the unloaded
    // limit matches radial_shape exactly.
    double peak = 0.0;
    for (int i = 0; i <= 200; ++i) {
        const double x = static_cast<double>(i) / 200.0;
        peak = std::max(peak, std::fabs(value(x)));
    }
    if (!(peak > 0.0)) return 0.0;
    return value(rho) / peak;
}

double LoadedShapes::at(int mode, double rho) const
{
    if (mode < 0 || mode >= count) return 0.0;
    if (rho < 0.0) rho = 0.0;
    if (rho > 1.0) rho = 1.0;

    const double sigma = loading.density_ratio > 1.0 ? loading.density_ratio : 1.0;
    double b = loading.load_radius;
    if (b < 0.0) b = 0.0;
    if (b > 1.0) b = 1.0;
    const bool unloaded = !(sigma > 1.0) || !(b > 1e-6);

    const int n = this->n[mode];
    const double k = this->k[mode];
    const double k_in = k * std::sqrt(sigma);

    double v = 0.0;
    if (unloaded || rho <= b) {
        v = bessel_j(n, (unloaded ? k : k_in) * rho);
    } else {
        v = integrate_bessel(n, k, b, rho, bessel_j(n, k_in * b),
                             k_in * bessel_j_prime(n, k_in * b));
    }
    return norm[mode] > 0.0 ? v / norm[mode] : 0.0;
}

bool build_loaded_shapes(const Loading &loading, int max_n, int max_m, LoadedShapes &out)
{
    out = LoadedShapes{};
    out.loading = loading;
    if (max_n < 0 || max_m < 1) return false;

    constexpr int kCap = 128;
    double ratios[kCap];
    double ks[kCap];
    int ids_n[kCap];
    int ids_m[kCap];
    int count = 0;
    loaded_partial_ratios(loading, max_n, max_m, ratios, &count, ids_n, ids_m, ks);
    if (count < kMaxLoadedShapes) return false;

    const double sigma = loading.density_ratio > 1.0 ? loading.density_ratio : 1.0;
    double b = loading.load_radius;
    if (b < 0.0) b = 0.0;
    if (b > 1.0) b = 1.0;
    const bool unloaded = !(sigma > 1.0) || !(b > 1e-6);

    for (int i = 0; i < kMaxLoadedShapes; ++i) {
        out.n[i] = ids_n[i];
        out.m[i] = ids_m[i];
        out.k[i] = ks[i];

        const int n = ids_n[i];
        const double k_in = ks[i] * std::sqrt(sigma);
        double peak = 0.0;
        for (int q = 0; q <= 200; ++q) {
            const double x = static_cast<double>(q) / 200.0;
            const double v = (unloaded || x <= b)
                                 ? bessel_j(n, (unloaded ? ks[i] : k_in) * x)
                                 : integrate_bessel(n, ks[i], b, x, bessel_j(n, k_in * b),
                                                    k_in * bessel_j_prime(n, k_in * b));
            peak = std::max(peak, std::fabs(v));
        }
        out.norm[i] = peak;
    }
    out.count = kMaxLoadedShapes;
    return true;
}

int eccentric_partial_ratios(const Loading &loading, double *out, int count)
{
    if (!out || count < 1) return 0;

    // Basis generated directly from Bessel zeros: a wider set than the mode
    // table, because truncation is the accuracy limit of the projection. No
    // normalisation is needed: generalized eigenvalues are invariant under a
    // diagonal rescaling of the basis.
    constexpr int kBn = 7;
    constexpr int kBm = 5;
    constexpr int nb = kBn * kBm;
    int bn[nb];
    double bj[nb];
    for (int i = 0; i < nb; ++i) {
        bn[i] = i / kBm;
        bj[i] = bessel_zero(bn[i], i % kBm + 1);
    }

    const double sigma = loading.density_ratio > 1.0 ? loading.density_ratio : 1.0;
    double b = loading.load_radius;
    if (b < 0.0) b = 0.0;
    if (b > 1.0) b = 1.0;
    double d = loading.load_offset;
    if (d < 0.0) d = 0.0;
    if (d > 1.0) d = 1.0;

    double N[nb];
    double K[nb];
    for (int i = 0; i < nb; ++i) {
        const int n = bn[i];
        const double j = bj[i];
        constexpr int kRadialSteps = 400;
        double r2 = 0.0;
        for (int q = 0; q <= kRadialSteps; ++q) {
            const double rho = static_cast<double>(q) / kRadialSteps;
            const double f = bessel_j(n, j * rho);
            r2 += f * f * rho;
        }
        r2 /= kRadialSteps;
        const double ang = (n == 0) ? kTwoPi : kPi;
        N[i] = ang * r2;
        K[i] = j * j * N[i];
    }

    double P[nb][nb] = {};
    constexpr int kGrid = 48;
    for (int a = 0; a < kGrid; ++a) {
        const double rp = b * (static_cast<double>(a) + 0.5) / kGrid;
        const double area = rp * (b / kGrid) * (kTwoPi / kGrid);
        for (int t = 0; t < kGrid; ++t) {
            const double th = kTwoPi * (static_cast<double>(t) + 0.5) / kGrid;
            const double px = d + rp * std::cos(th);
            const double py = rp * std::sin(th);
            const double rr = std::sqrt(px * px + py * py);
            if (rr > 1.0) continue;
            const double phi = std::atan2(py, px);
            double v[nb];
            for (int i = 0; i < nb; ++i)
                v[i] = bessel_j(bn[i], bj[i] * rr) * std::cos(bn[i] * phi);
            for (int i = 0; i < nb; ++i)
                for (int j = 0; j <= i; ++j) P[i][j] += v[i] * v[j] * area;
        }
    }
    for (int i = 0; i < nb; ++i)
        for (int j = 0; j < i; ++j) P[j][i] = P[i][j];

    double M[nb][nb];
    for (int i = 0; i < nb; ++i)
        for (int j = 0; j < nb; ++j)
            M[i][j] = (i == j ? N[i] : 0.0) + (sigma - 1.0) * P[i][j];

    double L[nb][nb] = {};
    bool ok = true;
    for (int i = 0; i < nb && ok; ++i) {
        for (int j = 0; j <= i; ++j) {
            double sum = M[i][j];
            for (int p = 0; p < j; ++p) sum -= L[i][p] * L[j][p];
            if (i == j) {
                if (!(sum > 0.0)) {
                    ok = false;
                    break;
                }
                L[i][i] = std::sqrt(sum);
            } else {
                L[i][j] = sum / L[j][j];
            }
        }
    }
    if (!ok) return 0;

    double Linv[nb][nb] = {};
    for (int col = 0; col < nb; ++col)
        for (int i = 0; i < nb; ++i) {
            double sum = (i == col) ? 1.0 : 0.0;
            for (int j = 0; j < i; ++j) sum -= L[i][j] * Linv[j][col];
            Linv[i][col] = sum / L[i][i];
        }

    double A[nb][nb];
    for (int i = 0; i < nb; ++i)
        for (int j = 0; j < nb; ++j) {
            double sum = 0.0;
            for (int p = 0; p < nb; ++p) sum += Linv[i][p] * K[p] * Linv[j][p];
            A[i][j] = sum;
        }

    for (int sweep = 0; sweep < 40; ++sweep) {
        double off = 0.0;
        for (int i = 0; i < nb; ++i)
            for (int j = i + 1; j < nb; ++j) off += A[i][j] * A[i][j];
        if (off < 1e-26) break;
        for (int p = 0; p < nb; ++p)
            for (int q = p + 1; q < nb; ++q) {
                if (std::fabs(A[p][q]) < 1e-18) continue;
                const double theta = (A[q][q] - A[p][p]) / (2.0 * A[p][q]);
                const double t = (theta >= 0.0 ? 1.0 : -1.0) /
                                 (std::fabs(theta) + std::sqrt(theta * theta + 1.0));
                const double c = 1.0 / std::sqrt(t * t + 1.0);
                const double s = t * c;
                for (int r = 0; r < nb; ++r) {
                    const double arp = A[r][p];
                    const double arq = A[r][q];
                    A[r][p] = c * arp - s * arq;
                    A[r][q] = s * arp + c * arq;
                }
                for (int r = 0; r < nb; ++r) {
                    const double apr = A[p][r];
                    const double aqr = A[q][r];
                    A[p][r] = c * apr - s * aqr;
                    A[q][r] = s * apr + c * aqr;
                }
            }
    }

    double lam[nb];
    for (int i = 0; i < nb; ++i) lam[i] = A[i][i];
    std::sort(lam, lam + nb);
    if (!(lam[0] > 0.0)) return 0;

    const int written = std::min(count, nb);
    for (int i = 0; i < written; ++i) out[i] = std::sqrt(lam[i] / lam[0]);
    return written;
}

void loaded_partial_ratios(const Loading &loading, int max_n, int max_m, double *out,
                           int *out_count, int *out_n, int *out_m, double *out_k)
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
    for (int i = 0; i < take; ++i) {
        out[i] = raw[i].k / fundamental;
        if (out_n) out_n[i] = raw[i].n;
        if (out_m) out_m[i] = raw[i].m;
        if (out_k) out_k[i] = raw[i].k;
    }
    *out_count = take;
}

}
