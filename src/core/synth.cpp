#include "core/synth.hpp"

#include "core/bessel.hpp"
#include "core/log.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <iterator>

namespace bassel::core {
namespace {

constexpr double kTwoPi = 6.283185307179586476925;
constexpr double kLn1000 = 6.9077552789821370521; // T60 -> per-sample magnitude decay
constexpr int kSubBlock = 32;                     // frequency-update granularity

// xorshift32: deterministic, allocation-free noise for the beater transient.
struct Rng {
    std::uint32_t s = 0x9E3779B9u;
    std::uint32_t next()
    {
        // Kept as multiply/divide rather than shifts on purpose: goweb's chunk
        // parser treats a double-less-than followed by a double-greater-than as
        // a chunk reference, even across lines, so a literal shift here would
        // corrupt bassel.md. For an unsigned 32-bit xorshift, multiplying by
        // 2^n and dividing by 2^n are bit-identical to left/right shifting
        // (multiplication wraps modulo 2^32).
        s ^= s * 8192u;   // left shift 13
        s ^= s / 131072u; // right shift 17
        s ^= s * 32u;     // left shift 5
        return s;
    }
    // Uniform in [-1, 1).
    double uniform() { return static_cast<double>(next()) * (2.0 / 4294967296.0) - 1.0; }
};

double db_to_lin(double db) { return std::pow(10.0, db / 20.0); }

// Magnitude decay per sample for a -60 dB decay over `seconds`.
double t60_coeff(double seconds, double sample_rate)
{
    if (!(seconds > 0.0)) return 0.0;
    return std::exp(-kLn1000 / (seconds * sample_rate));
}

} // namespace

Synth::Synth()
{
    for (int i = 0; i < kParamCount; ++i) {
        const ParamInfo *info = param_info(static_cast<ParamId>(i));
        params_[i] = info ? info->def : 0.0;
    }
    tuning_hz_ = params_[static_cast<int>(ParamId::Tune)];
    recalc_modes();
    reset();
}

void Synth::set_sample_rate(double sr)
{
    if (!(sr > 0.0)) return;
    sample_rate_ = sr;
    inv_sample_rate_ = 1.0 / sr;
    // A 25 ms beater burst is what a hard stick contact sounds like.
    beater_decay_ = t60_coeff(0.030, sr);
    choke_coeff_ = 1.0 - std::exp(-1.0 / (0.012 * sr));
    bend_coeff_ = 1.0 - std::exp(-1.0 / (0.045 * sr));
    recalc_modes();
    reset();
}

void Synth::set_tuning_hz(double hz)
{
    const double clamped = param_clamp(ParamId::Tune, hz);
    if (clamped == tuning_hz_) return;
    tuning_hz_ = clamped;
    params_[static_cast<int>(ParamId::Tune)] = clamped;
    modes_dirty_ = true;
}

void Synth::set_param(ParamId id, double value)
{
    const int i = static_cast<int>(id);
    if (i < 0 || i >= kParamCount) return;
    value = param_clamp(id, value);
    params_[i] = value;
    if (id == ParamId::Tune) tuning_hz_ = value;
    modes_dirty_ = true;
}

void Synth::recalc_modes()
{
    const ModeTable &table = mode_table();

    const double decay = params_[static_cast<int>(ParamId::Decay)];
    const double damping = params_[static_cast<int>(ParamId::Damping)];

    // --- solve the loaded membrane, if the loading changed -------------------
    //
    // This is the expensive step (a transcendental root search per mode), so it is
    // guarded by the cached parameters. Solving it in the audio callback would be
    // a real-time violation, so the plugin resolves presets and parameter changes
    // before handing control to process().
    const Loading load = loading();
    const bool loading_changed = load.load_radius != load_radius_cached_ ||
                                 load.density_ratio != load_density_cached_;

    if (loading_changed) {
        load_radius_cached_ = load.load_radius;
        load_density_cached_ = load.density_ratio;

        double ratios[kModeCount];
        int count = 0;
        loaded_partial_ratios(load, kMaxN, kMaxM, ratios, &count);

        // Every mode must come from the solver. Silently substituting unloaded
        // Bessel ratios here was a real bug: those ratios are smaller than the
        // solver's, so the mode list came out of frequency order. If the solver
        // ever returns too few modes, keep the previous table and log, rather than
        // shipping a scrambled instrument.
        if (count >= kModeN) {
            for (int i = 0; i < kModeN; ++i) ratios_[i] = ratios[i];
            ratios_valid_ = true;
        } else {
            core::log::warn("synth: solver returned %d of %d modes; keeping the previous "
                            "table (loading radius %.3f density %.1f)",
                            count, kModeN, load.load_radius, load.density_ratio);
            ratios_valid_ = false;
        }
    }

    // The synth's modes keep their (n, m) identities for the renderer and the
    // Bessel tab, but their frequencies come from the loaded solver. That is what
    // makes the patch change the sound: same shapes, new partial ratios.
    for (int i = 0; i < kModeN; ++i) {
        const Mode &md = table.modes[i];
        shapes_[i] = md;

        freq_[i] = tuning_hz_ * ratios_[i];

        // Higher modes decay faster. damping = 0 makes every mode ring for the
        // full decay time; damping = 1 makes the third partial roughly eight
        // times shorter, which is about right for a real head.
        const double exponent = damping * 2.0;
        const double t60 = std::max(decay * std::pow(md.ratio, -exponent), 0.005);
        decay_[i] = t60_coeff(t60, sample_rate_);

        // Radiated weight: higher partials carry markedly less energy.
        weight_[i] = std::pow(md.ratio, -(0.35 + 0.9 * damping));
    }
    modes_dirty_ = false;
}

Loading Synth::loading() const
{
    Loading l;
    l.load_radius = params_[static_cast<int>(ParamId::LoadRadius)];
    l.density_ratio = params_[static_cast<int>(ParamId::LoadDensity)];
    if (!(l.load_radius > 0.0)) l.load_radius = 0.0;
    if (!(l.density_ratio > 1.0)) l.density_ratio = 1.0;
    return l;
}

bool Synth::apply_preset(const char *name)
{
    const Preset *p = preset_by_name(name);
    if (!p) return false;

    set_param(ParamId::Tune, p->tune_hz);
    set_param(ParamId::Decay, p->decay_s);
    set_param(ParamId::Damping, p->damping);
    set_param(ParamId::Beater, p->beater);
    set_param(ParamId::PitchDrop, p->pitch_drop_st);
    set_param(ParamId::StrikeRadius, p->strike_radius);
    set_param(ParamId::LoadRadius, p->load_radius);
    set_param(ParamId::LoadDensity, p->load_density);
    set_param(ParamId::Gain, p->gain_db);

    // Presets change tuning and loading at once, so resolve immediately rather
    // than waiting for the next sub-block.
    recalc_modes();
    return true;
}

void Synth::strike(double velocity)
{
    velocity = std::clamp(velocity, 0.0, 1.0);
    if (velocity <= 0.0) return;
    if (modes_dirty_) recalc_modes();

    const ModeTable &table = mode_table();
    const double radius = params_[static_cast<int>(ParamId::StrikeRadius)];
    const double beater = params_[static_cast<int>(ParamId::Beater)];
    const double drop_st = params_[static_cast<int>(ParamId::PitchDrop)];

    // The strike azimuth comes from the stick's angle parameter, so where the
    // head is hit (and therefore which lobes light up) is directly controlled by
    // the user rather than drifting on its own.
    const double azimuth_deg = params_[static_cast<int>(ParamId::StickAzimuth)];
    strike_phi_ = azimuth_deg * (kTwoPi / 360.0);
    if (strike_phi_ >= kTwoPi) strike_phi_ -= kTwoPi;
    if (strike_phi_ < 0.0) strike_phi_ = 0.0;

    double total_weight = 0.0;
    for (int i = 0; i < kModeN; ++i) {
        const Mode &md = table.modes[i];
        // SIGNED excitation. This was `fabs()`, which threw away the sign of
        // J_n(j_nm rho_s) and made every mode start in phase. That is not just a
        // visual problem: adjacent radial modes of a real head start in opposite
        // phase where the strike point sits between two of their zeros, and
        // discarding that sign collapses the modal sum into a featureless dome.
        const double exc = strike_excitation(md.n, md.m, radius);
        const double w = exc * weight_[i];
        amp_[i] = std::isfinite(w) ? w : 0.0;
        total_weight += std::fabs(amp_[i]);
    }
    if (!(total_weight > 0.0)) total_weight = 1.0;

    // Normalise so the modes sum to `velocity` at the instant of the strike: the
    // head starts displaced, not ringing at a random level. The normaliser is the
    // sum of magnitudes, so signs survive.
    const double scale = velocity / total_weight;
    for (int i = 0; i < kModeN; ++i) {
        y1_[i] = amp_[i] * scale; // real part: displacement
        y2_[i] = 0.0;             // imaginary part: velocity contribution
        amp_[i] *= scale;
    }

    // Attack pitch bend: begin sharp and relax to the tuned pitch.
    bend_ = std::pow(2.0, drop_st / 12.0);

    // Beater transient: a short noise burst on top of the modal body.
    beater_env_ = beater * velocity;
    beater_lp_ = 0.0;

    choke_gain_ = 1.0;
    choke_target_ = 1.0;
    ++strike_count_;
    active_ = true;
}

void Synth::choke()
{
    beater_env_ = 0.0;
    choke_target_ = 0.0;
}

void Synth::reset()
{
    std::fill(std::begin(y1_), std::end(y1_), 0.0);
    std::fill(std::begin(y2_), std::end(y2_), 0.0);
    std::fill(std::begin(amp_), std::end(amp_), 0.0);
    beater_env_ = 0.0;
    beater_lp_ = 0.0;
    dc_x1_ = 0.0;
    dc_y1_ = 0.0;
    bend_ = 1.0;
    choke_gain_ = 1.0;
    choke_target_ = 1.0;
    active_ = false;
    publish_snapshot(Snapshot{});
}

void Synth::process(float *out, std::uint32_t frames)
{
    if (modes_dirty_) recalc_modes();

    const double gain = db_to_lin(params_[static_cast<int>(ParamId::Gain)]);
    Rng rng;
    rng.s = 0x1234567u ^ (strike_count_ * 2654435761u);

    std::uint32_t done = 0;
    while (done < frames) {
        const std::uint32_t chunk = std::min<std::uint32_t>(kSubBlock, frames - done);

        // Smooth the pitch bend toward unity, once per sub-block. The phasor
        // phase is preserved, so only the slope of the frequency changes and no
        // discontinuity is introduced.
        const double bend_smooth = 1.0 - std::pow(1.0 - bend_coeff_, static_cast<double>(chunk));
        bend_ += (1.0 - bend_) * bend_smooth;

        double cosw[kModeN];
        double sinw[kModeN];
        double mag[kModeN];
        for (int i = 0; i < kModeN; ++i) {
            const double w = kTwoPi * freq_[i] * bend_ * inv_sample_rate_;
            cosw[i] = std::cos(w);
            sinw[i] = std::sin(w);
            mag[i] = decay_[i];
        }

        for (std::uint32_t s = 0; s < chunk; ++s) {
            double mix = 0.0;

            for (int i = 0; i < kModeN; ++i) {
                const double re = y1_[i];
                const double im = y2_[i];
                const double r = mag[i];
                // Complex multiply by r * (cos w + i sin w): decay plus rotate.
                y1_[i] = r * (re * cosw[i] - im * sinw[i]);
                y2_[i] = r * (re * sinw[i] + im * cosw[i]);
                mix += y1_[i];
            }

            // Choke fades the bank without disturbing the phasors.
            if (choke_gain_ != choke_target_)
                choke_gain_ += (choke_target_ - choke_gain_) * choke_coeff_;

            // Beater noise: lowpassed white noise with a short exponential tail.
            double beater = 0.0;
            if (beater_env_ > 1e-5) {
                const double n = rng.uniform();
                beater_lp_ += (n - beater_lp_) * 0.35;
                beater = (0.65 * beater_lp_ + 0.35 * (n - beater_lp_)) * beater_env_;
                beater_env_ *= beater_decay_;
            } else {
                beater_env_ = 0.0;
            }

            // DC blocker.
            const double x = mix * choke_gain_ + beater;
            const double y = x - dc_x1_ + 0.995 * dc_y1_;
            dc_x1_ = x;
            dc_y1_ = y;

            out[done + s] = static_cast<float>(y * gain);
        }

        done += chunk;
    }

    // Publish display state at block rate.
    Snapshot staging;
    double energy_sq = 0.0;
    for (int i = 0; i < kModeN; ++i) {
        // Displacement is the real part; the envelope is the phasor magnitude,
        // which decays monotonically and is therefore the honest energy readout.
        staging.amplitude[i] = static_cast<float>(y1_[i]);
        staging.envelope[i] = static_cast<float>(std::sqrt(y1_[i] * y1_[i] + y2_[i] * y2_[i]));
        // The sign of the mode's initial amplitude, which is fixed for the life of
        // the note. Derived from amp_ (set at the strike and only ever scaled), not
        // from y1_ (which rotates).
        staging.phase_sign[i] = (amp_[i] < 0.0f) ? -1.0f : 1.0f;
        energy_sq += y1_[i] * y1_[i] + y2_[i] * y2_[i];
    }
    staging.energy = static_cast<float>(std::sqrt(energy_sq));
    staging.strike_phi = static_cast<float>(strike_phi_);
    staging.tuning_hz = static_cast<float>(tuning_hz_);
    staging.pitch_scale = static_cast<float>(bend_);
    staging.strike_count = strike_count_;
    publish_snapshot(staging);

    if (staging.energy < 1e-7f) active_ = false;
}

void Synth::publish_snapshot(const Snapshot &s)
{
    // Classic seqlock write: the odd sequence number must be visible *before*
    // the payload is touched, otherwise a reader can finish comparing sequence
    // numbers and then accept a half-updated payload.
    seq_.store(seq_.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_release);
    snap_ = s;
    std::atomic_thread_fence(std::memory_order_release);
    seq_.store(seq_.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);
}

void Synth::read_snapshot(Snapshot &out) const
{
    for (int attempt = 0; attempt < 128; ++attempt) {
        const std::uint32_t s0 = seq_.load(std::memory_order_relaxed);
        if (s0 & 1u) continue; // write in progress
        std::atomic_thread_fence(std::memory_order_acquire);
        Snapshot copy = snap_;
        std::atomic_thread_fence(std::memory_order_acquire);
        if (seq_.load(std::memory_order_relaxed) == s0) {
            out = copy;
            return;
        }
    }
    // Give up and report silence rather than a possibly torn frame.
    out = Snapshot{};
}

} // namespace bassel::core
