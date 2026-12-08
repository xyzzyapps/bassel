#include "core/membrane.hpp"

#include "core/bessel.hpp"

#include <algorithm>
#include <cmath>
#include <mutex>

namespace bassel::core {
namespace {

constexpr double kTwoPi = 6.283185307179586476925;

// Normalising factor: the maximum |J_n(j_nm rho)| over rho in [0,1]. For n = 0
// it is 1 (the first extremum sits at the centre); for n > 0 the largest
// extremum is the first one, which we locate by a short scan. Cached in the
// table build.
double radial_norm(int n, int m)
{
    if (n == 0) return 1.0;
    const double j = bessel_zero(n, m);
    double best = 0.0;
    for (int i = 0; i <= 200; ++i) {
        const double rho = static_cast<double>(i) / 200.0;
        best = std::max(best, std::fabs(bessel_j(n, j * rho)));
    }
    return best > 0.0 ? best : 1.0;
}

struct NormCache {
    double value[kMaxN + 1][kMaxM + 1];
    bool ready = false;
    std::mutex mutex;
};

NormCache &norm_cache()
{
    static NormCache c;
    return c;
}

void build_norms(NormCache &c)
{
    for (int n = 0; n <= kMaxN; ++n)
        for (int m = 1; m <= kMaxM; ++m) c.value[n][m] = radial_norm(n, m);
    c.ready = true;
}

void build_table(ModeTable &t)
{
    int idx = 0;
    const double j01 = bessel_zero(0, 1);
    for (int n = 0; n <= kMaxN; ++n) {
        for (int m = 1; m <= kMaxM; ++m) {
            const double j = bessel_zero(n, m);
            Mode &md = t.modes[idx++];
            md.n = n;
            md.m = m;
            md.bessel_zero = j;
            md.ratio = j / j01;
        }
    }
    std::sort(t.modes, t.modes + kModeCount,
              [](const Mode &a, const Mode &b) { return a.ratio < b.ratio; });
    t.ratio_min = t.modes[0].ratio;
    t.ratio_max = t.modes[kModeCount - 1].ratio;
}

} // namespace

const ModeTable &mode_table()
{
    static ModeTable table;
    static std::once_flag once;
    std::call_once(once, [] { build_table(table); });
    return table;
}

double mode_ratio(int n, int m)
{
    const double j = bessel_zero(n, m);
    return j / bessel_zero(0, 1);
}

double radial_shape(int n, int m, double rho)
{
    NormCache &c = norm_cache();
    {
        std::lock_guard<std::mutex> lock(c.mutex);
        if (!c.ready) build_norms(c);
    }
    if (rho < 0.0) rho = 0.0;
    if (rho > 1.0) rho = 1.0;
    const double j = bessel_zero(n, m);
    const double norm = c.value[n][m];
    return bessel_j(n, j * rho) / norm;
}

double strike_excitation(int n, int m, double rho_s)
{
    if (rho_s < 0.0) rho_s = 0.0;
    if (rho_s > 0.999) rho_s = 0.999;
    const double j = bessel_zero(n, m);
    return bessel_j(n, j * rho_s);
}

double displacement_at(const ModeTable &table, const double *amplitudes, double rho,
                       double phi, double strike_phi)
{
    double sum = 0.0;
    for (int i = 0; i < kModeCount; ++i) {
        const Mode &md = table.modes[i];
        const double a = amplitudes[i];
        if (a == 0.0) continue;
        const double radial = radial_shape(md.n, md.m, rho);
        const double angular = (md.n == 0) ? 1.0 : std::cos(static_cast<double>(md.n) * (phi - strike_phi));
        sum += a * radial * angular;
    }
    return sum;
}

} // namespace bassel::core
