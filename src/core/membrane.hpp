#pragma once

namespace bassel::core {

struct Mode {
    int n;
    int m;
    double ratio;
    double bessel_zero;
};

inline constexpr int kMaxN = 5;
inline constexpr int kMaxM = 4;
inline constexpr int kModeCount = (kMaxN + 1) * kMaxM;

struct ModeTable {
    Mode modes[kModeCount];
    double ratio_min = 1.0;
    double ratio_max = 1.0;
    double norm[kMaxN + 1][kMaxM + 1] = {};
};

const ModeTable &mode_table();

double mode_ratio(int n, int m);

double radial_shape(int n, int m, double rho);

double strike_excitation(int n, int m, double rho_s);

double displacement_at(const ModeTable &table, const double *amplitudes, double rho,
                       double phi, double strike_phi);

}
