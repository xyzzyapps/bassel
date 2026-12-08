// Synth behaviour tests: stability, tuning accuracy, decay, and strike response.
#include "core/membrane.hpp"
#include "core/params.hpp"
#include "core/synth.hpp"

#include <cmath>
#include <cstdio>
#include <vector>

using namespace bassel::core;

namespace {

constexpr double kPi = 3.14159265358979323846;

int g_fails = 0;

void check(bool ok, const char *what, double detail = 0.0)
{
    if (!ok) {
        ++g_fails;
        std::printf("  FAIL %s (%.6g)\n", what, detail);
    } else {
        std::printf("  ok   %s\n", what);
    }
}

// Goertzel magnitude of `freq` in `x`.
double goertzel(const std::vector<float> &x, double freq, double sr)
{
    const double w = 2.0 * kPi * freq / sr;
    const double c = 2.0 * std::cos(w);
    double s0 = 0.0, s1 = 0.0, s2 = 0.0;
    for (float v : x) {
        s0 = v + c * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    const double re = s1 - s2 * std::cos(w);
    const double im = s2 * std::sin(w);
    return std::sqrt(re * re + im * im);
}

// Fine-grained peak search around an expected frequency: returns the offset in
// cents of the true spectral peak.
double peak_cents_off(const std::vector<float> &x, double expected, double sr)
{
    double best_f = expected;
    double best_m = -1.0;
    for (int i = -200; i <= 200; ++i) {
        const double f = expected * std::pow(2.0, (i * 0.02) / 12.0);
        const double m = goertzel(x, f, sr);
        if (m > best_m) {
            best_m = m;
            best_f = f;
        }
    }
    return 1200.0 * std::log2(best_f / expected);
}

std::vector<float> render(Synth &s, double seconds, double sr, std::size_t block = 256)
{
    const std::size_t total = static_cast<std::size_t>(seconds * sr);
    std::vector<float> out(total);
    std::size_t done = 0;
    while (done < total) {
        const std::size_t n = std::min(block, total - done);
        s.process(out.data() + done, static_cast<std::uint32_t>(n));
        done += n;
    }
    return out;
}

double peak_abs(const std::vector<float> &x)
{
    double m = 0.0;
    for (float v : x) m = std::max(m, static_cast<double>(std::fabs(v)));
    return m;
}

double rms_range(const std::vector<float> &x, std::size_t from, std::size_t to)
{
    double sum = 0.0;
    for (std::size_t i = from; i < to && i < x.size(); ++i) sum += static_cast<double>(x[i]) * x[i];
    return std::sqrt(sum / static_cast<double>(std::max<std::size_t>(1, to - from)));
}

} // namespace

int main()
{
    const double sr = 48000.0;

    std::printf("mode table\n");
    {
        const ModeTable &t = mode_table();
        check(t.ratio_min == 1.0, "fundamental ratio is 1", t.ratio_min);
        // The first three ratios of a circular membrane are 1, 1.593, 2.135
        // (j11/j01, j21/j01). These are the classic inharmonic partials.
        char buf[64];
        std::snprintf(buf, sizeof(buf), "second partial ~1.593 (got %.4f)", t.modes[1].ratio);
        check(std::fabs(t.modes[1].ratio - 1.5933) < 0.01, buf, t.modes[1].ratio);
        std::snprintf(buf, sizeof(buf), "third partial ~2.135 (got %.4f)", t.modes[2].ratio);
        check(std::fabs(t.modes[2].ratio - 2.1355) < 0.01, buf, t.modes[2].ratio);
        bool sorted = true;
        for (int i = 1; i < kModeCount; ++i)
            if (t.modes[i].ratio < t.modes[i - 1].ratio) sorted = false;
        check(sorted, "modes sorted by frequency");
    }

    std::printf("stability\n");
    {
        Synth s;
        s.set_sample_rate(sr);
        for (int tune : {30, 55, 110, 220}) {
            s.set_param(ParamId::Tune, tune);
            s.set_param(ParamId::Decay, 12.0);
            s.set_param(ParamId::Damping, 0.0);
            s.strike(1.0);
            const auto x = render(s, 10.0, sr);
            bool finite = true;
            for (float v : x) if (!std::isfinite(v)) finite = false;
            char buf[96];
            std::snprintf(buf, sizeof(buf), "%d Hz: finite over 10 s", tune);
            check(finite, buf);
            std::snprintf(buf, sizeof(buf), "%d Hz: output bounded (peak %.3f)", tune, peak_abs(x));
            check(peak_abs(x) < 4.0, buf, peak_abs(x));
        }
    }

    std::printf("silence\n");
    {
        Synth s;
        s.set_sample_rate(sr);
        const auto x = render(s, 0.5, sr);
        check(peak_abs(x) == 0.0, "no output before any strike", peak_abs(x));
    }

    std::printf("decay\n");
    {
        Synth s;
        s.set_sample_rate(sr);
        s.set_param(ParamId::Tune, 55);
        s.set_param(ParamId::Decay, 0.5);
        s.set_param(ParamId::Beater, 0.0);
        s.set_param(ParamId::PitchDrop, 0.0);
        s.strike(1.0);
        const auto x = render(s, 3.0, sr);
        const double early = rms_range(x, 0, 2400);
        const double late = rms_range(x, x.size() - 12000, x.size());
        check(late < early * 0.02, "decays below 2% of initial RMS", late / early);
    }

    std::printf("tuning accuracy\n");
    {
        // With no pitch drop the fundamental must land within a few cents.
        for (double hz : {41.20, 55.0, 82.41, 110.0}) {
            Synth s;
            s.set_sample_rate(sr);
            s.set_param(ParamId::Tune, hz);
            s.set_param(ParamId::Decay, 4.0);
            s.set_param(ParamId::Beater, 0.0);
            s.set_param(ParamId::PitchDrop, 0.0);
            s.set_param(ParamId::Damping, 0.0);
            s.strike(0.8);
            auto x = render(s, 2.0, sr);
            // Analyse the sustain, after the attack transient has settled.
            std::vector<float> tail(x.begin() + static_cast<long>(0.5 * sr), x.end());
            const double cents = peak_cents_off(tail, hz, sr);
            char buf[96];
            std::snprintf(buf, sizeof(buf), "%.2f Hz within 5 cents (%.2f)", hz, cents);
            check(std::fabs(cents) < 5.0, buf, cents);
        }
    }

    std::printf("velocity and strike position\n");
    {
        Synth s;
        s.set_sample_rate(sr);
        s.set_param(ParamId::PitchDrop, 0.0);
        s.strike(1.0);
        const double loud = peak_abs(render(s, 0.3, sr));
        s.reset();
        s.strike(0.25);
        const double quiet = peak_abs(render(s, 0.3, sr));
        check(loud > quiet * 2.0, "louder velocity gives more output", loud / quiet);

        // A centre strike excites only n=0 modes; a rim strike excites others.
        Synth centre;
        centre.set_sample_rate(sr);
        centre.set_param(ParamId::StrikeRadius, 0.0);
        centre.strike(1.0);
        render(centre, 0.1, sr);
        Snapshot sc{};
        centre.read_snapshot(sc);
        double centre_axial = 0.0;
        for (int i = 0; i < kModeCount; ++i)
            if (mode_table().modes[i].n == 0) centre_axial += std::fabs(sc.amplitude[i]);

        Synth rim;
        rim.set_sample_rate(sr);
        rim.set_param(ParamId::StrikeRadius, 0.9);
        rim.strike(1.0);
        render(rim, 0.1, sr);
        Snapshot sr2{};
        rim.read_snapshot(sr2);
        double rim_angular = 0.0;
        for (int i = 0; i < kModeCount; ++i)
            if (mode_table().modes[i].n > 0) rim_angular += std::fabs(sr2.amplitude[i]);

        check(centre_axial > 0.0, "centre strike excites axial modes", centre_axial);
        check(rim_angular > centre_axial * 0.05, "rim strike excites angular modes", rim_angular);
    }

    std::printf("choke\n");
    {
        Synth s;
        s.set_sample_rate(sr);
        s.set_param(ParamId::Decay, 8.0);
        s.set_param(ParamId::Beater, 0.0);
        s.strike(1.0);
        render(s, 0.2, sr);
        const double before = rms_range(render(s, 0.05, sr), 0, 2400);
        s.choke();
        render(s, 0.3, sr);
        const auto after_buf = render(s, 0.2, sr);
        const double after = rms_range(after_buf, 0, after_buf.size());
        check(after < before * 0.1, "choke silences the tail", after / before);
    }

    std::printf("stick azimuth\n");
    {
        // The stick angle must reach the snapshot, because the renderer draws the
        // lobes at the strike azimuth. It must NOT change the sound: rotating the
        // pattern does not move any mode's amplitude or frequency.
        Synth a;
        a.set_sample_rate(sr);
        a.set_param(ParamId::StickAzimuth, 0.0);
        a.strike(1.0);
        render(a, 0.05, sr);
        Snapshot sa{};
        a.read_snapshot(sa);

        Synth b;
        b.set_sample_rate(sr);
        b.set_param(ParamId::StickAzimuth, 180.0);
        b.strike(1.0);
        render(b, 0.05, sr);
        Snapshot sb{};
        b.read_snapshot(sb);

        check(std::fabs(sa.strike_phi) < 1e-6, "azimuth 0 gives phi 0", sa.strike_phi);
        check(std::fabs(sb.strike_phi - 3.14159265) < 1e-5, "azimuth 180 gives phi pi",
              sb.strike_phi);

        // Identical modes and energy: only the phase of the pattern differs.
        bool same_modes = true;
        for (int i = 0; i < kModeCount; ++i)
            if (std::fabs(sa.amplitude[i] - sb.amplitude[i]) > 1e-6f) same_modes = false;
        check(same_modes, "azimuth does not change modal amplitudes");
        check(std::fabs(sa.energy - sb.energy) < 1e-4f, "azimuth does not change energy",
              sa.energy - sb.energy);
    }

    std::printf("stick height and tilt\n");
    {
        // These are presentation-only. Changing them must leave the audio path
        // bit-identical, otherwise a cosmetic control would alter the sound.
        auto render_with = [&](double height, double tilt) {
            Synth s;
            s.set_sample_rate(sr);
            s.set_param(ParamId::Beater, 0.0);
            s.set_param(ParamId::PitchDrop, 0.0);
            s.set_param(ParamId::StickHeight, height);
            s.set_param(ParamId::StickTilt, tilt);
            s.strike(1.0);
            return render(s, 0.2, sr);
        };

        const auto base = render_with(0.55, 22.0);
        const auto raised = render_with(1.0, 22.0);
        const auto tilted = render_with(0.55, 75.0);

        bool same_h = base.size() == raised.size();
        bool same_t = base.size() == tilted.size();
        for (std::size_t i = 0; i < base.size() && same_h && same_t; ++i) {
            if (base[i] != raised[i]) same_h = false;
            if (base[i] != tilted[i]) same_t = false;
        }
        check(same_h, "stick height does not affect audio");
        check(same_t, "stick tilt does not affect audio");
    }

    std::printf("snapshot\n");
    {
        Synth s;
        s.set_sample_rate(sr);
        Snapshot snap{};
        s.read_snapshot(snap);
        check(snap.energy == 0.0f, "silent snapshot at rest", snap.energy);
        s.strike(1.0);
        render(s, 0.05, sr);
        s.read_snapshot(snap);
        check(snap.energy > 0.0f, "snapshot energy after strike", snap.energy);
        check(snap.strike_count == 1, "strike count tracked", snap.strike_count);

        // Energy must fall monotonically over the tail.
        float prev = snap.energy;
        bool monotone = true;
        for (int i = 0; i < 20; ++i) {
            render(s, 0.05, sr);
            s.read_snapshot(snap);
            if (snap.energy > prev * 1.001f) monotone = false;
            prev = snap.energy;
        }
        check(monotone, "snapshot energy decays monotonically");
    }

    std::printf("sample rates\n");
    {
        for (double rate : {44100.0, 48000.0, 96000.0, 192000.0}) {
            Synth s;
            s.set_sample_rate(rate);
            s.set_param(ParamId::Tune, 110.0);
            s.set_param(ParamId::PitchDrop, 0.0);
            s.set_param(ParamId::Beater, 0.0);
            s.strike(1.0);
            auto x = render(s, 1.0, rate);
            std::vector<float> tail(x.begin() + static_cast<long>(0.3 * rate), x.end());
            const double cents = peak_cents_off(tail, 110.0, rate);
            char buf[96];
            std::snprintf(buf, sizeof(buf), "%g Hz within 5 cents (%.2f)", rate, cents);
            check(std::fabs(cents) < 5.0, buf, cents);
        }
    }

    std::printf("\n%s (%d failures)\n", g_fails == 0 ? "ALL PASS" : "FAILURES", g_fails);
    return g_fails == 0 ? 0 : 1;
}
