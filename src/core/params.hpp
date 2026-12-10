#pragma once

#include <cstdint>

namespace bassel::core {

enum class ParamId : std::uint32_t {
    Tune = 0,
    Decay,
    Damping,
    Beater,
    PitchDrop,
    StrikeRadius,
    StickAzimuth,
    StickHeight,
    StickTilt,
    LoadRadius,
    LoadDensity,
    Gain,
    Wires,
    Head2Pitch,
    Coupling,
    Kettle,
    Body,
    Stick2Level,
    Stick2Radius,
    Stick2Azimuth,
    Stick2Velocity,
    Pressure,
    PatchOffset,
    Head2LoadRadius,
    Head2LoadDensity,
    Bowl,          // scales the kettle Helmholtz resonance frequency
    Count
};

inline constexpr int kParamCount = static_cast<int>(ParamId::Count);

struct ParamInfo {
    ParamId id;
    const char *symbol;
    const char *name;
    const char *unit;
    double min;
    double max;
    double def;
    bool stepped;
    enum class Curve { Linear, Logarithmic, NoteName };
    Curve curve;
};

const ParamInfo *param_info(ParamId id);
const ParamInfo *param_info_by_symbol(const char *symbol);

double param_to_normalised(ParamId id, double value);
double param_from_normalised(ParamId id, double normalised);
double param_clamp(ParamId id, double value);
const char *param_text(ParamId id, double value, char *buffer, int buffer_size);

double midi_note_to_hz(double note);
const char *hz_to_note_name(double hz, char *buffer, int buffer_size);
double hz_to_cents_off(double hz);

}
