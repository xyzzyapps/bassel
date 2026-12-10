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
constexpr double kLn1000 = 6.9077552789821370521;
constexpr int kSubBlock = 32;

// Inextensional ring modes of a thin cylindrical shell (Rayleigh):
// f_m proportional to m(m^2-1)/sqrt(m^2+1), for m = 2..7, scaled to sit just
// above the head's fundamental. These are the pot's own partials, not a
// membrane's.
constexpr double kBodyRatio[kBodyN] = {1.34, 3.79, 7.28, 11.77, 17.26, 23.76};

struct Rng {
    std::uint32_t s = 0x9E3779B9u;
    std::uint32_t next()
    {
        s ^= s * 8192u;
        s ^= s / 131072u;
        s ^= s * 32u;
        return s;
    }
    double uniform() { return static_cast<double>(next()) * (2.0 / 4294967296.0) - 1.0; }
};

double db_to_lin(double db) { return std::pow(10.0, db / 20.0); }

double t60_coeff(double seconds, double sample_rate)
{
    if (!(seconds > 0.0)) return 0.0;
    return std::exp(-kLn1000 / (seconds * sample_rate));
}

}

Synth::Synth()
{
    for (int i = 0; i < kParamCount; ++i) {
        const ParamInfo *info = param_info(static_cast<ParamId>(i));
        params_[i] = info ? info->def : 0.0;
    }
    tuning_hz_ = params_[static_cast<int>(ParamId::Tune)];

    const ModeTable &table = mode_table();
    for (int i = 0; i < kModeN; ++i) {
        ratios_[i] = table.modes[i].ratio;
        ratios_b_[i] = table.modes[i].ratio;
        loaded_n_[i] = table.modes[i].n;
        loaded_m_[i] = table.modes[i].m;
    }

    load_radius_.store(params_[static_cast<int>(ParamId::LoadRadius)], std::memory_order_relaxed);
    load_density_.store(params_[static_cast<int>(ParamId::LoadDensity)], std::memory_order_relaxed);
    load2_radius_.store(params_[static_cast<int>(ParamId::Head2LoadRadius)],
                        std::memory_order_relaxed);
    load2_density_.store(params_[static_cast<int>(ParamId::Head2LoadDensity)],
                         std::memory_order_relaxed);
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
    } else if (id == ParamId::PatchOffset) {
        load_offset_.store(value, std::memory_order_release);
        solve_needed_.store(true, std::memory_order_release);
    } else if (id == ParamId::Head2LoadRadius) {
        load2_radius_.store(value, std::memory_order_release);
        solve_needed_.store(true, std::memory_order_release);
    } else if (id == ParamId::Head2LoadDensity) {
        load2_density_.store(value, std::memory_order_release);
        solve_needed_.store(true, std::memory_order_release);
    }
    modes_dirty_ = true;
}

void Synth::recalc_modes()
{
    const ModeTable &table = mode_table();

    const double decay = params_[static_cast<int>(ParamId::Decay)];
    const double damping = params_[static_cast<int>(ParamId::Damping)];


    for (int i = 0; i < kModeN; ++i) {
        const Mode &md = table.modes[i];
        shapes_[i] = md;
        shapes_[i].n = loaded_n_[i];
        shapes_[i].m = loaded_m_[i];

        freq_[i] = tuning_hz_ * ratios_[i];

        const double ratio = ratios_[i] > 0.0 ? ratios_[i] : md.ratio;
        const double exponent = damping * 2.0;
        const double t60 = std::max(decay * std::pow(ratio, -exponent), 0.005);
        decay_[i] = t60_coeff(t60, sample_rate_);

        weight_[i] = std::pow(ratio, -(0.35 + 0.9 * damping));
    }

    const double head2_ratio =
        std::pow(2.0, params_[static_cast<int>(ParamId::Head2Pitch)] / 12.0);
    coupling_ = 0.25 * params_[static_cast<int>(ParamId::Coupling)];
    for (int i = 0; i < kModeN; ++i) {
        freq_b_[i] = tuning_hz_ * head2_ratio * ratios_b_[i];
        decay_b_[i] = decay_[i];
    }

    double vol_max = 0.0;
    for (int i = 0; i < kModeN; ++i) {
        const Mode &md = table.modes[i];
        if (md.n != 0) {
            kettle_vol_[i] = 0.0;
            continue;
        }
        const double j = md.bessel_zero;
        kettle_vol_[i] = bessel_j(1, j) / j;
        vol_max = std::max(vol_max, std::fabs(kettle_vol_[i]));
    }
    if (!(vol_max > 0.0)) vol_max = 1.0;
    const double kettle = params_[static_cast<int>(ParamId::Kettle)];
    const double w0 = kTwoPi * tuning_hz_;
    kettle_k_ = kettle * 0.2 * w0 * w0 / (vol_max * vol_max);

    // The enclosed air between the heads: same volume weights, scaled by the
    // Coupling parameter. It adds to the lumped exchange rather than replacing
    // it, so the two mechanisms are explicit in the model.
    shell_k_ = params_[static_cast<int>(ParamId::Coupling)] * 0.2 * w0 * w0 /
               (vol_max * vol_max);

    kettle_amt_ = kettle;
    // Bowl size sets the Helmholtz frequency: a larger cavity is lower.
    kettle_w_ = w0 * 1.5 * params_[static_cast<int>(ParamId::Bowl)];
    kettle_gamma_ = kTwoPi * 3.0;
    // Chosen so the low-frequency limit of the resonator equals the air spring
    // strength kettle_k_.
    kettle_K_ = kettle_k_ * kettle_w_ * kettle_w_;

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
    const double radius2 = load2_radius_.load(std::memory_order_acquire);
    const double density2 = load2_density_.load(std::memory_order_acquire);

    const auto clear_request = [&] {
        if (load_radius_.load(std::memory_order_acquire) == radius &&
            load_density_.load(std::memory_order_acquire) == density &&
            load2_radius_.load(std::memory_order_acquire) == radius2 &&
            load2_density_.load(std::memory_order_acquire) == density2)
            solve_needed_.store(false, std::memory_order_release);
    };

    if (radius == solved_radius_ && density == solved_density_ && radius2 == solved2_radius_ &&
        density2 == solved2_density_) {
        clear_request();
        return false;
    }

    Loading load;
    load.load_radius = radius > 0.0 ? radius : 0.0;
    load.density_ratio = density > 1.0 ? density : 1.0;
    Loading load2;
    load2.load_radius = radius2 > 0.0 ? radius2 : 0.0;
    load2.density_ratio = density2 > 1.0 ? density2 : 1.0;

    constexpr int kCandidates = (kMaxN + 1) * kMaxM;
    const auto solve_one = [&](const Loading &l, double *out_r, int *out_n, int *out_m) {
        int n = 0;
        if (l.load_offset > 1e-6) {
            // Off-centre patch: the Galerkin projection. Identities come from
            // the unloaded table by index, which is a display approximation.
            n = eccentric_partial_ratios(l, out_r, kCandidates);
            const ModeTable &t = mode_table();
            for (int i = 0; i < n; ++i) {
                out_n[i] = t.modes[i].n;
                out_m[i] = t.modes[i].m;
            }
        } else {
            loaded_partial_ratios(l, kMaxN, kMaxM, out_r, &n, out_n, out_m);
        }
        return n;
    };

    double ratios[kCandidates];
    double ratios_b[kCandidates];
    int ids_n[kCandidates];
    int ids_m[kCandidates];
    int ids_n_b[kCandidates];
    int ids_m_b[kCandidates];
    const int count = solve_one(load, ratios, ids_n, ids_m);
    const int count_b = solve_one(load2, ratios_b, ids_n_b, ids_m_b);
    if (count < kModeN || count_b < kModeN) {
        clear_request();
        return false;
    }

    ratio_seq_.store(ratio_seq_.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_release);
    for (int i = 0; i < kModeN; ++i) {
        published_ratios_[i] = ratios[i];
        published_ratios_b_[i] = ratios_b[i];
        published_n_[i] = ids_n[i];
        published_m_[i] = ids_m[i];
    }
    std::atomic_thread_fence(std::memory_order_release);
    ratio_seq_.store(ratio_seq_.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);

    solved_radius_ = radius;
    solved_density_ = density;
    solved2_radius_ = radius2;
    solved2_density_ = density2;
    clear_request();
    return true;
}

void Synth::adopt_ratios()
{
    const std::uint32_t s0 = ratio_seq_.load(std::memory_order_relaxed);
    if (s0 == adopted_seq_ || (s0 & 1u)) return;

    std::atomic_thread_fence(std::memory_order_acquire);
    double ratios[kModeN];
    double ratios_b[kModeN];
    int ids_n[kModeN];
    int ids_m[kModeN];
    for (int i = 0; i < kModeN; ++i) {
        ratios[i] = published_ratios_[i];
        ratios_b[i] = published_ratios_b_[i];
        ids_n[i] = published_n_[i];
        ids_m[i] = published_m_[i];
    }
    std::atomic_thread_fence(std::memory_order_acquire);
    if (ratio_seq_.load(std::memory_order_relaxed) != s0) return;

    for (int i = 0; i < kModeN; ++i) {
        ratios_[i] = ratios[i];
        ratios_b_[i] = ratios_b[i];
        loaded_n_[i] = ids_n[i];
        loaded_m_[i] = ids_m[i];
    }
    adopted_seq_ = s0;
    modes_dirty_ = true;
}

Loading Synth::loading() const
{
    Loading l;
    l.load_radius = load_radius_.load(std::memory_order_acquire);
    l.density_ratio = load_density_.load(std::memory_order_acquire);
    l.load_offset = load_offset_.load(std::memory_order_acquire);
    if (!(l.load_radius > 0.0)) l.load_radius = 0.0;
    if (!(l.density_ratio > 1.0)) l.density_ratio = 1.0;
    if (!(l.load_offset > 0.0)) l.load_offset = 0.0;
    if (l.load_offset > 1.0) l.load_offset = 1.0;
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
    set_param(ParamId::Coupling, p->coupling);
    set_param(ParamId::Head2Pitch, p->head2_pitch);
    set_param(ParamId::Body, p->body);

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

    for (int i = 0; i < kModeN; ++i) {
        y1b_[i] = 0.0;
        y2b_[i] = 0.0;
    }

    const double body = params_[static_cast<int>(ParamId::Body)];
    for (int i = 0; i < kBodyN; ++i) {
        body_y1_[i] = body * velocity / (1.0 + static_cast<double>(i));
        body_y2_[i] = 0.0;
    }

    const double radius = params_[static_cast<int>(ParamId::StrikeRadius)];
    const double beater = params_[static_cast<int>(ParamId::Beater)];
    const double drop_st = params_[static_cast<int>(ParamId::PitchDrop)];

    const double azimuth_deg = params_[static_cast<int>(ParamId::StickAzimuth)];
    strike_phi_ = azimuth_deg * (kTwoPi / 360.0);
    if (strike_phi_ >= kTwoPi) strike_phi_ -= kTwoPi;
    if (strike_phi_ < 0.0) strike_phi_ = 0.0;

    const double stick2_level = params_[static_cast<int>(ParamId::Stick2Level)];
    const double stick2_radius = params_[static_cast<int>(ParamId::Stick2Radius)];
    const double stick2_phi =
        params_[static_cast<int>(ParamId::Stick2Azimuth)] * (kTwoPi / 360.0);
    const double stick2_vel = params_[static_cast<int>(ParamId::Stick2Velocity)];

    double total_weight = 0.0;
    for (int i = 0; i < kModeN; ++i) {
        double exc = strike_excitation(loaded_n_[i], loaded_m_[i], radius);
        mode_angle_[i] = loaded_n_[i] * strike_phi_;
        if (stick2_level > 0.0) {
            const double exc2 = stick2_level * stick2_vel * strike_excitation(
                                    loaded_n_[i], loaded_m_[i], stick2_radius);
            if (exc2 > 0.0) {
                const double a = exc * std::cos(loaded_n_[i] * strike_phi_) +
                                 exc2 * std::cos(loaded_n_[i] * stick2_phi);
                const double b = exc * std::sin(loaded_n_[i] * strike_phi_) +
                                 exc2 * std::sin(loaded_n_[i] * stick2_phi);
                exc = std::sqrt(a * a + b * b);
                mode_angle_[i] = std::atan2(b, a);
            }
        }
        const double w = exc * weight_[i];
        amp_[i] = std::isfinite(w) ? w : 0.0;
        total_weight += std::fabs(amp_[i]);
    }
    if (!(total_weight > 0.0)) total_weight = 1.0;

    const double scale = velocity / total_weight;
    for (int i = 0; i < kModeN; ++i) {
        y1_[i] = amp_[i] * scale;
        y2_[i] = 0.0;
        amp_[i] *= scale;
    }

    bend_ = std::pow(2.0, drop_st / 12.0);

    beater_env_ = beater * velocity;
    beater_lp_ = 0.0;
    // Shorter, brighter contact near the rim and at higher velocity.
    beater_lp_coeff_ = 0.20 + 0.30 * radius + 0.20 * velocity;
    beater_decay_ = t60_coeff(0.030 / (0.6 + velocity), sample_rate_);

    choke_gain_ = 1.0;
    choke_target_ = 1.0;
    pressure_env_ = 1.0;
    ++strike_count_;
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
    pressure_env_ = 0.0;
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
    Rng rng;
    rng.s = noise_state_;

    std::uint32_t done = 0;
    while (done < frames) {
        const std::uint32_t chunk = std::min<std::uint32_t>(kSubBlock, frames - done);

        const double bend_smooth = 1.0 - std::pow(1.0 - bend_coeff_, static_cast<double>(chunk));
        bend_ += (1.0 - bend_) * bend_smooth;

        // Palm pressure relaxes with a 0.4 s half-life and lowers the pitch by
        // up to five percent. This is a global tension scale, not the local
        // deformation of a real hand (LIMITATIONS.md 2.3).
        pressure_env_ *= std::pow(0.5, static_cast<double>(chunk) / (0.4 * sample_rate_));
        const double pitch_scale =
            1.0 - params_[static_cast<int>(ParamId::Pressure)] * 0.05 * pressure_env_;

        double cosw[kModeN];
        double sinw[kModeN];
        double mag[kModeN];
        for (int i = 0; i < kModeN; ++i) {
            const double w = kTwoPi * freq_[i] * bend_ * pitch_scale * inv_sample_rate_;
            cosw[i] = std::cos(w);
            sinw[i] = std::sin(w);
            mag[i] = decay_[i];
        }
        double coswb[kModeN];
        double sinwb[kModeN];
        for (int i = 0; i < kModeN; ++i) {
            const double wb = kTwoPi * freq_b_[i] * bend_ * pitch_scale * inv_sample_rate_;
            coswb[i] = std::cos(wb);
            sinwb[i] = std::sin(wb);
        }

        for (std::uint32_t s = 0; s < chunk; ++s) {
            double mix = 0.0;

            for (int i = 0; i < kModeN; ++i) {
                const double re = y1_[i];
                const double im = y2_[i];
                const double r = mag[i];
                y1_[i] = r * (re * cosw[i] - im * sinw[i]);
                y2_[i] = r * (re * sinw[i] + im * cosw[i]);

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
                mix += y1_[i] + y1b_[i];
            }

            // Enclosed air between the heads: pressure from the net volume they
            // displace, applied back as a symplectic velocity kick.
            if (shell_k_ > 0.0) {
                double s1 = 0.0;
                double s2 = 0.0;
                for (int i = 0; i < kModeN; ++i) {
                    s1 += kettle_vol_[i] * y1_[i];
                    s2 += kettle_vol_[i] * y1b_[i];
                }
                const double p = shell_k_ * (s1 + s2);
                for (int i = 0; i < kModeN; ++i) {
                    const double w = kTwoPi * std::max(1e-3, freq_[i] * bend_);
                    const double kick = -kettle_vol_[i] * p / w * inv_sample_rate_;
                    y2_[i] += kick;
                    y2b_[i] += kick;
                }
            }

            for (int i = 0; i < kBodyN; ++i) {
                const double re = body_y1_[i];
                const double im = body_y2_[i];
                body_y1_[i] = body_decay_[i] * (re * body_cos_[i] - im * body_sin_[i]);
                body_y2_[i] = body_decay_[i] * (re * body_sin_[i] + im * body_cos_[i]);
                mix += body_y1_[i] * 0.5;
            }

            // Kettle Helmholtz resonator, two-way: the cavity pressure is
            // driven by the volume the head displaces and pushes back on the
            // same modes, so it can pull their partials. At low frequency this
            // reduces to the air spring of strength kettle_k_.
            double kettle_out = 0.0;
            if (kettle_amt_ > 0.0) {
                double volume = 0.0;
                for (int i = 0; i < kModeN; ++i)
                    volume += kettle_vol_[i] * (y1_[i] + y1b_[i]);

                kettle_pv_ += (-kettle_w_ * kettle_w_ * kettle_p_ -
                               kettle_gamma_ * kettle_pv_ + kettle_K_ * volume) *
                              inv_sample_rate_;
                kettle_p_ += kettle_pv_ * inv_sample_rate_;

                for (int i = 0; i < kModeN; ++i) {
                    const double w = kTwoPi * std::max(1e-3, freq_[i] * bend_);
                    y2_[i] -= kettle_vol_[i] * kettle_p_ / w * inv_sample_rate_ * 0.1;
                }
                kettle_out = kettle_p_ / (kettle_w_ * kettle_w_) * kettle_amt_ * 0.2;
            }

            if (choke_gain_ != choke_target_)
                choke_gain_ += (choke_target_ - choke_gain_) * choke_coeff_;

            double beater = 0.0;
            if (beater_env_ > 1e-5) {
                const double n = rng.uniform();
                beater_lp_ += (n - beater_lp_) * beater_lp_coeff_;
                beater = (0.65 * beater_lp_ + 0.35 * (n - beater_lp_)) * beater_env_;
                beater_env_ *= beater_decay_;
            } else {
                beater_env_ = 0.0;
            }

            double wires = 0.0;
            const double wire_amt = params_[static_cast<int>(ParamId::Wires)];
            if (wire_amt > 0.0) {
                const double drive = std::fabs(mix);
                wire_env_ = drive > wire_env_ ? drive : wire_env_ * 0.9995;
                Rng wr;
                wr.s = wire_state_;
                const double noise = wr.uniform();
                wire_state_ = wr.s;
                wire_hp_ += (noise - wire_hp_) * 0.5;
                wire_bp_ += (wire_hp_ - wire_bp_) * 0.35;
                wires = (wire_hp_ - wire_bp_) * wire_env_ * wire_amt * 6.0;
            }

            const double x = mix * choke_gain_ + beater + wires + kettle_out;
            const double y = x - dc_x1_ + 0.995 * dc_y1_;
            dc_x1_ = x;
            dc_y1_ = y;

            out[done + s] = static_cast<float>(y * gain);
        }

        done += chunk;
    }
    noise_state_ = rng.s;

    Snapshot staging;
    double energy_sq = 0.0;
    for (int i = 0; i < kModeN; ++i) {
        const double re_sum = y1_[i] + y1b_[i];
        const double im_sum = y2_[i] + y2b_[i];
        staging.amplitude[i] = static_cast<float>(re_sum);
        staging.envelope[i] =
            static_cast<float>(std::sqrt(re_sum * re_sum + im_sum * im_sum));
        staging.phase_sign[i] = (amp_[i] < 0.0f) ? -1.0f : 1.0f;
        staging.mode_angle[i] = static_cast<float>(mode_angle_[i]);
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
        if (s0 & 1u) continue;
        std::atomic_thread_fence(std::memory_order_acquire);
        Snapshot copy = snap_;
        std::atomic_thread_fence(std::memory_order_acquire);
        if (seq_.load(std::memory_order_relaxed) == s0) {
            last_good_ = copy;
            out = copy;
            return;
        }
    }
    out = last_good_;
}

}
