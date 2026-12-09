// Parameter model shared by the plugin, the GUI and the tests. A parameter has
// a physical range, a default, a text form (Hz, seconds, percent, note names)
// and a normalised [0,1] form for CLAP and for GUI sliders.
#pragma once

#include <cstdint>

namespace bassel::core {

enum class ParamId : std::uint32_t {
    Tune = 0,      // fundamental frequency of the head
    Decay,         // decay time of the fundamental
    Damping,       // how much faster high modes decay
    Beater,        // strike noise / attack click amount
    PitchDrop,     // downward pitch bend at the attack
    StrikeRadius,  // where on the head the stick lands, 0 = centre, 1 = rim
    StickAzimuth,  // angle around the head where the stick sits, degrees
    StickHeight,   // how far the stick is held above the head
    StickTilt,     // stick lean away from vertical, degrees
    LoadRadius,    // radius of the loaded patch (syahi) as a fraction of the head
    LoadDensity,   // density of the patch relative to the skin
    Gain,
    Wires,         // snare-wire buzz driven by the head's vibration
    Head2Pitch,    // tuning offset of the second (resonant) head, semitones
    Coupling,      // how strongly the two heads exchange energy
    Kettle,        // air-spring coupling to the kettle cavity
    Body,          // vessel/shell resonator amount
    Count
};

inline constexpr int kParamCount = static_cast<int>(ParamId::Count);

struct ParamInfo {
    ParamId id;
    const char *symbol;     // stable machine name, used in CLAP ids and state
    const char *name;       // human label
    const char *unit;
    double min;
    double max;
    double def;
    bool stepped;
    // Display mapping: a linear value is often the wrong display, e.g. pitch is
    // linear in Hz but musical in semitones.
    enum class Curve { Linear, Logarithmic, NoteName };
    Curve curve;
};

// The full table, indexed by ParamId.
const ParamInfo *param_info(ParamId id);
const ParamInfo *param_info_by_symbol(const char *symbol);

// Physical value -> [0,1], clamped.
double param_to_normalised(ParamId id, double value);
// [0,1] -> physical value.
double param_from_normalised(ParamId id, double normalised);
// Physical value, clamped to the parameter's range.
double param_clamp(ParamId id, double value);
// Human-readable text, e.g. "55.0 Hz", "1.20 s", "82%", "A1".
// Returns a pointer into `buffer` for convenience.
const char *param_text(ParamId id, double value, char *buffer, int buffer_size);

// MIDI note number -> frequency in Hz (A4 = 69 = 440 Hz).
double midi_note_to_hz(double note);
// Nearest note name for a frequency, e.g. "A1" or "C#2", including octave.
const char *hz_to_note_name(double hz, char *buffer, int buffer_size);
// Signed distance from `hz` to the nearest equal-tempered note, in cents.
double hz_to_cents_off(double hz);

} // namespace bassel::core
