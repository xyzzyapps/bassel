#pragma once

#include "core/membrane.hpp"
#include "core/params.hpp"
#include "core/presets.hpp"

#include <atomic>
#include <cstdint>
#include <cstring>

namespace bassel::core {

inline constexpr int kBodyN = 6;

struct Snapshot {
    float amplitude[kModeCount];
    float envelope[kModeCount];
    float phase_sign[kModeCount];
    float mode_angle[kModeCount];
    float energy;
    float strike_phi;
    float tuning_hz;
    float pitch_scale;
    std::uint32_t strike_count;
};

class Synth {
public:
    Synth();

    void set_sample_rate(double sr);
    double sample_rate() const { return sample_rate_; }

    bool apply_preset(const char *name);

    void set_tuning_hz(double hz);
    double tuning_hz() const { return tuning_hz_; }

    Loading loading() const;

    bool solve_loading();
    bool solve_needed() const { return solve_needed_.load(std::memory_order_acquire); }

    void set_param(ParamId id, double value);
    double param(ParamId id) const { return params_[static_cast<int>(id)]; }

    void strike(double velocity);
    void choke();

    void process(float *out, std::uint32_t frames);

    void reset();

    void read_snapshot(Snapshot &out) const;

    bool active() const { return active_; }

private:
    void recalc_modes();
    void adopt_ratios();
    void publish();

    static constexpr int kModeN = kModeCount;

    double sample_rate_ = 48000.0;
    double inv_sample_rate_ = 1.0 / 48000.0;

    double y1_[kModeN] = {};
    double y2_[kModeN] = {};
    double decay_[kModeN] = {};
    double weight_[kModeN] = {};
    double amp_[kModeN] = {};
    double mode_angle_[kModeN] = {};
    double freq_[kModeN] = {};

    double y1b_[kModeN] = {};
    double y2b_[kModeN] = {};
    double freq_b_[kModeN] = {};
    double decay_b_[kModeN] = {};

    double ratios_[kModeN] = {};
    double ratios_b_[kModeN] = {};
    Mode shapes_[kModeN] = {};
    // Identity of each sounding partial, from the solver. The loaded order can
    // differ from the unloaded one, so excitation and display follow these.
    int loaded_n_[kModeN] = {};
    int loaded_m_[kModeN] = {};

    std::atomic<double> load_radius_{0.0};
    std::atomic<double> load_density_{1.0};
    std::atomic<double> load_offset_{0.0};
    std::atomic<double> load2_radius_{0.0};
    std::atomic<double> load2_density_{1.0};
    std::atomic<bool> solve_needed_{false};

    std::atomic<std::uint32_t> ratio_seq_{0};
    double published_ratios_[kModeN] = {};
    double published_ratios_b_[kModeN] = {};
    int published_n_[kModeN] = {};
    int published_m_[kModeN] = {};
    std::uint32_t adopted_seq_ = 0;
    double solved_radius_ = -1.0;
    double solved_density_ = -1.0;
    double solved2_radius_ = -1.0;
    double solved2_density_ = -1.0;

    double params_[kParamCount] = {};

    double tuning_hz_ = 55.0;
    double bend_ = 1.0;
    double coupling_ = 0.0;
    // Palm pressure: a decaying tension change after the strike. A global pitch
    // scale, not a local 2D deformation (see LIMITATIONS.md 2.3).
    double pressure_env_ = 0.0;

    double kettle_k_ = 0.0;
    double kettle_K_ = 0.0;
    double kettle_vol_[kModeN] = {};
    // Enclosed-air stiffness between the two heads: both push on one shared
    // cavity pressure, which pushes both back.
    double shell_k_ = 0.0;
    double kettle_amt_ = 0.0;
    double kettle_w_ = 0.0;
    double kettle_gamma_ = 0.0;
    double kettle_p_ = 0.0;
    double kettle_pv_ = 0.0;

    double body_y1_[kBodyN] = {};
    double body_y2_[kBodyN] = {};
    double body_cos_[kBodyN] = {};
    double body_sin_[kBodyN] = {};
    double body_decay_[kBodyN] = {};
    double bend_coeff_ = 0.0;
    double choke_gain_ = 1.0;
    double choke_target_ = 1.0;
    double choke_coeff_ = 0.0;

    double beater_env_ = 0.0;
    double beater_decay_ = 0.0;
    double beater_lp_ = 0.0;
    // One-pole coefficient of the beater noise: brighter for a rim strike and a
    // harder stroke, because the contact is shorter and sharper.
    double beater_lp_coeff_ = 0.35;
    std::uint32_t noise_state_ = 0x9E3779B9u;

    std::uint32_t wire_state_ = 0x2545F491u;
    double wire_env_ = 0.0;
    double wire_hp_ = 0.0;
    double wire_bp_ = 0.0;

    double dc_x1_ = 0.0;
    double dc_y1_ = 0.0;

    mutable std::atomic<std::uint32_t> seq_{0};
    Snapshot snap_{};
    mutable Snapshot last_good_{};

    std::uint32_t strike_count_ = 0;
    bool active_ = false;
    bool modes_dirty_ = true;

    double strike_phi_ = 0.0;

    void publish_snapshot(const Snapshot &s);
};

}
