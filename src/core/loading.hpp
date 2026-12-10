#pragma once

namespace bassel::core {

struct Loading {
    double density_ratio = 1.0;
    double load_radius = 0.0;
    // Distance of the patch centre from the head centre. Zero is the
    // separable case the analytic solver handles; non-zero needs the Galerkin
    // projection in eccentric_partial_ratios().
    double load_offset = 0.0;
};

struct LoadedMode {
    int n = 0;
    int m = 1;
    double k = 0.0;
    double ratio = 0.0;
};

int solve_loaded_modes(int n, const Loading &loading, int count, double k_max, LoadedMode *out);

double loaded_fundamental_ratio(const Loading &loading);

// Radial shape of the loaded (n, m) mode at rho in [0,1], normalised to peak 1:
// J_n inside the patch, Bessel's equation integrated outward beyond it. Meant
// for display setup, not per-pixel use, since it solves for the root each call.
double loaded_radial_shape(const Loading &loading, int n, int m, double rho);

void loaded_partial_ratios(const Loading &loading, int max_n, int max_m, double *out,
                           int *out_count, int *out_n = nullptr, int *out_m = nullptr,
                           double *out_k = nullptr);

// Precomputed radial shapes for one loading, so a display can evaluate many
// points without re-solving. Build once per loading change.
inline constexpr int kMaxLoadedShapes = 24;
struct LoadedShapes {
    Loading loading{};
    int count = 0;
    int n[kMaxLoadedShapes] = {};
    int m[kMaxLoadedShapes] = {};
    double k[kMaxLoadedShapes] = {};
    double norm[kMaxLoadedShapes] = {};

    // Normalised shape of `mode` at rho in [0,1]; 0 if the table is empty.
    double at(int mode, double rho) const;
};

// Fills `out` with the sounding mode set for this loading. Returns false if the
// solver could not produce a full set.
bool build_loaded_shapes(const Loading &loading, int max_n, int max_m, LoadedShapes &out);

// Solves a head whose patch may be off-centre, by Galerkin projection on the
// 24 unloaded modes: K v = lambda M v with a diagonal K and a mass matrix from
// the density profile. Writes `count` partial ratios (fundamental = 1) and
// returns how many were written. At zero offset this must agree with the
// analytic concentric solver; that agreement is the correctness proof.
int eccentric_partial_ratios(const Loading &loading, double *out, int count);

}
