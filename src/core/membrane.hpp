// Circular membrane mode geometry. A drum head clamped at the rim has mode
// shapes J_n(j_nm r/R) * cos(n(phi - phi_s)), with j_nm the m-th zero of J_n.
// This file owns the mode table and the separable radial/angular basis used for
// both synthesis and rendering. Pure functions; no audio-thread state.
#pragma once

namespace bassel::core {

// One vibrational mode of the head.
struct Mode {
    int n;             // nodal diameters (angular order)
    int m;             // nodal circles (radial index, 1-based)
    double ratio;      // frequency relative to the (0,1) fundamental
    double bessel_zero; // j_nm
};

// Number of modes the engine and renderer use. n = 0..kMaxN, m = 1..kMaxM.
inline constexpr int kMaxN = 5;
inline constexpr int kMaxM = 4;
inline constexpr int kModeCount = (kMaxN + 1) * kMaxM;

// Modes ordered by ascending frequency ratio. Built once, thread-safe.
struct ModeTable {
    Mode modes[kModeCount];
    double ratio_min = 1.0;
    double ratio_max = 1.0;
    // Peak |J_n(j_nm rho)| over the head, per (n, m). Held here so radial
    // shapes are read without a lock or a lazy cache.
    double norm[kMaxN + 1][kMaxM + 1] = {};
};

const ModeTable &mode_table();

// j_nm / j_01 for the given mode, i.e. its frequency as a multiple of the
// fundamental.
double mode_ratio(int n, int m);

// Radial basis value J_n(j_nm * rho) where rho = r/R in [0,1], normalised so the
// largest |value| over the head is 1. Used by the renderer's precomputed table.
double radial_shape(int n, int m, double rho);

// Modal excitation amplitude for a strike at normalised radius rho_s.
// A strike at the centre excites only the n=0 modes; nearer the rim it excites
// higher angular orders. The azimuth enters only as a rotation of the mode
// pattern, so it is not needed here.
double strike_excitation(int n, int m, double rho_s);

// Head displacement at (rho, phi), given per-mode amplitudes and a strike
// azimuth. Sums every mode; amplitudes are expected in metres-ish display units.
double displacement_at(const ModeTable &table, const double *amplitudes, double rho,
                       double phi, double strike_phi);

} // namespace bassel::core
