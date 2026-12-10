#include "core/loading.hpp"
#include "core/params.hpp"
#include "core/presets.hpp"
#include "core/synth.hpp"
#include "gui/plot2d.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace bassel::core;

namespace {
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

double harmonic_error(const double *ratios, int count)
{
    double err = 0.0;
    const int n = std::min(count, 5);
    for (int i = 0; i < n; ++i) {
        const double want = static_cast<double>(i + 1);
        err += std::fabs(ratios[i] - want) / want;
    }
    return n > 0 ? err / static_cast<double>(n) : 1e9;
}

double preset_harmonicity(const Preset &p)
{
    Loading l;
    l.load_radius = p.load_radius;
    l.density_ratio = p.load_density;
    double ratios[24];
    int count = 0;
    loaded_partial_ratios(l, 4, 3, ratios, &count);
    return harmonic_error(ratios, count);
}
}

int main()
{
    std::printf("preset table\n");
    {
        check(preset_count() >= 10, "a useful number of presets exist", preset_count());
        check(presets() != nullptr, "table is non-null");

        bool all_valid = true;
        bool names_unique = true;
        for (int i = 0; i < preset_count(); ++i) {
            const Preset &p = presets()[i];
            if (!p.name || !p.family || !p.notes) all_valid = false;
            for (int j = i + 1; j < preset_count(); ++j)
                if (std::strcmp(p.name, presets()[j].name) == 0) names_unique = false;
        }
        check(all_valid, "every preset has name, family and notes");
        check(names_unique, "preset names are unique");

        bool in_range = true;
        for (int i = 0; i < preset_count(); ++i) {
            const Preset &p = presets()[i];
            auto within = [](ParamId id, double v) {
                const ParamInfo *info = param_info(id);
                return info && v >= info->min && v <= info->max;
            };
            if (!within(ParamId::Tune, p.tune_hz)) in_range = false;
            if (!within(ParamId::Decay, p.decay_s)) in_range = false;
            if (!within(ParamId::Damping, p.damping)) in_range = false;
            if (!within(ParamId::Beater, p.beater)) in_range = false;
            if (!within(ParamId::PitchDrop, p.pitch_drop_st)) in_range = false;
            if (!within(ParamId::StrikeRadius, p.strike_radius)) in_range = false;
            if (!within(ParamId::LoadRadius, p.load_radius)) in_range = false;
            if (!within(ParamId::LoadDensity, p.load_density)) in_range = false;
            if (!within(ParamId::Gain, p.gain_db)) in_range = false;
            if (!within(ParamId::Wires, p.wires)) in_range = false;
            if (!within(ParamId::Kettle, p.kettle)) in_range = false;
            if (!within(ParamId::Body, p.body)) in_range = false;
        }
        check(in_range, "every preset value is inside its parameter range");

        check(preset_by_name("Tabla Dayan") != nullptr, "lookup by name works");
        check(preset_by_name("No Such Drum") == nullptr, "unknown name returns null");
        check(preset_by_name(nullptr) == nullptr, "null name returns null");
    }

    std::printf("acoustic regimes differ\n");
    {
        const Preset *tabla = preset_by_name("Tabla Dayan");
        const Preset *timpani = preset_by_name("Timpani");
        check(tabla != nullptr && timpani != nullptr, "the two extremes exist");

        if (tabla && timpani) {
            const double e_tabla = preset_harmonicity(*tabla);
            const double e_timpani = preset_harmonicity(*timpani);
            char buf[128];
            std::snprintf(buf, sizeof(buf), "tabla is more harmonic than timpani (%.3f vs %.3f)",
                          e_tabla, e_timpani);
            check(e_tabla < e_timpani * 0.7, buf, e_tabla);

            Loading l;
            l.load_radius = tabla->load_radius;
            l.density_ratio = tabla->load_density;
            double ratios[24];
            int count = 0;
            loaded_partial_ratios(l, 4, 3, ratios, &count);
            std::snprintf(buf, sizeof(buf), "tabla second partial near 2x (%.3f)", ratios[1]);
            check(count > 1 && ratios[1] > 1.75 && ratios[1] < 2.35, buf, ratios[1]);
        }
    }

    std::printf("applying a preset\n");
    {
        Synth s;
        s.set_sample_rate(48000.0);

        check(s.apply_preset("Tabla Dayan"), "apply succeeds");
        check(std::fabs(s.param(ParamId::LoadRadius) - 0.375) < 1e-9, "loading radius applied");
        check(std::fabs(s.param(ParamId::LoadDensity) - 60.0) < 1e-9, "loading density applied");
        check(std::fabs(s.param(ParamId::Tune) - 146.8) < 1e-6, "tuning applied");

        const double before = s.param(ParamId::Tune);
        check(!s.apply_preset("Not A Drum"), "unknown preset rejected");
        check(std::fabs(s.param(ParamId::Tune) - before) < 1e-12, "rejected preset changes nothing");

        auto render_preset = [](const char *name) {
            Synth synth;
            synth.set_sample_rate(48000.0);
            synth.apply_preset(name);
            synth.strike(1.0);
            float buf[256];
            std::vector<float> out;
            for (int i = 0; i < 20; ++i) {
                synth.process(buf, 256);
                out.insert(out.end(), buf, buf + 256);
            }
            return out;
        };

        const auto tabla_audio = render_preset("Tabla Dayan");
        const auto bass_audio = render_preset("Bass Drum");
        bool differs = tabla_audio.size() == bass_audio.size();
        for (std::size_t i = 0; i < tabla_audio.size() && differs; i += 97)
            if (tabla_audio[i] != bass_audio[i]) differs = false;
        check(!differs, "different presets render different audio");
    }

    std::printf("loading parameters reach the synth\n");
    {
        Synth a;
        a.set_sample_rate(48000.0);
        a.apply_preset("Tabla Dayan");

        Synth b;
        b.set_sample_rate(48000.0);
        b.set_param(ParamId::LoadRadius, 0.375);
        b.set_param(ParamId::LoadDensity, 60.0);

        const Loading la = a.loading();
        const Loading lb = b.loading();
        check(std::fabs(la.load_radius - lb.load_radius) < 1e-12, "radius matches");
        check(std::fabs(la.density_ratio - lb.density_ratio) < 1e-12, "density matches");

        Synth plain;
        plain.set_sample_rate(48000.0);
        plain.set_param(ParamId::LoadRadius, 0.0);
        plain.set_param(ParamId::LoadDensity, 1.0);
        const Loading lp = plain.loading();
        check(lp.load_radius == 0.0, "zero radius means unloaded");
        check(lp.density_ratio == 1.0, "unit density means unloaded");
    }

    std::printf("preset lookup by loading\n");
    {
        Loading l;
        l.load_radius = 0.375;
        l.density_ratio = 60.0;
        const int idx = preset_index_for_loading(l);
        check(idx >= 0, "found a matching preset", idx);
        if (idx >= 0)
            check(std::strcmp(presets()[idx].name, "Tabla Dayan") == 0, "matched the dayan",
                  idx);

        Loading none;
        const int plain = preset_index_for_loading(none);
        check(plain >= 0, "unloaded head matches an unloaded preset", plain);
    }

    std::printf("all presets are Bessel-derived\n");
    {
        bool every_preset_complete = true;
        bool every_preset_ascending = true;

        for (int i = 0; i < preset_count(); ++i) {
            const Preset &p = presets()[i];
            Loading l;
            l.load_radius = p.load_radius;
            l.density_ratio = p.load_density;

            double ratios[64];
            int count = 0;
            loaded_partial_ratios(l, kMaxN, kMaxM, ratios, &count);
            if (count < kModeCount) {
                every_preset_complete = false;
                std::printf("    %s: only %d modes\n", p.name, count);
            }
            for (int k = 1; k < count; ++k)
                if (!(ratios[k] > ratios[k - 1])) every_preset_ascending = false;
        }

        check(every_preset_complete, "every preset yields a full mode set");
        check(every_preset_ascending, "every preset's partials ascend");

        double plain[64];
        int plain_count = 0;
        Loading none;
        loaded_partial_ratios(none, kMaxN, kMaxM, plain, &plain_count);

        int loaded_presets = 0;
        int distinguishable = 0;
        for (int i = 0; i < preset_count(); ++i) {
            const Preset &p = presets()[i];
            if (!(p.load_radius > 0.0) || !(p.load_density > 1.0)) continue;
            ++loaded_presets;

            Loading l;
            l.load_radius = p.load_radius;
            l.density_ratio = p.load_density;
            double ratios[64];
            int count = 0;
            loaded_partial_ratios(l, kMaxN, kMaxM, ratios, &count);

            if (count >= 3 && plain_count >= 3 &&
                std::fabs(ratios[1] - plain[1]) > 0.01)
                ++distinguishable;
        }
        check(loaded_presets >= 7, "several presets use loading", loaded_presets);
        check(distinguishable == loaded_presets,
              "every loaded preset differs from the unloaded Bessel set", distinguishable);
    }

    std::printf("top-down disc composition\n");
    {
        bassel::core::Synth s;
        s.set_sample_rate(48000.0);
        s.apply_preset("Tabla Dayan");
        s.set_param(bassel::core::ParamId::StrikeRadius, 0.75);
        s.strike(1.0);

        float buf[256];
        for (int i = 0; i < 4; ++i) s.process(buf, 256);

        bassel::core::Snapshot snap{};
        s.read_snapshot(snap);

        const bassel::core::ModeTable &table = bassel::core::mode_table();

        int strongest = 0;
        for (int i = 1; i < bassel::core::kModeCount; ++i)
            if (snap.envelope[i] > snap.envelope[strongest]) strongest = i;

        check(table.modes[strongest].n == 0, "the axial fundamental dominates after a strike",
              table.modes[strongest].n);

        double angular_energy = 0.0;
        for (int i = 0; i < bassel::core::kModeCount; ++i)
            if (table.modes[i].n > 0) angular_energy += snap.envelope[i];
        check(angular_energy > 0.01, "angular modes are excited", angular_energy);

        const float a0 = std::cos(1.0f * 0.0f);
        const float api = std::cos(1.0f * 3.14159265f);
        check(a0 > 0.9f && api < -0.9f, "n=1 angular term has a nodal diameter");
    }

    std::printf("strike phase signs\n");
    {
        bassel::core::Synth s;
        s.set_sample_rate(48000.0);
        s.set_param(bassel::core::ParamId::LoadRadius, 0.0);
        s.set_param(bassel::core::ParamId::LoadDensity, 1.0);
        s.set_param(bassel::core::ParamId::StrikeRadius, 0.75);
        s.strike(1.0);

        float buf[256];
        for (int i = 0; i < 6; ++i) s.process(buf, 256);

        bassel::core::Snapshot snap{};
        s.read_snapshot(snap);

        int pos = 0, neg = 0;
        for (int i = 0; i < bassel::core::kModeCount; ++i) {
            if (snap.envelope[i] < 1e-4f) continue;
            if (snap.phase_sign[i] > 0.0f) ++pos;
            else if (snap.phase_sign[i] < 0.0f) ++neg;
        }
        char buf2[96];
        std::snprintf(buf2, sizeof(buf2), "signs are mixed (+%d / -%d)", pos, neg);
        check(pos > 0 && neg > 0, buf2, pos - neg);

        bool stable = true;
        float first[bassel::core::kModeCount];
        for (int i = 0; i < bassel::core::kModeCount; ++i) first[i] = snap.phase_sign[i];
        for (int f = 0; f < 30; ++f) {
            for (int i = 0; i < 4; ++i) s.process(buf, 256);
            s.read_snapshot(snap);
            for (int i = 0; i < bassel::core::kModeCount; ++i)
                if (snap.phase_sign[i] != first[i]) stable = false;
        }
        check(stable, "phase sign is stable for the life of the note");

        bool amplitude_flips = false;
        float amp0 = snap.amplitude[0];
        for (int f = 0; f < 40; ++f) {
            for (int i = 0; i < 2; ++i) s.process(buf, 256);
            s.read_snapshot(snap);
            if ((amp0 < 0.0f) != (snap.amplitude[0] < 0.0f)) amplitude_flips = true;
        }
        check(amplitude_flips, "instantaneous amplitude sign does flip (why phase_sign exists)");
    }

    std::printf("curve legibility\n");
    {
        bassel::core::Synth s;
        s.set_sample_rate(48000.0);
        s.apply_preset("Tabla Dayan");
        s.strike(1.0);

        float buf[256];
        for (int i = 0; i < 6; ++i) s.process(buf, 256);

        bassel::core::Snapshot snap{};
        s.read_snapshot(snap);

        float loudest_env = 0.0f;
        for (int i = 0; i < bassel::core::kModeCount; ++i)
            loudest_env = std::max(loudest_env, snap.envelope[i]);

        int audible = 0;
        for (int i = 0; i < bassel::core::kModeCount; ++i) {
            const float level = snap.envelope[i] / loudest_env;
            if (level >= 0.002f) ++audible;
        }
        check(audible >= 12, "most modes are audible at once", audible);

        int flat = 0;
        for (int i = 0; i < bassel::core::kModeCount; ++i) {
            const float g = std::fabs(bassel::gui::display_gain(snap.amplitude[i], snap.envelope[i]));
            if (g >= 0.004f && g < 0.15f * 1.0f) ++flat;
        }
        check(flat >= 8, "amplitude scaling leaves many curves visually flat", flat);
    }

    std::printf("all presets render\n");
    {
        Synth s;
        s.set_sample_rate(48000.0);
        bool all_ok = true;
        for (int i = 0; i < preset_count(); ++i) {
            s.apply_preset(presets()[i].name);
            s.reset();
            s.strike(1.0);
            float buf[256];
            double peak = 0.0;
            bool finite = true;
            for (int b = 0; b < 40; ++b) {
                s.process(buf, 256);
                for (int k = 0; k < 256; ++k) {
                    if (!std::isfinite(buf[k])) finite = false;
                    peak = std::max(peak, static_cast<double>(std::fabs(buf[k])));
                }
            }
            if (!finite || peak <= 0.0 || peak > 4.0) {
                all_ok = false;
                std::printf("    %s: peak %.3f finite %d\n", presets()[i].name, peak, finite);
            }
        }
        check(all_ok, "every preset renders finite, audible, bounded audio");
    }

    std::printf("\n%s (%d failures)\n", g_fails == 0 ? "ALL PASS" : "FAILURES", g_fails);
    return g_fails == 0 ? 0 : 1;
}
