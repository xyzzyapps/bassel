// Bessel functions of the first kind and the zeros that define circular
// membrane modes. Pure functions, no state outside a private cache.
#pragma once

namespace bassel::core {

// J_n(x) for integer order n >= 0 and any real x.
// Accurate to near double precision; uses the power series for |x| <= 32 and a
// Hankel asymptotic expansion beyond that.
double bessel_j(int n, double x);

// J_n'(x).
double bessel_j_prime(int n, double x);

// The m-th positive zero of J_n, i.e. j_{n,m} with m >= 1.
// These are the radial eigenvalues of a drum head clamped at the rim:
// the (n,m) mode's frequency is c * j_{n,m} / radius.
double bessel_zero(int n, int m);

// Largest n and m the cache precomputes.
inline constexpr int kBesselMaxOrder = 12;
inline constexpr int kBesselMaxZero = 12;

} // namespace bassel::core