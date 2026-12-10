#include "core/presets.hpp"

#include <cmath>
#include <cstring>

namespace bassel::core {
namespace {

const Preset kPresets[] = {
    {"Tabla Dayan", "Indian",
     "concentric syahi, partials near 1:2:3:4, sharp pitched stroke",
     146.8, 1.20, 0.62, 0.62, 1.5, 0.30, 0.375, 60.0, -4.0, 0.0, 0.0, 0.0, -12.0, 0.15},

    {"Tabla Bayan", "Indian",
     "bass drum of the pair, eccentric-weighted, deep and gliding",
     73.4, 2.60, 0.45, 0.40, 5.0, 0.42, 0.52, 22.0, -3.0, 0.0, 0.0, 0.0, -12.0, 0.20},

    {"Mridangam", "Indian",
     "heavy shell, long sustain, concentric loading, round tone",
     130.8, 3.20, 0.38, 0.52, 2.0, 0.34, 0.42, 40.0, -4.0, 0.25, 0.0, 0.0, -12.0, 0.30},

    {"Ghatam", "Indian",
     "clay pot, bright and ringing, short pitched body",
     196.0, 1.60, 0.55, 0.66, 1.0, 0.45, 0.22, 12.0, -6.0, 0.0, 0.0, 0.0, -12.0, 0.7},

    {"Dholak", "Indian",
     "loose slappy skin, little loading, mid pitch",
     123.0, 0.65, 0.70, 0.72, 2.5, 0.38, 0.18, 18.0, -4.0, 0.20, 0.0, 0.0, -12.0, 0.25},

    {"Dhol", "Indian",
     "large barrel drum, minimal loading, boom and slap",
     55.0, 1.90, 0.72, 0.80, 3.5, 0.45, 0.10, 8.0, -2.0, 0.10, 0.0, 0.0, -12.0, 0.35},

    {"Kanjira", "Indian",
     "small frame drum, very short and bright",
     261.6, 0.45, 0.80, 0.85, 1.0, 0.40, 0.0, 1.0, -6.0, 0.35, 0.0, 0.0, -12.0, 0.20},

    {"Thavil", "Indian",
     "Tamil barrel drum, hard stick attack, moderate loading",
     82.0, 0.75, 0.68, 0.95, 2.0, 0.45, 0.28, 20.0, -3.0, 0.0, 0.0, 0.0, -12.0, 0.30},

    {"Timpani", "Western",
     "no loading, coupled kettle, long soft boom",
     73.4, 4.50, 0.30, 0.22, 1.5, 0.30, 0.0, 1.0, -2.0, 0.0, 0.55, 0.0, -12.0, 0.40},

    {"Bass Drum", "Western",
     "unloaded, deep and damped",
     43.7, 1.80, 0.60, 0.55, 3.0, 0.35, 0.0, 1.0, -2.0, 0.0, 0.20, 0.0, -12.0, 0.45},

    {"Snare Drum", "Western",
     "very short, bright, wire-like noise",
     196.0, 0.28, 0.88, 0.95, 0.5, 0.45, 0.0, 1.0, -6.0, 0.9, 0.0, 0.0, -12.0, 0.35},

    {"Frame Drum", "Folk",
     "unloaded, loose mid-pitch skin",
     130.0, 2.20, 0.45, 0.60, 2.0, 0.30, 0.0, 1.0, -4.0, 0.0, 0.0, 0.0, -12.0, 0.40},

    {"Two-Headed Drum", "Folk",
     "two coupled heads a fifth apart, long beating decay",
     110.0, 3.20, 0.45, 0.45, 1.5, 0.35, 0.0, 1.0, -3.0, 0.15, 0.0, 0.55, -7.0, 0.40},
};

constexpr int kPresetCount = static_cast<int>(sizeof(kPresets) / sizeof(kPresets[0]));

}

const Preset *presets() { return kPresets; }

int preset_count() { return kPresetCount; }

const Preset *preset_by_name(const char *name)
{
    if (!name) return nullptr;
    for (const Preset &p : kPresets)
        if (std::strcmp(p.name, name) == 0) return &p;
    return nullptr;
}

int preset_index_for_loading(const Loading &loading)
{
    if (!(loading.load_radius > 0.0) || !(loading.density_ratio > 1.0)) {
        for (int i = 0; i < kPresetCount; ++i)
            if (std::strcmp(kPresets[i].name, "Timpani") == 0) return i;
    }

    int best = -1;
    double best_d = 1e9;
    for (int i = 0; i < kPresetCount; ++i) {
        const double lr = kPresets[i].load_radius;
        const double ld = std::log(std::max(1.0, kPresets[i].load_density));
        const double dr = loading.load_radius - lr;
        const double dd = std::log(std::max(1.0, loading.density_ratio)) - ld;
        const double d = dr * dr + dd * dd;
        if (d < best_d) {
            best_d = d;
            best = i;
        }
    }
    return best;
}

Loading loading_from_params(const double *params)
{
    Loading l;
    if (!params) return l;
    l.load_radius = params[static_cast<int>(ParamId::LoadRadius)];
    l.density_ratio = params[static_cast<int>(ParamId::LoadDensity)];
    if (!(l.load_radius > 0.0)) l.load_radius = 0.0;
    if (!(l.density_ratio > 1.0)) l.density_ratio = 1.0;
    return l;
}

}
