// Modal synthesis of the drum head. Each head mode is a damped resonator whose
// frequency is set by its Bessel zero ratio. A strike sets every mode's initial
// amplitude from the strike position and then the bank is simply run forward.
//
// Realtime contract: strike(), set_param(), process() and reset() never
// allocate, never lock and never log. All state is inline in the object.
#pragma once

#include "core/membrane.hpp"
#include "core/params.hpp"
#include "core/presets.hpp"

#include <atomic>
#include <cstdint>
#include <cstring>

namespace bassel::core {

// Number of fixed resonators in the vessel-body bank.
inline constexpr int kBodyN = 4;

// Snapshot published to the GUI. Written under a seqlock so the GUI can read it
// without blocking the audio thread.
struct Snapshot {
    float amplitude[kModeCount]; // signed per-mode displacement, display units
    // Per-mode envelope, i.e. the phasor magnitude. `amplitude` oscillates at the
    // mode frequency, so anything drawing a level over time (the Bessel tab, a
    // meter) must use this instead or it flickers at audio rate.
    float envelope[kModeCount];
    // Per-mode SIGN, fixed at the strike from the excitation. Displays must use
    // this rather than deriving a sign from `amplitude`: the displacement's sign
    // flips every cycle, so a pattern built from it visibly changes polarity at
    // audio rate and the picture strobes. This is the physically meaningful sign
    // (adjacent radial modes really do start in antiphase).
    float phase_sign[kModeCount];
    float energy;                // total RMS energy of the head, 0..1-ish
    float strike_phi;            // azimuth of the last strike, radians
    float tuning_hz;             // current fundamental
    float pitch_scale;           // current bend factor applied to frequencies
    std::uint32_t strike_count;  // increments on every strike
};

class Synth {
public:
    Synth();

    void set_sample_rate(double sr);
    double sample_rate() const { return sample_rate_; }

    // Applies a named instrument preset. Returns false if the name is unknown.
    // This is the entry point the GUI's preset selector uses.
    bool apply_preset(const char *name);

    // Retunes to the given fundamental. Safe to call between blocks.
    void set_tuning_hz(double hz);
    double tuning_hz() const { return tuning_hz_; }

    // The current loading, derived from the two loading parameters.
    Loading loading() const;

    // Solves the loaded membrane for the current loading and publishes the
    // ratio table. Call from a NON-audio thread: process() only adopts the
    // published table, so the solver never runs in the audio callback.
    // Returns true when a new table was published.
    bool solve_loading();
    // True when the loading changed and solve_loading() has work to do.
    bool solve_needed() const { return solve_needed_.load(std::memory_order_acquire); }

    // Sets a parameter by id from its physical value.
    void set_param(ParamId id, double value);
    double param(ParamId id) const { return params_[static_cast<int>(id)]; }

    // Strikes the head. velocity in [0,1]. retrigger: kill the current tail
    // instead of adding to it.
    void strike(double velocity);
    // Releases (damping by hand). Starts a fast decay.
    void choke();

    // Renders `frames` mono samples.
    void process(float *out, std::uint32_t frames);

    void reset();

    // Copies the current display state for the GUI. Wait-free for the writer.
    void read_snapshot(Snapshot &out) const;

    // True while anything is still ringing.
    bool active() const { return active_; }

private:
    void recalc_modes();
    // Audio-thread side of solve_loading(): copies a published table if one is
    // newer, and marks the cheap mode recompute dirty. Never solves.
    void adopt_ratios();
    void publish();

    static constexpr int kModeN = kModeCount;

    double sample_rate_ = 48000.0;
    double inv_sample_rate_ = 1.0 / 48000.0;

    // Resonator state. Each mode is a complex phasor rotated and shrunk by one
    // multiply per sample; `re` is the audible displacement.
    double y1_[kModeN] = {};
    double y2_[kModeN] = {};
    double decay_[kModeN] = {};  // per-sample magnitude decay
    double weight_[kModeN] = {}; // radiated weight of the mode
    double amp_[kModeN] = {};    // initial amplitude from the last strike
    double freq_[kModeN] = {};

    // Second (resonant) head. It is excited only through coupling_, so at zero
    // coupling it stays silent and the output is identical to a one-headed drum.
    double y1b_[kModeN] = {};
    double y2b_[kModeN] = {};
    double freq_b_[kModeN] = {};
    double decay_b_[kModeN] = {};

    // Mode layout for the current loading. `ratios_` are the partial ratios the
    // loaded membrane actually produces, replacing the plain Bessel-zero ratios;
    // `shapes_` is the matching (n, m) pair for the renderer and the Bessel tab.
    //
    // Recomputed only when the loading parameters change. The solve runs on a
    // non-audio thread and publishes here; the audio thread copies the table and
    // never waits for the solver.
    double ratios_[kModeN] = {};
    Mode shapes_[kModeN] = {};

    // Loading parameters as atomics, so the solver thread can read a coherent
    // pair while the audio thread applies a change.
    std::atomic<double> load_radius_{0.0};
    std::atomic<double> load_density_{1.0};
    std::atomic<bool> solve_needed_{false};

    // Published ratio table, guarded by a seqlock. The solver thread is the
    // only writer; the audio thread copies once per generation.
    std::atomic<std::uint32_t> ratio_seq_{0};
    double published_ratios_[kModeN] = {};
    std::uint32_t adopted_seq_ = 0;
    double solved_radius_ = -1.0;
    double solved_density_ = -1.0;

    double params_[kParamCount] = {};

    double tuning_hz_ = 55.0;
    double bend_ = 1.0;        // current pitch-bend factor, 1.0 = none
    double coupling_ = 0.0;    // per-sample exchange coefficient between the heads

    // Kettle air-spring coupling. Only modes that move net air volume (n = 0)
    // interact with a uniform cavity pressure.
    double kettle_k_ = 0.0;
    double kettle_vol_[kModeN] = {};
    // Helmholtz air resonance of the cavity, driven by the head's volume
    // velocity and radiated on top of the membrane.
    double kettle_amt_ = 0.0;
    double kettle_w_ = 0.0;
    double kettle_gamma_ = 0.0;
    double kettle_p_ = 0.0;
    double kettle_pv_ = 0.0;

    // Vessel body: a small fixed bank of inharmonic resonators excited by the
    // strike, so a pot drum gets its clang on top of the membrane.
    double body_y1_[kBodyN] = {};
    double body_y2_[kBodyN] = {};
    double body_cos_[kBodyN] = {};
    double body_sin_[kBodyN] = {};
    double body_decay_[kBodyN] = {};
    double bend_coeff_ = 0.0;
    // Choke target: 1 = ringing freely, 0 = hand-damped. Smoothing toward the
    // target is what turns a choke into a fast fade rather than a click.
    double choke_gain_ = 1.0;
    double choke_target_ = 1.0;
    double choke_coeff_ = 0.0;

    double beater_env_ = 0.0;
    double beater_decay_ = 0.0;
    double beater_lp_ = 0.0;
    // Persistent xorshift state: the beater noise must continue across process()
    // calls, not restart from a fixed seed every block.
    std::uint32_t noise_state_ = 0x9E3779B9u;

    // Snare-wire buzz: band-passed noise gated by the head's own envelope, so
    // the wires ring only while the head does.
    std::uint32_t wire_state_ = 0x2545F491u;
    double wire_env_ = 0.0;
    double wire_hp_ = 0.0;
    double wire_bp_ = 0.0;

    double dc_x1_ = 0.0;
    double dc_y1_ = 0.0;

    // Snapshot published to the GUI through a seqlock. `seq_` must be the last
    // member touched by the writer and the first read by the reader.
    mutable std::atomic<std::uint32_t> seq_{0};
    Snapshot snap_{};
    // Last frame the reader saw complete; returned if the retry budget runs out.
    mutable Snapshot last_good_{};

    std::uint32_t strike_count_ = 0;
    bool active_ = false;
    bool modes_dirty_ = true;

    double strike_phi_ = 0.0;

    void publish_snapshot(const Snapshot &s);
};

} // namespace bassel::core
