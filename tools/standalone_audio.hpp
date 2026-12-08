// Standalone instrument: the same GUI, synth and renderer as the plugin, in its
// own window, with the system's audio device playing the drum.
//
// This file must not include raylib.h: raylib and windows.h collide (Rectangle,
// CloseWindow, ShowCursor, DrawText). All raylib work happens behind the
// functions declared below, which live in audio_win.cpp.
#pragma once

#include <cstdint>

namespace bassel::standalone {

// A pull-based audio source. `render` is called from the audio thread and must
// not allocate, lock or log.
class AudioSource {
public:
    virtual ~AudioSource() = default;
    virtual void render(float *interleaved, std::uint32_t frames) = 0;
    virtual void reset() = 0;
};

// Opens the default audio device and starts streaming from `source`.
// Returns false when no device is available, which the GUI reports but does not
// treat as fatal: the instrument stays usable for editing.
bool audio_start(AudioSource *source, int sample_rate);

void audio_stop();

// Closes the device. Safe to call when audio was never started.
void audio_shutdown();

// True when audio is actually running.
bool audio_running();

// Number of frames the device asked for so far; used to detect a silent device.
std::uint64_t audio_frames_rendered();

// Screenshot helper (see capture.cpp).
int capture_frame_png(const char *path);

// Pumps raylib so its window stays responsive. Called once per GUI frame.
void pump_events();

// True when the user closed the window.
bool window_should_close();

} // namespace bassel::standalone
