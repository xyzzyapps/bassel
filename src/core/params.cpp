#include "core/params.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace bassel::core {
namespace {

const ParamInfo kParams[kParamCount] = {
    {ParamId::Tune, "tune", "Tune", "Hz", 30.0, 400.0, 55.0, false,
     ParamInfo::Curve::NoteName},
    {ParamId::Decay, "decay", "Decay", "s", 0.05, 12.0, 2.20, false,
     ParamInfo::Curve::Logarithmic},
    {ParamId::Damping, "damping", "Damping", "%", 0.0, 1.0, 0.55, false,
     ParamInfo::Curve::Linear},
    {ParamId::Beater, "beater", "Beater", "%", 0.0, 1.0, 0.45, false,
     ParamInfo::Curve::Linear},
    {ParamId::PitchDrop, "pitch_drop", "Pitch Drop", "st", 0.0, 12.0, 2.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::StrikeRadius, "strike_radius", "Strike", "%", 0.0, 1.0, 0.32, false,
     ParamInfo::Curve::Linear},
    {ParamId::StickAzimuth, "stick_azimuth", "Stick Angle", "deg", 0.0, 360.0, 125.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::StickHeight, "stick_height", "Stick Height", "%", 0.0, 1.0, 0.55, false,
     ParamInfo::Curve::Linear},
    {ParamId::StickTilt, "stick_tilt", "Stick Tilt", "deg", 0.0, 85.0, 58.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::LoadRadius, "load_radius", "Syahi Size", "%", 0.0, 0.95, 0.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::LoadDensity, "load_density", "Syahi Mass", "x", 1.0, 60.0, 1.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::Gain, "gain", "Gain", "dB", -24.0, 12.0, -3.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::Wires, "wires", "Wires", "%", 0.0, 1.0, 0.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::Head2Pitch, "head2_pitch", "H2 Pitch", "st", -24.0, 24.0, -12.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::Coupling, "coupling", "Coupling", "%", 0.0, 1.0, 0.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::Kettle, "kettle", "Kettle", "%", 0.0, 1.0, 0.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::Body, "body", "Body", "%", 0.0, 1.0, 0.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::Stick2Level, "stick2_level", "Stick 2", "%", 0.0, 1.0, 0.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::Stick2Radius, "stick2_radius", "Stick 2 Pos", "%", 0.0, 1.0, 0.5, false,
     ParamInfo::Curve::Linear},
    {ParamId::Stick2Azimuth, "stick2_azimuth", "Stick 2 Angle", "deg", 0.0, 360.0, 45.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::Stick2Velocity, "stick2_velocity", "Stick 2 Vel", "%", 0.0, 1.0, 1.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::Pressure, "pressure", "Pressure", "%", 0.0, 1.0, 0.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::PatchOffset, "patch_offset", "Patch Offset", "%", 0.0, 1.0, 0.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::Head2LoadRadius, "head2_load_radius", "H2 Syahi", "%", 0.0, 0.95, 0.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::Head2LoadDensity, "head2_load_density", "H2 Mass", "x", 1.0, 60.0, 1.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::Bowl, "bowl", "Bowl", "x", 0.5, 2.0, 1.0, false, ParamInfo::Curve::Logarithmic},
};

const char *kNoteNames[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

double clamp_d(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }

}

const ParamInfo *param_info(ParamId id)
{
    const int i = static_cast<int>(id);
    if (i < 0 || i >= kParamCount) return nullptr;
    return &kParams[i];
}

const ParamInfo *param_info_by_symbol(const char *symbol)
{
    if (!symbol) return nullptr;
    for (const ParamInfo &p : kParams)
        if (std::strcmp(p.symbol, symbol) == 0) return &p;
    return nullptr;
}

double param_clamp(ParamId id, double value)
{
    const ParamInfo *p = param_info(id);
    if (!p) return value;
    return clamp_d(value, p->min, p->max);
}

double param_to_normalised(ParamId id, double value)
{
    const ParamInfo *p = param_info(id);
    if (!p) return 0.0;
    value = clamp_d(value, p->min, p->max);
    if (p->curve == ParamInfo::Curve::Logarithmic && p->min > 0.0) {
        return std::log(value / p->min) / std::log(p->max / p->min);
    }
    return (value - p->min) / (p->max - p->min);
}

double param_from_normalised(ParamId id, double normalised)
{
    const ParamInfo *p = param_info(id);
    if (!p) return 0.0;
    normalised = clamp_d(normalised, 0.0, 1.0);
    if (p->curve == ParamInfo::Curve::Logarithmic && p->min > 0.0) {
        return p->min * std::pow(p->max / p->min, normalised);
    }
    return p->min + normalised * (p->max - p->min);
}

double midi_note_to_hz(double note)
{
    return 440.0 * std::pow(2.0, (note - 69.0) / 12.0);
}

const char *hz_to_note_name(double hz, char *buffer, int buffer_size)
{
    if (!(hz > 0.0)) {
        std::snprintf(buffer, static_cast<std::size_t>(buffer_size), "-");
        return buffer;
    }
    const double exact = 69.0 + 12.0 * std::log2(hz / 440.0);
    const int note = static_cast<int>(std::lround(exact));
    const int octave = note / 12 - 1;
    const int pc = ((note % 12) + 12) % 12;
    std::snprintf(buffer, static_cast<std::size_t>(buffer_size), "%s%d", kNoteNames[pc], octave);
    return buffer;
}

double hz_to_cents_off(double hz)
{
    if (!(hz > 0.0)) return 0.0;
    const double exact = 69.0 + 12.0 * std::log2(hz / 440.0);
    return 100.0 * (exact - std::round(exact));
}

const char *param_text(ParamId id, double value, char *buffer, int size)
{
    const ParamInfo *p = param_info(id);
    if (!p) {
        std::snprintf(buffer, static_cast<std::size_t>(size), "?");
        return buffer;
    }
    value = clamp_d(value, p->min, p->max);

    switch (p->curve) {
    case ParamInfo::Curve::NoteName: {
        char note[16];
        hz_to_note_name(value, note, sizeof(note));
        std::snprintf(buffer, static_cast<std::size_t>(size), "%s  %.1f Hz", note, value);
        return buffer;
    }
    case ParamInfo::Curve::Logarithmic:
        if (std::strcmp(p->unit, "s") == 0) {
            std::snprintf(buffer, static_cast<std::size_t>(size), "%.2f s", value);
            return buffer;
        }
        break;
    case ParamInfo::Curve::Linear:
        break;
    }

    if (std::strcmp(p->unit, "%") == 0) {
        std::snprintf(buffer, static_cast<std::size_t>(size), "%d%%",
                      static_cast<int>(std::lround(value * 100.0)));
    } else if (std::strcmp(p->unit, "dB") == 0) {
        std::snprintf(buffer, static_cast<std::size_t>(size), "%+.1f dB", value);
    } else if (std::strcmp(p->unit, "st") == 0) {
        std::snprintf(buffer, static_cast<std::size_t>(size), "%.1f st", value);
    } else if (std::strcmp(p->unit, "deg") == 0) {
        std::snprintf(buffer, static_cast<std::size_t>(size), "%.0f deg", value);
    } else if (std::strcmp(p->unit, "Hz") == 0) {
        std::snprintf(buffer, static_cast<std::size_t>(size), "%.1f Hz", value);
    } else {
        std::snprintf(buffer, static_cast<std::size_t>(size), "%.2f %s", value, p->unit);
    }
    return buffer;
}

}
