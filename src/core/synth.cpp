#include "core/synth.hpp"

#include "core/bessel.hpp"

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

// Inharmonic ratios of the vessel-body resonators, relative to the fundamental.
// A pot or shell is not a membrane, so these are deliberately not whole numbers.
constexpr double kBodyRatio[kBodyN] = {1.37, 2.09, 2.74, 3.51};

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

    // Start from the unloaded Bessel table. recalc_modes() replaces it with the
    // loaded solution, but if that solve ever fails the instrument keeps a valid
    // ascending mode list instead of zeroed frequencies (which would be silence).
    const ModeTable &table = mode_table();
    for (int i = 0; i < kModeN; ++i) ratios_[i] = table.modes[i].ratio;

    load_radius_.store(params_[static_cast<int>(ParamId::LoadRadius)], std::memory_order_relaxed);
    load_density_.store(params_[static_cast<int>(ParamId::LoadDensity)], std::memory_order_relaxed);
    // Construction runs on a non-audio thread, so the default loading is solved now.
    solve_loading();
    adopt_ratios();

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
    if (id == ParamId::LoadRadius) {
        load_radius_.store(value, std::memory_order_release);
        solve_needed_.store(true, std::memory_order_release);
    } else if (id == ParamId::LoadDensity) {
        load_density_.store(value, std::memory_order_release);
        solve_needed_.store(true, std::memory_order_release);
    }
    modes_dirty_ = true;
}

void Synth::recalc_modes()
{
    const ModeTable &table = mode_table();

    const double decay = params_[static_cast<int>(ParamId::Decay)];
    const double damping = params_[static_cast<int>(ParamId::Damping)];

    // The loaded-membrane solve does NOT happen here. It runs on a non-audio
    // thread in solve_loading() and publishes ratios_; the audio thread only
    // copies that table in adopt_ratios(). Recalc is therefore cheap and safe
    // to call from process().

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
        //
        // The tilt uses ratios_[i], the ratio the mode actually sounds at, not
        // md.ratio, the unloaded Bessel ratio. On a loaded head those differ
        // substantially and using the wrong one gives every Indian preset the
        // wrong spectral decay.
        const double ratio = ratios_[i] > 0.0 ? ratios_[i] : md.ratio;
        const double exponent = damping * 2.0;
        const double t60 = std::max(decay * std::pow(ratio, -exponent), 0.005);
        decay_[i] = t60_coeff(t60, sample_rate_);

        // Radiated weight: higher partials carry markedly less energy.
        weight_[i] = std::pow(ratio, -(0.35 + 0.9 * damping));
    }

    // Second head: same mode set and decay, tuned by the offset. The coupling is
    // a symmetric exchange, stable for a coefficient below 0.5.
    const double head2_ratio =
        std::pow(2.0, params_[static_cast<int>(ParamId::Head2Pitch)] / 12.0);
    coupling_ = 0.25 * params_[static_cast<int>(ParamId::Coupling)];
    for (int i = 0; i < kModeN; ++i) {
        freq_b_[i] = tuning_hz_ * head2_ratio * ratios_[i];
        decay_b_[i] = decay_[i];
    }

    // Kettle air spring: cavity pressure is proportional to the net volume the
    // head displaces, and pushes back on the modes that displace it. Only
    // n = 0 modes have a non-zero volume integral, because the angular part of
    // any n > 0 mode integrates to zero over the head.
    double vol_max = 0.0;
    for (int i = 0; i < kModeN; ++i) {
        const Mode &md = table.modes[i];
        if (md.n != 0) {
            kettle_vol_[i] = 0.0;
            continue;
        }
        // Integral of J0(j rho) rho drho over the unit disc is J1(j) / j.
        const double j = md.bessel_zero;
        kettle_vol_[i] = bessel_j(1, j) / j;
        vol_max = std::max(vol_max, std::fabs(kettle_vol_[i]));
    }
    if (!(vol_max > 0.0)) vol_max = 1.0;
    const double kettle = params_[static_cast<int>(ParamId::Kettle)];
    const double w0 = kTwoPi * tuning_hz_;
    // Scaled so kettle = 1 gives a large but stable stiffness shift.
    kettle_k_ = kettle * 0.2 * w0 * w0 / (vol_max * vol_max);

    // Air resonance of the cavity: a damped oscillator above the fundamental.
    // It is driven by the head one way for now, so it colours the boom without
    // pulling the head's partials (the two-way half is recorded as open).
    kettle_amt_ = kettle;
    kettle_w_ = w0 * 1.5;
    kettle_gamma_ = kTwoPi * 3.0;

    // Vessel-body resonators: fixed inharmonic partials with short decays. They
    // are not a membrane, so they do not follow the loaded ratio table.
    for (int i = 0; i < kBodyN; ++i) {
        const double w = kTwoPi * tuning_hz_ * kBodyRatio[i] * inv_sample_rate_;
        body_cos_[i] = std::cos(w);
        body_sin_[i] = std::sin(w);
        body_decay_[i] = t60_coeff(0.30 / (1.0 + 0.4 * static_cast<double>(i)), sample_rate_);
    }

    modes_dirty_ = false;
}

bool Synth::solve_loading()
{
    const double radius = load_radius_.load(std::memory_order_acquire);
    const double density = load_density_.load(std::memory_order_acquire);

    // Only clear the request if no newer change arrived while solving.
    const auto clear_request = [&] {
        if (load_radius_.load(std::memory_order_acquire) == radius &&
            load_density_.load(std::memory_order_acquire) == density)
            solve_needed_.store(false, std::memory_order_release);
    };

    if (radius == solved_radius_ && density == solved_density_) {
        clear_request();
        return false;
    }

    Loading load;
    load.load_radius = radius > 0.0 ? radius : 0.0;
    load.density_ratio = density > 1.0 ? density : 1.0;

    double ratios[kModeCount];
    int count = 0;
    loaded_partial_ratios(load, kMaxN, kMaxM, ratios, &count);
    if (count < kModeN) {
        // Keep the previous table rather than shipping a scrambled instrument.
        clear_request();
        return false;
    }

    // Seqlock publish: odd while writing.
    ratio_seq_.store(ratio_seq_.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_release);
    for (int i = 0; i < kModeN; ++i) published_ratios_[i] = ratios[i];
    std::atomic_thread_fence(std::memory_order_release);
    ratio_seq_.store(ratio_seq_.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);

    solved_radius_ = radius;
    solved_density_ = density;
    clear_request();
    return true;
}

void Synth::adopt_ratios()
{
    const std::uint32_t s0 = ratio_seq_.load(std::memory_order_relaxed);
    if (s0 == adopted_seq_ || (s0 & 1u)) return;

    std::atomic_thread_fence(std::memory_order_acquire);
    double ratios[kModeN];
    for (int i = 0; i < kModeN; ++i) ratios[i] = published_ratios_[i];
    std::atomic_thread_fence(std::memory_order_acquire);
    if (ratio_seq_.load(std::memory_order_relaxed) != s0) return; // writer moved: retry next block

    for (int i = 0; i < kModeN; ++i) ratios_[i] = ratios[i];
    adopted_seq_ = s0;
    modes_dirty_ = true;
}

Loading Synth::loading() const
{
    Loading l;
    l.load_radius = load_radius_.load(std::memory_order_acquire);
    l.density_ratio = load_density_.load(std::memory_order_acquire);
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
    set_param(ParamId::Wires, p->wires);
    set_param(ParamId::Kettle, p->kettle);

    // Presets change tuning and loading at once. This is a non-real-time entry
    // point (tests, offline tools, and the standalone's own setup), so solve
    // here and adopt immediately rather than waiting for a UI frame.
    solve_loading();
    adopt_ratios();
    recalc_modes();
    return true;
}

void Synth::strike(double velocity)
{
    velocity = std::clamp(velocity, 0.0, 1.0);
    if (velocity <= 0.0) return;
    adopt_ratios();
    if (modes_dirty_) recalc_modes();

    // The resonant head is driven only by coupling, never by the strike.
    for (int i = 0; i < kModeN; ++i) {
        y1b_[i] = 0.0;
        y2b_[i] = 0.0;
    }

    // Vessel body: struck directly, short and inharmonic.
    const double body = params_[static_cast<int>(ParamId::Body)];
    for (int i = 0; i < kBodyN; ++i) {
        body_y1_[i] = body * velocity / (1.0 + static_cast<double>(i));
        body_y2_[i] = 0.0;
    }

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
    // Fresh noise per stroke, carried into process() rather than reseeded there.
    noise_state_ = 0x9E3779B9u ^ (strike_count_ * 2654435761u);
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
    std::fill(std::begin(y1b_), std::end(y1b_), 0.0);
    std::fill(std::begin(y2b_), std::end(y2b_), 0.0);
    std::fill(std::begin(amp_), std::end(amp_), 0.0);
    beater_env_ = 0.0;
    beater_lp_ = 0.0;
    dc_x1_ = 0.0;
    dc_y1_ = 0.0;
    kettle_p_ = 0.0;
    kettle_pv_ = 0.0;
    std::fill(std::begin(body_y1_), std::end(body_y1_), 0.0);
    std::fill(std::begin(body_y2_), std::end(body_y2_), 0.0);
    bend_ = 1.0;
    choke_gain_ = 1.0;
    choke_target_ = 1.0;
    active_ = false;
    publish_snapshot(Snapshot{});
}

void Synth::process(float *out, std::uint32_t frames)
{
    adopt_ratios();
    if (modes_dirty_) recalc_modes();

    const double gain = db_to_lin(params_[static_cast<int>(ParamId::Gain)]);
    // Continue the noise sequence instead of restarting it every callback: a
    // beater burst can span blocks, and reseeding made it repeat audibly.
    Rng rng;
    rng.s = noise_state_;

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
        double coswb[kModeN];
        double sinwb[kModeN];
        for (int i = 0; i < kModeN; ++i) {
            const double wb = kTwoPi * freq_b_[i] * bend_ * inv_sample_rate_;
            coswb[i] = std::cos(wb);
            sinwb[i] = std::sin(wb);
        }

        // Per-sample velocity kick from the kettle air spring, pre-scaled by
        // 1/omega so the force is applied as a velocity change.
        double kettle_kick[kModeN];
        for (int i = 0; i < kModeN; ++i) {
            const double w = kTwoPi * std::max(1e-3, freq_[i] * bend_);
            kettle_kick[i] = kettle_k_ * kettle_vol_[i] / w * inv_sample_rate_;
        }

        for (std::uint32_t s = 0; s < chunk; ++s) {
            double mix = 0.0;

            // Net volume displaced by both heads, for the kettle spring.
            double volume = 0.0;
            if (kettle_k_ > 0.0)
                for (int i = 0; i < kModeN; ++i)
                    volume += kettle_vol_[i] * (y1_[i] + y1b_[i]);

            for (int i = 0; i < kModeN; ++i) {
                const double re = y1_[i];
                const double im = y2_[i];
                const double r = mag[i];
                // Complex multiply by r * (cos w + i sin w): decay plus rotate.
                y1_[i] = r * (re * cosw[i] - im * sinw[i]);
                y2_[i] = r * (re * sinw[i] + im * cosw[i]);

                // The second head runs at its own frequency, then the two are
                // pulled towards each other by a symmetric exchange.
                const double reb = y1b_[i];
                const double imb = y2b_[i];
                const double rb = decay_b_[i];
                y1b_[i] = rb * (reb * coswb[i] - imb * sinwb[i]);
                y2b_[i] = rb * (reb * sinwb[i] + imb * coswb[i]);

                if (coupling_ > 0.0) {
                    const double d1 = y1_[i] - y1b_[i];
                    y1_[i] -= coupling_ * d1;
                    y1b_[i] += coupling_ * d1;
                    const double d2 = y2_[i] - y2b_[i];
                    y2_[i] -= coupling_ * d2;
                    y2b_[i] += coupling_ * d2;
                }
                // Air-spring force pushes back against the displaced volume.
                if (kettle_k_ > 0.0) y2_[i] -= kettle_kick[i] * volume;
                mix += y1_[i] + y1b_[i];
            }

            // Vessel-body resonators: same rotation-plus-decay step as the head,
            // with fixed inharmonic frequencies.
            for (int i = 0; i < kBodyN; ++i) {
                const double re = body_y1_[i];
                const double im = body_y2_[i];
                body_y1_[i] = body_decay_[i] * (re * body_cos_[i] - im * body_sin_[i]);
                body_y2_[i] = body_decay_[i] * (re * body_sin_[i] + im * body_cos_[i]);
                mix += body_y1_[i] * 0.5;
            }

            // Kettle Helmholtz resonance: driven by the head's volume velocity.
            // A damped oscillator, so it colours the output but cannot
            // destabilise the modal bank. The drive gain is empirical: it puts
            // the resonance at the same order as the membrane's own output.
            double kettle_out = 0.0;
            if (kettle_amt_ > 0.0) {
                double volume_dot = 0.0;
                for (int i = 0; i < kModeN; ++i)
                    volume_dot += kettle_vol_[i] * freq_[i] * y2_[i];
                kettle_pv_ += (-kettle_w_ * kettle_w_ * kettle_p_ -
                               kettle_gamma_ * kettle_pv_ + volume_dot * 500.0) *
                              inv_sample_rate_;
                kettle_p_ += kettle_pv_ * inv_sample_rate_;
                kettle_out = kettle_p_ * kettle_amt_;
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

            // Snare wires: band-passed noise gated by the head's envelope. At
            // zero the whole path is skipped, so the output is bit-identical to
            // an instrument without wires.
            double wires = 0.0;
            const double wire_amt = params_[static_cast<int>(ParamId::Wires)];
            if (wire_amt > 0.0) {
                const double drive = std::fabs(mix);
                wire_env_ = drive > wire_env_ ? drive : wire_env_ * 0.9995;
                Rng wr;
                wr.s = wire_state_;
                const double noise = wr.uniform();
                wire_state_ = wr.s;
                // Two one-poles: a slow high-pass and a slower low-pass, whose
                // difference is a broad band around the wire rattle.
                wire_hp_ += (noise - wire_hp_) * 0.5;
                wire_bp_ += (wire_hp_ - wire_bp_) * 0.35;
                wires = (wire_hp_ - wire_bp_) * wire_env_ * wire_amt * 6.0;
            }

            // DC blocker.
            const double x = mix * choke_gain_ + beater + wires + kettle_out;
            const double y = x - dc_x1_ + 0.995 * dc_y1_;
            dc_x1_ = x;
            dc_y1_ = y;

            out[done + s] = static_cast<float>(y * gain);
        }

        done += chunk;
    }
    noise_state_ = rng.s;

    // Publish display state at block rate.
    Snapshot staging;
    double energy_sq = 0.0;
    for (int i = 0; i < kModeN; ++i) {
        // Displacement is the real part; the envelope is the phasor magnitude,
        // which decays monotonically and is therefore the honest energy readout.
        // Both heads are summed: the display shows the whole drum.
        const double re_sum = y1_[i] + y1b_[i];
        const double im_sum = y2_[i] + y2b_[i];
        staging.amplitude[i] = static_cast<float>(re_sum);
        staging.envelope[i] =
            static_cast<float>(std::sqrt(re_sum * re_sum + im_sum * im_sum));
        // The sign of the mode's initial amplitude, which is fixed for the life of
        // the note. Derived from amp_ (set at the strike and only ever scaled), not
        // from y1_ (which rotates).
        staging.phase_sign[i] = (amp_[i] < 0.0f) ? -1.0f : 1.0f;
        energy_sq += y1_[i] * y1_[i] + y2_[i] * y2_[i] + y1b_[i] * y1b_[i] + y2b_[i] * y2b_[i];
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
            last_good_ = copy;
            out = copy;
            return;
        }
    }
    // Give up on this attempt, but keep showing the last coherent frame rather
    // than blanking the display for one frame.
    out = last_good_;
}

} // namespace bassel::core
