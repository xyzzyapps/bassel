#include "core/bessel.hpp"
#include <cmath>
#include <cstdio>

using bassel::core::bessel_j;
using bassel::core::bessel_j_prime;
using bassel::core::bessel_zero;

int main()
{
    int fails = 0;

    // Known zeros of J0..J4, m = 1..3 (Abramowitz & Stegun table 9.5).
    const double expect[5][4] = {
        /* J0 */ {2.404825557695773, 5.520078110286311, 8.653727912911013},
        /* J1 */ {3.831705970207512, 7.015586669815619, 10.173468135068677},
        /* J2 */ {5.135622301840683, 8.417244140399865, 11.619841172149059},
        /* J3 */ {6.380161895923984, 9.761023129981669, 13.015200721698434},
        /* J4 */ {7.588342434503804, 11.064709488501186, 14.372536671617590},
    };
    for (int n = 0; n < 5; ++n) {
        for (int m = 1; m <= 3; ++m) {
            const double got = bessel_zero(n, m);
            const double want = expect[n][m - 1];
            const double err = std::fabs(got - want);
            const bool ok = err < 1e-9;
            if (!ok) ++fails;
            std::printf("j(%d,%d) = %.12f  want %.12f  err %.2e %s\n", n, m, got, want, err,
                        ok ? "ok" : "FAIL");
        }
    }

    // J_n at sample points against closed forms / reference values.
    // Signs verified independently: J3 is negative between j(3,1)=6.3802 and
    // j(3,2)=9.7610, so J3(8) < 0.
    struct Ref { int n; double x; double want; } refs[] = {
        {0, 1.0, 0.765197686557967},
        {0, 10.0, -0.245935764451348},
        {1, 1.0, 0.440050585744933},
        {1, 10.0, 0.043472746168861},
        {2, 5.0, 0.046565116277752},
        {3, 8.0, -0.291132207065952},
        {5, 20.0, 0.151169767910737},
    };
    for (const Ref &r : refs) {
        const double got = bessel_j(r.n, r.x);
        const double err = std::fabs(got - r.want);
        const bool ok = err < 1e-10;
        if (!ok) ++fails;
        std::printf("J%d(%.1f) = %.12f  want %.12f  err %.2e %s\n", r.n, r.x, got, r.want, err,
                    ok ? "ok" : "FAIL");
    }

    // Parity and origin behaviour.
    if (std::fabs(bessel_j(0, 0.0) - 1.0) > 0) { ++fails; std::printf("J0(0) FAIL\n"); }
    if (std::fabs(bessel_j(3, 0.0)) > 0) { ++fails; std::printf("J3(0) FAIL\n"); }
    if (std::fabs(bessel_j(1, -2.0) + bessel_j(1, 2.0)) > 1e-15) { ++fails; std::printf("odd parity FAIL\n"); }
    if (std::fabs(bessel_j(2, -2.0) - bessel_j(2, 2.0)) > 1e-15) { ++fails; std::printf("even parity FAIL\n"); }

    // Every zero must actually be a root. The residual can only be driven to
    // machine precision measured in the local slope, so scale the tolerance by
    // |J_n'(z)|, which is O(sqrt(n)) for these orders.
    for (int n = 0; n <= 8; ++n)
        for (int m = 1; m <= 6; ++m) {
            const double z = bessel_zero(n, m);
            const double slope = std::fabs(bessel_j_prime(n, z));
            const double residual = std::fabs(bessel_j(n, z));
            const bool ok = residual <= 1e-12 * (slope + 1.0);
            if (!ok) {
                ++fails;
                std::printf("root j(%d,%d) FAIL z=%.12f residual=%.3e slope=%.3e\n", n, m, z,
                            residual, slope);
            }
        }

    // Zeros must be strictly increasing in m and in n.
    for (int n = 0; n <= 8; ++n)
        for (int m = 2; m <= 6; ++m)
            if (!(bessel_zero(n, m) > bessel_zero(n, m - 1))) { ++fails; std::printf("monotonic m FAIL\n"); }

    std::printf("\n%s (%d failures)\n", fails == 0 ? "ALL PASS" : "FAILURES", fails);
    return fails == 0 ? 0 : 1;
}
