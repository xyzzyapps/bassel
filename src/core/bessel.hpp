// Bessel functions of the first kind and the zeros that define circular
// membrane modes.
//
// Note on the second kind: the loaded-membrane model needs a second independent
// solution outside the patch, which is conventionally J_n and Y_n. Y_n has no
// simple closed form at integer order, and a hand-rolled series for it is easy to
// get subtly wrong (it was, twice). So loading.cpp does not use Y at all: it takes
// the inner solution from J_n analytically and integrates the Bessel equation
// outward from the patch edge numerically. That is simpler to verify and its
// unloaded limit provably reproduces the J zeros.
#pragma once

namespace bassel::core {

// J_n(x) for integer order n >= 0 and any real x.
double bessel_j(int n, double x);

// J_n'(x).
double bessel_j_prime(int n, double x);

// The m-th positive zero of J_n, i.e. j_{n,m} with m >= 1.
// These are the radial eigenvalues of a head clamped at the rim with NO loading:
// the (n,m) mode's frequency is c * j_{n,m} / radius.
double bessel_zero(int n, int m);

// Largest n and m the cache precomputes.
inline constexpr int kBesselMaxOrder = 12;
inline constexpr int kBesselMaxZero = 12;

} // namespace bassel::core
