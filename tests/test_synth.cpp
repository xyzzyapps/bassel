#include "core/membrane.hpp"
#include "core/params.hpp"
#include "core/presets.hpp"
#include "core/synth.hpp"

#include <chrono>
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

constexpr int kBandCount = 24;
constexpr double kFingerprint[13][kBandCount] = {
    {-37.171, -34.144, -31.035, -27.525, -23.382, -17.197, 0.000, -18.522, -28.996, -13.004, -28.774, -16.731, -32.939, -32.194, -37.764, -31.459, -35.787, -47.792, -40.152, -43.119, -41.771, -52.974, -47.337, -37.040},
    {-32.680, -31.548, -28.339, 0.000, -12.459, -24.621, -12.638, -14.466, -22.334, -20.592, -17.793, -27.216, -24.538, -42.012, -35.460, -37.893, -42.382, -50.141, -46.051, -48.663, -47.747, -61.164, -52.822, -44.286},
    {-40.108, -40.248, -38.354, -32.376, -30.079, -22.039, -17.114, -30.129, 0.000, -29.485, -21.162, -32.257, -23.930, -36.813, -26.946, -30.552, -37.559, -37.424, -34.076, -36.040, -26.807, -28.570, -32.295, -49.021},
    {-45.101, -42.598, -39.853, -36.779, -33.676, -30.094, -25.029, 0.000, -15.452, -25.028, -34.646, -27.252, -41.309, -27.243, -30.752, -40.159, -32.093, -47.014, -40.324, -47.524, -43.652, -52.844, -48.203, -41.239},
    {-31.211, -28.148, -24.675, -20.364, -13.934, 0.000, -14.623, -22.503, -33.981, -18.928, -24.676, -19.552, -26.419, -31.458, -27.085, -27.388, -36.188, -34.898, -34.374, -38.785, -25.838, -26.386, -31.183, -40.844},
    {-21.484, -16.780, -6.669, 0.000, -12.430, -3.984, -13.652, -14.084, -12.127, -21.745, -21.742, -21.500, -22.241, -29.836, -32.890, -27.572, -36.497, -39.474, -34.437, -42.337, -28.037, -29.493, -33.500, -33.818},
    {-29.395, -30.115, -27.001, -24.691, -21.946, -18.898, -13.523, -9.470, 0.000, -6.481, -18.195, -10.950, -8.526, -12.978, -16.960, -14.983, -20.434, -15.059, -20.518, -36.534, -8.920, -12.356, -17.680, -19.198},
    {-39.398, -35.902, -31.910, -26.522, 0.000, -20.214, -29.768, -45.321, -27.134, -38.965, -32.699, -27.000, -34.499, -41.595, -41.673, -40.758, -47.452, -66.050, -49.139, -52.611, -50.496, -57.010, -56.510, -44.111},
    {-25.274, -16.413, -9.254, 0.000, -14.267, -5.916, -5.017, -17.601, -16.699, -18.130, -7.337, -22.178, -23.772, -27.765, -30.124, -31.385, -34.778, -38.601, -37.820, -39.988, -40.787, -48.221, -45.737, -40.760},
    {-15.022, 0.000, -13.264, -6.553, -12.798, -13.904, -17.591, -17.749, -25.932, -22.024, -22.931, -24.452, -26.627, -31.182, -33.531, -32.688, -37.689, -47.774, -40.034, -42.823, -41.579, -53.146, -47.066, -37.032},
    {-38.016, -38.694, -35.590, -32.867, -29.726, -26.804, -18.180, 0.000, -21.608, -10.415, -28.845, -26.004, -21.043, -40.318, -20.789, -26.111, -25.070, -20.369, -29.240, -34.244, -15.717, -18.648, -25.263, -22.791},
    {-38.379, -34.970, -31.105, -25.949, 0.000, -21.852, -12.577, -29.918, -25.857, -24.961, -32.525, -30.233, -36.167, -37.312, -40.804, -40.276, -45.543, -56.959, -47.968, -50.901, -49.429, -60.004, -54.993, -44.482},
    {-21.373, -18.055, -12.112, 0.000, -15.584, -31.989, -17.615, -10.237, -9.247, -18.764, -15.242, -24.607, -21.051, -27.760, -30.449, -26.564, -34.712, -33.451, -31.729, -41.838, -24.506, -26.965, -29.285, -40.556},
};

}

int main()
{
    const double sr = 48000.0;

    std::printf("mode table\n");
    {
        const ModeTable &t = mode_table();
        check(t.ratio_min == 1.0, "fundamental ratio is 1", t.ratio_min);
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

        bool angles_match = true;
        for (int i = 0; i < kModeCount; ++i) {
            const double want = mode_table().modes[i].n * sb.strike_phi;
            if (std::fabs(sb.mode_angle[i] - want) > 1e-4) angles_match = false;
        }
        check(angles_match, "snapshot carries the per-mode angular phase");

        bool same_modes = true;
        for (int i = 0; i < kModeCount; ++i)
            if (std::fabs(sa.amplitude[i] - sb.amplitude[i]) > 1e-6f) same_modes = false;
        check(same_modes, "azimuth does not change modal amplitudes");
        check(std::fabs(sa.energy - sb.energy) < 1e-4f, "azimuth does not change energy",
              sa.energy - sb.energy);
    }

    std::printf("stick height and tilt\n");
    {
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

    std::printf("snare wires\n");
    {
        auto render_wires = [&](double wires) {
            Synth s;
            s.set_sample_rate(sr);
            s.set_param(ParamId::PitchDrop, 0.0);
            s.set_param(ParamId::Wires, wires);
            s.strike(1.0);
            return render(s, 0.5, sr);
        };
        const auto dry = render_wires(0.0);
        const auto wet = render_wires(0.8);
        bool different = false;
        bool finite = true;
        for (std::size_t i = 0; i < wet.size(); ++i) {
            if (dry[i] != wet[i]) different = true;
            if (!std::isfinite(wet[i])) finite = false;
        }
        check(different, "wires change the sound");
        check(finite, "wires stay finite");
        check(peak_abs(wet) < 4.0, "wires stay bounded", peak_abs(wet));
    }

    std::printf("second head\n");
    {
        auto render_head = [&](double coupling, double pitch) {
            Synth s;
            s.set_sample_rate(sr);
            s.set_param(ParamId::PitchDrop, 0.0);
            s.set_param(ParamId::Coupling, coupling);
            s.set_param(ParamId::Head2Pitch, pitch);
            s.strike(1.0);
            return render(s, 0.5, sr);
        };
        const auto plain = render_head(0.0, -12.0);
        const auto silent = render_head(0.0, 7.0);
        bool identical = plain.size() == silent.size();
        for (std::size_t i = 0; i < plain.size() && identical; ++i)
            if (plain[i] != silent[i]) identical = false;
        check(identical, "the second head is silent without coupling");

        const auto coupled = render_head(0.6, -12.0);
        bool different = false;
        bool finite = true;
        for (std::size_t i = 0; i < coupled.size(); ++i) {
            if (coupled[i] != plain[i]) different = true;
            if (!std::isfinite(coupled[i])) finite = false;
        }
        check(different, "coupling changes the sound");
        check(finite, "coupled output stays finite");
        check(peak_abs(coupled) < 4.0, "coupled output stays bounded", peak_abs(coupled));
    }

    std::printf("kettle coupling\n");
    {
        auto render_kettle = [&](double kettle) {
            Synth s;
            s.set_sample_rate(sr);
            s.set_param(ParamId::PitchDrop, 0.0);
            s.set_param(ParamId::Kettle, kettle);
            s.strike(1.0);
            return render(s, 1.0, sr);
        };
        const auto dry = render_kettle(0.0);
        const auto wet = render_kettle(0.9);
        bool different = false;
        bool finite = true;
        for (std::size_t i = 0; i < wet.size(); ++i) {
            if (dry[i] != wet[i]) different = true;
            if (!std::isfinite(wet[i])) finite = false;
        }
        check(different, "kettle coupling changes the sound");
        check(finite, "kettle coupling stays finite");
        check(peak_abs(wet) < 4.0, "kettle coupling stays bounded", peak_abs(wet));

        for (double hz : {30.0, 400.0}) {
            Synth s;
            s.set_sample_rate(sr);
            s.set_param(ParamId::Tune, hz);
            s.set_param(ParamId::Kettle, 1.0);
            s.set_param(ParamId::PitchDrop, 0.0);
            s.strike(1.0);
            const auto x = render(s, 2.0, sr);
            bool ok = true;
            for (float v : x)
                if (!std::isfinite(v)) ok = false;
            char buf[96];
            std::snprintf(buf, sizeof(buf), "kettle stays stable at %.0f Hz", hz);
            check(ok && peak_abs(x) < 4.0, buf, peak_abs(x));
        }
    }

    std::printf("vessel body\n");
    {
        auto render_body = [&](double body) {
            Synth s;
            s.set_sample_rate(sr);
            s.set_param(ParamId::PitchDrop, 0.0);
            s.set_param(ParamId::Body, body);
            s.strike(1.0);
            return render(s, 0.5, sr);
        };
        const auto dry = render_body(0.0);
        const auto wet = render_body(0.8);
        bool different = false;
        bool finite = true;
        for (std::size_t i = 0; i < wet.size(); ++i) {
            if (dry[i] != wet[i]) different = true;
            if (!std::isfinite(wet[i])) finite = false;
        }
        check(different, "body resonators change the sound");
        check(finite, "body resonators stay finite");
        check(peak_abs(wet) < 4.0, "body resonators stay bounded", peak_abs(wet));
    }

    std::printf("second stick\n");
    {
        auto render_two = [&](double level) {
            Synth s;
            s.set_sample_rate(sr);
            s.set_param(ParamId::PitchDrop, 0.0);
            s.set_param(ParamId::Stick2Level, level);
            s.set_param(ParamId::Stick2Radius, 0.7);
            s.set_param(ParamId::Stick2Azimuth, 40.0);
            s.strike(1.0);
            return render(s, 0.3, sr);
        };
        const auto one = render_two(0.0);
        const auto two = render_two(0.8);
        bool different = false;
        bool finite = true;
        for (std::size_t i = 0; i < two.size(); ++i) {
            if (one[i] != two[i]) different = true;
            if (!std::isfinite(two[i])) finite = false;
        }
        check(different, "second stick changes the sound");
        check(finite, "second stick stays finite");
        check(peak_abs(two) < 4.0, "second stick stays bounded", peak_abs(two));

        auto render_two_vel = [&](double velocity) {
            Synth s;
            s.set_sample_rate(sr);
            s.set_param(ParamId::PitchDrop, 0.0);
            s.set_param(ParamId::Stick2Level, 0.8);
            s.set_param(ParamId::Stick2Velocity, velocity);
            s.set_param(ParamId::Stick2Radius, 0.7);
            s.set_param(ParamId::Stick2Azimuth, 40.0);
            s.strike(1.0);
            return render(s, 0.3, sr);
        };
        const auto v0 = render_two_vel(0.0);
        const auto v1 = render_two_vel(1.0);
        bool same_as_one = v0.size() == one.size();
        bool vel_changes = false;
        for (std::size_t i = 0; i < v0.size(); ++i) {
            if (v0[i] != one[i]) same_as_one = false;
            if (v0[i] != v1[i]) vel_changes = true;
        }
        check(same_as_one, "zero second-stick velocity is the one-stick sound");
        check(vel_changes, "second-stick velocity changes the sound");
    }

    std::printf("palm pressure\n");
    {
        auto render_press = [&](double pressure) {
            Synth s;
            s.set_sample_rate(sr);
            s.set_param(ParamId::PitchDrop, 0.0);
            s.set_param(ParamId::Decay, 2.0);
            s.set_param(ParamId::Pressure, pressure);
            s.strike(1.0);
            return render(s, 0.6, sr);
        };
        const auto dry = render_press(0.0);
        const auto pressed = render_press(1.0);
        std::vector<float> dtail(dry.begin() + 2400, dry.begin() + 12000);
        std::vector<float> ptail(pressed.begin() + 2400, pressed.begin() + 12000);
        const double dcents = peak_cents_off(dtail, 55.0, sr);
        const double pcents = peak_cents_off(ptail, 55.0, sr);
        check(pcents < dcents - 10.0, "pressure lowers the pitch", pcents - dcents);
        check(peak_abs(pressed) < 4.0, "pressure stays bounded", peak_abs(pressed));
    }

    std::printf("second-head loading\n");
    {
        auto render_h2 = [&](double radius, double density) {
            Synth s;
            s.set_sample_rate(sr);
            s.set_param(ParamId::PitchDrop, 0.0);
            s.set_param(ParamId::Coupling, 0.6);
            s.set_param(ParamId::Head2LoadRadius, radius);
            s.set_param(ParamId::Head2LoadDensity, density);
            s.solve_loading();
            s.strike(1.0);
            return render(s, 0.5, sr);
        };
        const auto plain = render_h2(0.0, 1.0);
        const auto loaded = render_h2(0.5, 40.0);
        bool different = false;
        bool finite = true;
        for (std::size_t i = 0; i < loaded.size(); ++i) {
            if (plain[i] != loaded[i]) different = true;
            if (!std::isfinite(loaded[i])) finite = false;
        }
        check(different, "second-head loading changes the sound");
        check(finite, "second-head loading stays finite");
        check(peak_abs(loaded) < 4.0, "second-head loading stays bounded", peak_abs(loaded));
    }

    std::printf("coupled stability sweep\n");
    {
        bool ok = true;
        for (double hz : {30.0, 110.0, 400.0}) {
            for (double amount : {0.5, 1.0}) {
                Synth s;
                s.set_sample_rate(sr);
                s.set_param(ParamId::Tune, hz);
                s.set_param(ParamId::Kettle, amount);
                s.set_param(ParamId::Bowl, 2.0);
                s.set_param(ParamId::Coupling, amount);
                s.set_param(ParamId::Stick2Level, 1.0);
                s.set_param(ParamId::PitchDrop, 0.0);
                s.solve_loading();
                s.strike(1.0);
                const auto x = render(s, 1.0, sr);
                for (float v : x)
                    if (!std::isfinite(v) || std::fabs(v) > 8.0f) ok = false;
            }
        }
        check(ok, "heads, kettle and body stay bounded across tunings");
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

    std::printf("preset baseline\n");
    {
        double band_hz[kBandCount];
        for (int b = 0; b < kBandCount; ++b)
            band_hz[b] = 40.0 * std::pow(200.0, static_cast<double>(b) / (kBandCount - 1));

        const ParamId ids[] = {ParamId::Tune,       ParamId::Decay,        ParamId::Damping,
                               ParamId::Beater,     ParamId::PitchDrop,    ParamId::StrikeRadius,
                               ParamId::LoadRadius, ParamId::LoadDensity,  ParamId::Gain,
                               ParamId::Wires,      ParamId::Kettle,       ParamId::Coupling,
                               ParamId::Head2Pitch, ParamId::Body};
        const int n_presets = std::min(preset_count(), 13);
        for (int p = 0; p < n_presets; ++p) {
            const Preset &pr = presets()[p];
            const double values[] = {pr.tune_hz,       pr.decay_s,       pr.damping,
                                     pr.beater,       pr.pitch_drop_st, pr.strike_radius,
                                     pr.load_radius,  pr.load_density,  pr.gain_db,
                                     pr.wires,        pr.kettle,        pr.coupling,
                                     pr.head2_pitch,  pr.body};
            Synth s;
            s.set_sample_rate(sr);
            for (int i = 0; i < 14; ++i) s.set_param(ids[i], values[i]);
            s.solve_loading();
            s.strike(0.8);
            const auto x = render(s, 1.0, sr);

            double row[kBandCount];
            double loudest = -1e9;
            for (int b = 0; b < kBandCount; ++b) {
                row[b] = 20.0 * std::log10(goertzel(x, band_hz[b], sr) + 1e-9);
                if (row[b] > loudest) loudest = row[b];
            }
            double dist = 0.0;
            for (int b = 0; b < kBandCount; ++b)
                dist += std::fabs((row[b] - loudest) - kFingerprint[p][b]);

            std::printf("    {");
            for (int b = 0; b < kBandCount; ++b)
                std::printf("%.3f%s", row[b] - loudest, b + 1 < kBandCount ? ", " : "");
            std::printf("}, // %s\n", pr.name);

            char buf[96];
            std::snprintf(buf, sizeof(buf), "%s matches its baseline", pr.name);
            check(dist < 2.0, buf, dist);
        }
    }

    std::printf("real-time deadline\n");
    {
        using clock = std::chrono::steady_clock;
        Synth s;
        s.set_sample_rate(sr);
        s.set_param(ParamId::Decay, 4.0);
        s.strike(1.0);
        float block[128];
        s.process(block, 128);

        const int blocks = 200;
        const auto t0 = clock::now();
        for (int i = 0; i < blocks; ++i) s.process(block, 128);
        const double ms =
            std::chrono::duration<double, std::milli>(clock::now() - t0).count() / blocks;
        const double budget = 128.0 / sr * 1000.0;
        char buf[96];
        std::snprintf(buf, sizeof(buf), "steady 128-frame block within budget (%.3f of %.3f ms)",
                      ms, budget);
        check(ms < budget, buf, ms);

        s.set_param(ParamId::LoadRadius, 0.37);
        s.set_param(ParamId::LoadDensity, 60.0);
        const auto t1 = clock::now();
        s.process(block, 128);
        const double adopt_ms = std::chrono::duration<double, std::milli>(clock::now() - t1).count();
        std::snprintf(buf, sizeof(buf),
                      "loading change stays within the block budget (%.3f of %.3f ms)", adopt_ms,
                      budget);
        check(adopt_ms < budget, buf, adopt_ms);

        const auto t2 = clock::now();
        s.solve_loading();
        const double solve_ms = std::chrono::duration<double, std::milli>(clock::now() - t2).count();
        std::snprintf(buf, sizeof(buf), "off-thread solve completes (%.1f ms)", solve_ms);
        check(solve_ms < 500.0, buf, solve_ms);
        s.process(block, 128);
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
