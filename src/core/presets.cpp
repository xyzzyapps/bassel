#include "core/presets.hpp"

#include <cmath>
#include <cstring>

namespace bassel::core {
namespace {

// Order matters: index 0 is the default the instrument starts on.
const Preset kPresets[] = {
    // --- Indian -------------------------------------------------------------
    // Tabla dayan: the syahi sits dead centre and is very heavy relative to the
    // skin, which is what pulls the low partials onto a harmonic ladder. Short,
    // bright, with a strong stick transient because the stroke is a snap of the
    // finger and the resonance is short.
    {"Tabla Dayan", "Indian",
     "concentric syahi, partials near 1:2:3:4, sharp pitched stroke",
     146.8, 1.20, 0.62, 0.62, 1.5, 0.30, 0.375, 60.0, -4.0, 0.0, 0.0},

    // Tabla bayan: the bass drum of the pair. Larger, thinner patch relative to
    // the head, much longer decay, and the pitch drop represents the heel of the
    // hand gliding the tension down after the stroke.
    {"Tabla Bayan", "Indian",
     "bass drum of the pair, eccentric-weighted, deep and gliding",
     73.4, 2.60, 0.45, 0.40, 5.0, 0.42, 0.52, 22.0, -3.0, 0.0, 0.0},

    // Mridangam: same loading family as the dayan but a much heavier shell, so
    // the sustain is long and the tone rounder. The straw in the rim gap gives it
    // a slight buzz, represented by a touch more beater noise.
    {"Mridangam", "Indian",
     "heavy shell, long sustain, concentric loading, round tone",
     130.8, 3.20, 0.38, 0.52, 2.0, 0.34, 0.42, 40.0, -4.0, 0.25, 0.0},

    // Ghatam: a clay pot, struck on the belly and the neck. The membrane model is
    // an approximation here (the real body is a Helmholtz-ish cavity), so it is
    // tuned for the bright, ringing character rather than exact modes.
    {"Ghatam", "Indian",
     "clay pot, bright and ringing, short pitched body",
     196.0, 1.60, 0.55, 0.66, 1.0, 0.45, 0.22, 12.0, -6.0, 0.0, 0.0},

    // Dholak: two heads, no paste on the treble side, a pasted centre on the bass
    // side. This preset is the treble-ish middle ground: some harmonicity, but a
    // loose, slappy skin.
    {"Dholak", "Indian",
     "loose slappy skin, little loading, mid pitch",
     110.0, 0.90, 0.70, 0.72, 2.5, 0.38, 0.18, 18.0, -4.0, 0.20, 0.0},

    // Dhol: large, loud, largely inharmonic with a big boom and a hard slap.
    {"Dhol", "Indian",
     "large barrel drum, minimal loading, boom and slap",
     65.4, 1.40, 0.72, 0.80, 3.5, 0.45, 0.10, 8.0, -2.0, 0.10, 0.0},

    // Kanjira: a small frame drum with a single snare-like jingle. Very short,
    // very bright, minimal loading.
    {"Kanjira", "Indian",
     "small frame drum, very short and bright",
     261.6, 0.45, 0.80, 0.85, 1.0, 0.40, 0.0, 1.0, -6.0, 0.35, 0.0},

    // Thavil: a barrel drum from Tamil Nadu, played with a stick on one side and
    // the bare hand on the other. Loud, hard attack, moderate loading.
    {"Thavil", "Indian",
     "Tamil barrel drum, hard stick attack, moderate loading",
     98.0, 1.10, 0.68, 0.78, 2.0, 0.40, 0.28, 20.0, -3.0, 0.0, 0.0},

    // --- Western and other traditions ---------------------------------------
    // Timpani: no paste at all. The pitch comes from the kettle's air coupling,
    // which this model does not simulate, so the preset leans on a long decay and
    // a soft mallet to get the character.
    {"Timpani", "Western",
     "no loading, coupled kettle, long soft boom",
     73.4, 4.50, 0.30, 0.22, 1.5, 0.30, 0.0, 1.0, -2.0, 0.0, 0.55},

    // Bass drum: unloaded, deep, heavily damped.
    {"Bass Drum", "Western",
     "unloaded, deep and damped",
     43.7, 1.80, 0.60, 0.55, 3.0, 0.35, 0.0, 1.0, -2.0, 0.0, 0.20},

    // Snare-ish: very short, very bright, maximum beater noise for the wires.
    {"Snare Drum", "Western",
     "very short, bright, wire-like noise",
     196.0, 0.28, 0.88, 0.95, 0.5, 0.45, 0.0, 1.0, -6.0, 0.9, 0.0},

    // Frame drum / bodhran: no loading, mid pitch, loose skin.
    {"Frame Drum", "Folk",
     "unloaded, loose mid-pitch skin",
     98.0, 1.20, 0.66, 0.60, 2.0, 0.36, 0.0, 1.0, -4.0, 0.0, 0.0},
};

constexpr int kPresetCount = static_cast<int>(sizeof(kPresets) / sizeof(kPresets[0]));

} // namespace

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
    // Unloaded heads are ambiguous: several presets have no patch, and matching on
    // (radius, density) alone would pick whichever comes first, which reported
    // "Kanjira" for a brand-new instrument. Timpani is the sensible default for an
    // unloaded head, so it wins that tie explicitly.
    if (!(loading.load_radius > 0.0) || !(loading.density_ratio > 1.0)) {
        for (int i = 0; i < kPresetCount; ++i)
            if (std::strcmp(kPresets[i].name, "Timpani") == 0) return i;
    }

    // Nearest by (radius, log density), because density spans two decades and a
    // linear distance would be dominated by it.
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

} // namespace bassel::core
