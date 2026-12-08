// Offline renderer: writes a WAV of one struck note, which is how the DSP gets
// evaluated without a DAW.
#include "core/log.hpp"
#include "core/params.hpp"
#include "core/synth.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

void write_u32le(std::FILE *f, std::uint32_t v)
{
    unsigned char b[4] = {static_cast<unsigned char>(v), static_cast<unsigned char>(v >> 8),
                          static_cast<unsigned char>(v >> 16),
                          static_cast<unsigned char>(v >> 24)};
    std::fwrite(b, 1, 4, f);
}

void write_u16le(std::FILE *f, std::uint16_t v)
{
    unsigned char b[2] = {static_cast<unsigned char>(v), static_cast<unsigned char>(v >> 8)};
    std::fwrite(b, 1, 2, f);
}

bool write_wav(const char *path, const float *samples, std::size_t frames, int channels,
               int sample_rate)
{
    std::FILE *f = std::fopen(path, "wb");
    if (!f) return false;

    const std::uint32_t data_bytes = static_cast<std::uint32_t>(frames * channels * 2);
    const std::uint32_t riff_bytes = 36 + data_bytes;

    std::fwrite("RIFF", 1, 4, f);
    write_u32le(f, riff_bytes);
    std::fwrite("WAVE", 1, 4, f);
    std::fwrite("fmt ", 1, 4, f);
    write_u32le(f, 16);
    write_u16le(f, 1); // PCM
    write_u16le(f, static_cast<std::uint16_t>(channels));
    write_u32le(f, static_cast<std::uint32_t>(sample_rate));
    write_u32le(f, static_cast<std::uint32_t>(sample_rate * channels * 2));
    write_u16le(f, static_cast<std::uint16_t>(channels * 2));
    write_u16le(f, 16);
    std::fwrite("data", 1, 4, f);
    write_u32le(f, data_bytes);

    for (std::size_t i = 0; i < frames; ++i) {
        for (int c = 0; c < channels; ++c) {
            const float v = samples[i];
            const float clamped = v < -1.0f ? -1.0f : (v > 1.0f ? 1.0f : v);
            const std::int16_t s = static_cast<std::int16_t>(std::lround(clamped * 32767.0f));
            write_u16le(f, static_cast<std::uint16_t>(s));
        }
    }

    std::fclose(f);
    return true;
}

} // namespace

int main(int argc, char **argv)
{
    bassel::core::log::init();

    const char *out = "bassel.wav";
    double seconds = 4.0;
    double tune = 55.0;
    double note = -1.0;
    double velocity = 0.9;
    int sample_rate = 48000;

    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "-o") && i + 1 < argc)
            out = argv[++i];
        else if (!std::strcmp(argv[i], "-d") && i + 1 < argc)
            seconds = std::atof(argv[++i]);
        else if (!std::strcmp(argv[i], "-t") && i + 1 < argc)
            tune = std::atof(argv[++i]);
        else if (!std::strcmp(argv[i], "-n") && i + 1 < argc)
            note = std::atof(argv[++i]);
        else if (!std::strcmp(argv[i], "-v") && i + 1 < argc)
            velocity = std::atof(argv[++i]);
        else if (!std::strcmp(argv[i], "-r") && i + 1 < argc)
            sample_rate = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "-h") || !std::strcmp(argv[i], "--help")) {
            std::printf(
                "render_wav - render one bassel note to a 16-bit WAV\n\n"
                "  -o FILE   output path (default bassel.wav)\n"
                "  -d SECS   duration (default 4)\n"
                "  -t HZ     tuning in Hz (default 55)\n"
                "  -n NOTE   MIDI note number, overrides -t\n"
                "  -v VEL    velocity 0..1 (default 0.9)\n"
                "  -r SR     sample rate (default 48000)\n");
            return 0;
        }
    }

    bassel::core::Synth synth;
    synth.set_sample_rate(sample_rate);
    synth.set_param(bassel::core::ParamId::Tune, note >= 0.0 ? bassel::core::midi_note_to_hz(note) : tune);
    synth.strike(velocity);

    const std::size_t total = static_cast<std::size_t>(seconds * sample_rate);
    float *buf = static_cast<float *>(std::malloc(sizeof(float) * total));
    if (!buf) return 1;

    std::size_t done = 0;
    while (done < total) {
        const std::size_t n = (total - done < 512) ? total - done : 512;
        synth.process(buf + done, static_cast<std::uint32_t>(n));
        done += n;
    }

    // Report peak and RMS so a silent or blown-up render is obvious.
    double peak = 0.0;
    double sumsq = 0.0;
    for (std::size_t i = 0; i < total; ++i) {
        const double v = std::fabs(buf[i]);
        if (v > peak) peak = v;
        sumsq += static_cast<double>(buf[i]) * buf[i];
    }
    const double rms = std::sqrt(sumsq / static_cast<double>(total));

    const bool ok = write_wav(out, buf, total, 1, sample_rate);
    std::printf("%s: %.2f s @ %d Hz, peak %.3f, rms %.4f, %s\n", out, seconds, sample_rate, peak, rms,
                ok ? "ok" : "write failed");

    std::free(buf);
    bassel::core::log::shutdown();
    return ok ? 0 : 1;
}
