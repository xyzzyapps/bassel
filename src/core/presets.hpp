// Instrument presets: named parameter sets for the drum family this model covers.
//
// The unifying idea is that a circular membrane covers a huge range of percussion
// once you allow the head to be LOADED with a heavier patch. That single property
// is what turns an unpitched drum into a pitched one, and it is the reason tabla,
// mridangam, dholak, timpani and a plain bass drum can all be the same synth.
//
// The presets are physically motivated rather than sampled:
//
//   - no patch            -> inharmonic partials (1 : 1.59 : 2.14), no clear pitch
//   - concentric patch    -> partials collapse to roughly 1 : 2 : 3 : 4 (Raman)
//   - small dense patch   -> some harmonicity, keeps a skin-like slap
//
// Values come from the published measurements where they exist (tabla syahi is
// about eight times the skin density and covers roughly a quarter of the area),
// then tuned against the solver so the resulting ratios land where the acoustics
// literature says they should.
#pragma once

#include "core/params.hpp"
#include "core/loading.hpp"

namespace bassel::core {

struct Preset {
    const char *name;      // short instrument name for the GUI
    const char *family;    // e.g. "Indian", "Western", "Folk"
    const char *notes;     // one line on what this loading does acoustically

    // The values it applies. Any parameter left as NaN keeps its current value,
    // so a preset can adjust only what defines the instrument.
    double tune_hz;
    double decay_s;
    double damping;
    double beater;
    double pitch_drop_st;
    double strike_radius;
    double load_radius;
    double load_density;
    double gain_db;
    double wires;  // snare-wire buzz amount, 0 = no wires
    double kettle; // air-spring coupling to the kettle, 0 = no kettle
};

// The preset table. Always non-null; count() gives the length.
const Preset *presets();
int preset_count();

// Looks a preset up by name (case-sensitive). Returns null if not found.
const Preset *preset_by_name(const char *name);

// Index of the preset matching the given loading most closely, or -1.
int preset_index_for_loading(const Loading &loading);

// Fills `out` with a Loading built from the two loading parameters.
Loading loading_from_params(const double *params);

} // namespace bassel::core
