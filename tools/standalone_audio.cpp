// raylib-facing side of the standalone: audio device and frame pumping.
//
// Only the parts of the standalone that must touch raylib live here, because
// raylib.h and windows.h cannot share a translation unit.
#include "standalone_audio.hpp"

#include <raylib.h>

#include <atomic>
#include <cstring>

namespace bassel::standalone {
namespace {

AudioSource *g_source = nullptr;
AudioStream g_stream{};
bool g_stream_loaded = false;
std::atomic<std::uint64_t> g_frames{0};

void stream_callback(void *buffer, unsigned int frames)
{
    if (!g_source) {
        std::memset(buffer, 0, sizeof(float) * frames * 2);
        return;
    }
    // raylib gives us an interleaved stereo buffer. The synth renders mono, so
    // render into the left channel and mirror it.
    auto *out = static_cast<float *>(buffer);
    if (frames == 0) return;

    // Render mono into a small stack buffer, then interleave. The block size is
    // whatever the device asks for; 1024 is a safe upper bound for a frame.
    float mono[1024];
    std::uint32_t done = 0;
    while (done < frames) {
        const std::uint32_t chunk = (frames - done > 1024) ? 1024 : frames - done;
        g_source->render(mono, chunk);
        for (std::uint32_t i = 0; i < chunk; ++i) {
            out[(done + i) * 2 + 0] = mono[i];
            out[(done + i) * 2 + 1] = mono[i];
        }
        done += chunk;
    }
    g_frames.fetch_add(frames, std::memory_order_relaxed);
}

} // namespace

bool audio_start(AudioSource *source, int sample_rate)
{
    if (g_stream_loaded) return true;
    g_source = source;

    InitAudioDevice();
    if (!IsAudioDeviceReady()) return false;

    g_stream = LoadAudioStream(static_cast<unsigned int>(sample_rate), 32, 2);
    if (!IsAudioStreamValid(g_stream)) return false;

    SetAudioStreamCallback(g_stream, stream_callback);
    PlayAudioStream(g_stream);
    g_stream_loaded = true;
    return true;
}

void audio_stop()
{
    if (!g_stream_loaded) return;
    if (IsAudioStreamPlaying(g_stream)) StopAudioStream(g_stream);
    UnloadAudioStream(g_stream);
    g_stream_loaded = false;
    g_source = nullptr;
}

void audio_shutdown()
{
    audio_stop();
    if (IsAudioDeviceReady()) CloseAudioDevice();
}

bool audio_running() { return g_stream_loaded && IsAudioStreamPlaying(g_stream); }

std::uint64_t audio_frames_rendered() { return g_frames.load(std::memory_order_relaxed); }

int capture_frame_png(const char *path)
{
    if (!path || !IsWindowReady()) return 0;
    Image img = LoadImageFromScreen();
    if (!img.data) return 0;
    const int ok = ExportImage(img, path);
    UnloadImage(img);
    return ok;
}

void pump_events() { PollInputEvents(); }

bool window_should_close() { return WindowShouldClose(); }

} // namespace bassel::standalone
