#pragma once

namespace bassel::core {

double bessel_j(int n, double x);

double bessel_j_prime(int n, double x);

double bessel_zero(int n, int m);

inline constexpr int kBesselMaxOrder = 12;
inline constexpr int kBesselMaxZero = 12;

}
