#include "core/bessel.hpp"

#include <atomic>
#include <cmath>
#include <mutex>

namespace bassel::core {
namespace {

constexpr double kPi = 3.14159265358979323846;

double series_j(int n, double ax)
{
    const double half = 0.5 * ax;
    double term = 1.0;
    for (int k = 1; k <= n; ++k) term *= half / static_cast<double>(k);
    double sum = term;
    const double hh = half * half;
    for (int k = 1; k < 400; ++k) {
        term *= -hh / (static_cast<double>(k) * static_cast<double>(n + k));
        sum += term;
        if (std::fabs(term) < 1e-18 * std::fabs(sum)) break;
    }
    return sum;
}

double asymptotic_j(int n, double ax)
{
    const double mu = 4.0 * static_cast<double>(n) * static_cast<double>(n);
    const double chi = ax - 0.5 * static_cast<double>(n) * kPi - 0.25 * kPi;

    double a = 1.0;
    double p = 1.0;
    double q = 0.0;
    double sign = 1.0;
    double prev = 1.0;
    for (int k = 1; k < 40; ++k) {
        const double odd = 2.0 * static_cast<double>(k) - 1.0;
        a *= (mu - odd * odd) / (8.0 * static_cast<double>(k));
        const double term = a / std::pow(ax, static_cast<double>(k));
        if (std::fabs(term) > std::fabs(prev)) break;
        prev = term;
        if (k & 1) {
            q += sign * term;
            sign = -sign;
        } else {
            p += sign * term;
        }
        if (std::fabs(term) < 1e-17) break;
    }

    const double amp = std::sqrt(2.0 / (kPi * ax));
    return amp * (std::cos(chi) * p - std::sin(chi) * q);
}

void seed_j0_j1(double ax, double &j0, double &j1)
{
    if (ax < 12.0) {
        j0 = series_j(0, ax);
        j1 = series_j(1, ax);
    } else {
        j0 = asymptotic_j(0, ax);
        j1 = asymptotic_j(1, ax);
    }
}

double eval_j(int n, double ax)
{
    if (n == 0) return ax < 12.0 ? series_j(0, ax) : asymptotic_j(0, ax);
    if (n == 1) return ax < 12.0 ? series_j(1, ax) : asymptotic_j(1, ax);

    if (ax < static_cast<double>(n)) return series_j(n, ax);

    double j0, j1;
    seed_j0_j1(ax, j0, j1);
    double jm = j0;
    double jc = j1;
    for (int k = 1; k < n; ++k) {
        const double jn = (2.0 * static_cast<double>(k) / ax) * jc - jm;
        jm = jc;
        jc = jn;
    }
    return jc;
}

bool straddles(double a, double b)
{
    if (a == 0.0 || b == 0.0) return true;
    return std::signbit(a) != std::signbit(b);
}

double mcmahon(int n, int m)
{
    const double mu = 4.0 * static_cast<double>(n) * static_cast<double>(n);
    const double beta = (static_cast<double>(m) + 0.5 * static_cast<double>(n) - 0.25) * kPi;
    const double b8 = 8.0 * beta;
    const double term1 = (mu - 1.0) / b8;
    const double term2 = 4.0 * (mu - 1.0) * (7.0 * mu - 31.0) / (3.0 * b8 * b8 * b8);
    return beta - term1 - term2;
}

double bisect(int n, double lo, double hi, double flo)
{
    for (int iter = 0; iter < 300; ++iter) {
        const double mid = 0.5 * (lo + hi);
        if (!(mid > lo && mid < hi)) break;
        const double fm = bessel_j(n, mid);
        if (fm == 0.0) return mid;
        if (straddles(flo, fm)) {
            hi = mid;
        } else {
            lo = mid;
            flo = fm;
        }
        if (hi - lo <= 2.0 * std::fabs(mid) * 2.3e-16) break;
    }
    return 0.5 * (lo + hi);
}

void collect_zeros(int n, int count, double *out)
{
    double x = mcmahon(n, 1) - 1.5;
    if (x < 1e-6) x = 1e-6;

    constexpr double step = 0.02;
    double fx = bessel_j(n, x);
    int found = 0;

    while (found < count) {
        const double next = x + step;
        const double fnext = bessel_j(n, next);
        if (straddles(fx, fnext)) {
            out[found++] = bisect(n, x, next, fx);
        }
        x = next;
        fx = fnext;
    }
}

struct ZeroCache {
    double table[kBesselMaxOrder + 1][kBesselMaxZero + 1];
    std::atomic<bool> ready{false};
    std::mutex mutex;
};

ZeroCache &cache()
{
    static ZeroCache c;
    return c;
}

void build_cache(ZeroCache &c)
{
    for (int n = 0; n <= kBesselMaxOrder; ++n)
        collect_zeros(n, kBesselMaxZero, &c.table[n][1]);
    c.ready.store(true, std::memory_order_release);
}

}

double bessel_j(int n, double x)
{
    if (n < 0) {
        const int an = -n;
        const double v = bessel_j(an, x);
        return (an & 1) ? -v : v;
    }
    if (x == 0.0) return (n == 0) ? 1.0 : 0.0;

    const double ax = std::fabs(x);
    double v = eval_j(n, ax);
    if (x < 0.0 && (n & 1)) v = -v;
    return v;
}

double bessel_j_prime(int n, double x)
{
    if (n == 0) return -bessel_j(1, x);
    return 0.5 * (bessel_j(n - 1, x) - bessel_j(n + 1, x));
}

double bessel_zero(int n, int m)
{
    if (m < 1) return 0.0;
    if (n < 0) n = -n;

    ZeroCache &c = cache();
    if (!c.ready.load(std::memory_order_acquire)) {
        std::lock_guard<std::mutex> lock(c.mutex);
        if (!c.ready.load(std::memory_order_relaxed)) build_cache(c);
    }

    if (n <= kBesselMaxOrder && m <= kBesselMaxZero) return c.table[n][m];

    double tmp[kBesselMaxZero * 4];
    const int want = (m < kBesselMaxZero * 4) ? m : kBesselMaxZero * 4;
    collect_zeros(n, want, tmp);
    return tmp[want - 1];
}

}
