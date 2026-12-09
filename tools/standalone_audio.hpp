#pragma once

#include <cstdint>

namespace bassel::standalone {

class AudioSource {
public:
    virtual ~AudioSource() = default;
    virtual void render(float *interleaved, std::uint32_t frames) = 0;
    virtual void reset() = 0;
};

bool audio_start(AudioSource *source, int sample_rate);

void audio_stop();

void audio_shutdown();

bool audio_running();

std::uint64_t audio_frames_rendered();

int capture_frame_png(const char *path);

void pump_events();

bool window_should_close();

}
