#pragma once

namespace bassel::core {

struct Loading {
    double density_ratio = 1.0;
    double load_radius = 0.0;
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

double loaded_radial_shape(const Loading &loading, int n, int m, double rho);

void loaded_partial_ratios(const Loading &loading, int max_n, int max_m, double *out,
                           int *out_count, int *out_n = nullptr, int *out_m = nullptr,
                           double *out_k = nullptr);

inline constexpr int kMaxLoadedShapes = 24;
struct LoadedShapes {
    Loading loading{};
    int count = 0;
    int n[kMaxLoadedShapes] = {};
    int m[kMaxLoadedShapes] = {};
    double k[kMaxLoadedShapes] = {};
    double norm[kMaxLoadedShapes] = {};

    double at(int mode, double rho) const;
};

bool build_loaded_shapes(const Loading &loading, int max_n, int max_m, LoadedShapes &out);

int eccentric_partial_ratios(const Loading &loading, double *out, int count);

}
