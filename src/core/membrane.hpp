#pragma once

namespace bassel::core {

struct Mode {
    int n;
    int m;
    double ratio;
    double bessel_zero;
};

// The table holds the lowest kModeCount modes. Candidates are generated on this
// wider (n, m) grid because the lowest 24 are not a rectangle in (n, m): the set
// reaches (6,1) and (1,5) while excluding e.g. (5,4).
inline constexpr int kMaxN = 6;
inline constexpr int kMaxM = 5;
inline constexpr int kModeCount = 24;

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
