#pragma once

#include "core/params.hpp"
#include "core/loading.hpp"

namespace bassel::core {

struct Preset {
    const char *name;
    const char *family;
    const char *notes;

    double tune_hz;
    double decay_s;
    double damping;
    double beater;
    double pitch_drop_st;
    double strike_radius;
    double load_radius;
    double load_density;
    double gain_db;
    double wires;
    double kettle;
    // Second-head settings. Defaults keep every one-headed preset unchanged.
    double coupling = 0.0;
    double head2_pitch = -12.0;
    // Vessel body amount, for pot-like drums.
    double body = 0.0;
};

const Preset *presets();
int preset_count();

const Preset *preset_by_name(const char *name);

int preset_index_for_loading(const Loading &loading);

Loading loading_from_params(const double *params);

}
