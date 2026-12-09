#pragma once

namespace bassel::core {

struct Loading {
    double density_ratio = 1.0;
    double load_radius = 0.0;
};

struct LoadedMode {
    int n = 0;
    int m = 1;
    double k = 0.0;
    double ratio = 0.0;
};

int solve_loaded_modes(int n, const Loading &loading, int count, double k_max, LoadedMode *out);

double loaded_fundamental_ratio(const Loading &loading);

void loaded_partial_ratios(const Loading &loading, int max_n, int max_m, double *out,
                           int *out_count);

}
