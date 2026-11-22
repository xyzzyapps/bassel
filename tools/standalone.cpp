// Standalone instrument: the same GUI and synth as the plugin, in its own
// window, playable from the computer keyboard or the on-screen piano, with real
// audio output.
//
// Usage:
//   bassel_standalone                     normal interactive run
//   bassel_standalone --shot FILE         render, save FILE, exit
//   bassel_standalone --frames N          frames to render before the shot
//   bassel_standalone --tune HZ           initial tuning
//   bassel_standalone --silent            no automatic strike
//   bassel_standalone --no-audio          run without opening a device
//   bassel_standalone --tab N             start on tab 0 (Membrane) or 1 (Bessel)
//   bassel_standalone --set PARAM=VALUE   set a parameter at startup, repeatable
//   bassel_standalone --preset NAME       start on a named instrument
//   bassel_standalone --disc-sum          Bessel tab: show the summed surface
//   bassel_standalone --menu-open         start with the instrument list open
#include "core/log.hpp"
#include "core/params.hpp"
#include "core/synth.hpp"
#include "gui/gui.hpp"
#include "core/presets.hpp"
#include "standalone_audio.hpp"

#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

namespace core = bassel::core;

// Bridges the pull-based audio device to the synth. All members touched from the
// audio thread are plain scalars; parameter changes arrive through an atomic
// queue so the audio thread never blocks.
class SynthSource : public bassel::standalone::AudioSource {
public:
    SynthSource()
    {
        synth_.set_sample_rate(48000.0);
        for (int i = 0; i < core::kParamCount; ++i) {
            const auto id = static_cast<core::ParamId>(i);
            norm_[i] = core::param_to_normalised(id, synth_.param(id));
        }
    }

    core::Synth &synth() { return synth_; }

    double norm(core::ParamId id) const { return norm_[static_cast<int>(id)]; }

    void set_param(core::ParamId id, double normalised)
    {
        const int i = static_cast<int>(id);
        norm_[i] = normalised;

        // Queue for the audio thread. The queue is a simple lock-free ring; if
        // it is full the oldest entry is dropped, which is acceptable for a
        // control-rate parameter.
        const int slot = param_count_.load(std::memory_order_acquire);
        if (slot < kQueue) {
            param_id_[slot].store(i, std::memory_order_relaxed);
            param_value_[slot].store(static_cast<float>(core::param_from_normalised(id, normalised)),
                                     std::memory_order_relaxed);
            param_count_.store(slot + 1, std::memory_order_release);
        }
    }

    void note_on(int midi_note, float velocity)
    {
        // Note events are queued too: strike() from the UI thread while the audio
        // thread is inside process() would race on the resonator state.
        const int slot = note_count_.load(std::memory_order_acquire);
        if (slot < kQueue) {
            note_key_[slot].store(midi_note, std::memory_order_relaxed);
            note_vel_[slot].store(velocity, std::memory_order_relaxed);
            note_count_.store(slot + 1, std::memory_order_release);
        }
    }

    void choke()
    {
        // Represented as a silent note-on with a special key.
        note_on(-1, 0.0f);
    }

    void render(float *out, std::uint32_t frames) override
    {
        int n = param_count_.load(std::memory_order_acquire);
        for (int i = 0; i < n && i < kQueue; ++i)
            synth_.set_param(static_cast<core::ParamId>(param_id_[i].load(std::memory_order_relaxed)),
                             param_value_[i].load(std::memory_order_relaxed));
        param_count_.store(0, std::memory_order_release);

        int m = note_count_.load(std::memory_order_acquire);
        for (int i = 0; i < m && i < kQueue; ++i) {
            const int key = note_key_[i].load(std::memory_order_relaxed);
            const float vel = note_vel_[i].load(std::memory_order_relaxed);
            if (key < 0) {
                synth_.choke();
            } else {
                synth_.set_tuning_hz(core::midi_note_to_hz(key));
                synth_.strike(vel);
            }
        }
        note_count_.store(0, std::memory_order_release);

        synth_.process(out, frames);
    }

    void reset() override { synth_.reset(); }

private:
    static constexpr int kQueue = 32;
    core::Synth synth_;
    double norm_[core::kParamCount]{};

    std::atomic<int> param_count_{0};
    std::atomic<int> param_id_[kQueue]{};
    std::atomic<float> param_value_[kQueue]{};

    std::atomic<int> note_count_{0};
    std::atomic<int> note_key_[kQueue]{};
    std::atomic<float> note_vel_[kQueue]{};
};

struct App {
    SynthSource source;
    bassel::gui::Gui gui;
    core::Snapshot snap{};
};

double param_get(void *user, core::ParamId id)
{
    return static_cast<App *>(user)->source.norm(id);
}

void param_changed(void *user, core::ParamId id, double normalised)
{
    static_cast<App *>(user)->source.set_param(id, normalised);
}

void snapshot_get(void *user, core::Snapshot &out)
{
    static_cast<App *>(user)->source.synth().read_snapshot(out);
}

void gesture_begin(void *, core::ParamId) {}
void gesture_end(void *, core::ParamId) {}
void closed(void *) {}

void note_on(void *user, int midi_note, float velocity)
{
    static_cast<App *>(user)->source.note_on(midi_note, velocity);
}

void note_off(void *, int) {}

int preset_index(void *user)
{
    // Report which preset the current loading matches, so the selector highlights
    // correctly even after a manual edit lands on another instrument's values.
    auto *app = static_cast<App *>(user);
    const auto &synth = app->source.synth();
    core::Loading l;
    l.load_radius = synth.param(core::ParamId::LoadRadius);
    l.density_ratio = synth.param(core::ParamId::LoadDensity);
    return core::preset_index_for_loading(l);
}

void apply_preset(void *user, int index)
{
    auto *app = static_cast<App *>(user);
    if (index < 0 || index >= core::preset_count()) return;
    const core::Preset &p = core::presets()[index];
    app->source.synth().apply_preset(p.name);

    // Push every applied value back into the GUI's mirrored normalised array or
    // the sliders will not follow the preset.
    for (int i = 0; i < core::kParamCount; ++i) {
        const auto id = static_cast<core::ParamId>(i);
        app->source.set_param(id, core::param_to_normalised(id, app->source.synth().param(id)));
    }
}

void usage()
{
    std::printf(
        "bassel_standalone - Bessel membrane drum, playable\n\n"
        "  --shot FILE     render some frames, save a PNG, exit\n"
        "  --frames N      frames to render before the shot (default 90)\n"
        "  --tune HZ       initial tuning (default 55)\n"
        "  --silent        do not strike automatically\n"
        "  --no-audio      do not open an audio device\n"
        "  --seconds N     how long to run interactively (default: until closed)\n"
        "\n"
        "Play with A W S E D F T G Y H U J K, Z/X to transpose, space to choke.\n");
}

} // namespace

int main(int argc, char **argv)
{
    core::log::init();

    const char *shot_path = nullptr;
    int shot_frames = 90;
    double tune = 55.0;
    bool strike = true;
    bool use_audio = true;
    double run_seconds = 0.0;
    int start_tab = 0;
    const char *start_preset = nullptr;
    bool disc_sum = false;
    bool menu_open = false;

    // Parameter overrides applied before the first frame. Kept as a small list
    // so --set can be repeated.
    struct Override {
        core::ParamId id;
        double value;
    };
    Override overrides[16];
    int override_count = 0;

    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--shot") && i + 1 < argc)
            shot_path = argv[++i];
        else if (!std::strcmp(argv[i], "--frames") && i + 1 < argc)
            shot_frames = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--tune") && i + 1 < argc)
            tune = std::atof(argv[++i]);
        else if (!std::strcmp(argv[i], "--silent"))
            strike = false;
        else if (!std::strcmp(argv[i], "--menu-open"))
            menu_open = true;
        else if (!std::strcmp(argv[i], "--disc-sum"))
            disc_sum = true;
        else if (!std::strcmp(argv[i], "--preset") && i + 1 < argc)
            start_preset = argv[++i];
        else if (!std::strcmp(argv[i], "--tab") && i + 1 < argc)
            start_tab = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--set") && i + 1 < argc && override_count < 16) {
            // Format: symbol=value, e.g. --set stick_azimuth=200
            char spec[128];
            std::snprintf(spec, sizeof(spec), "%s", argv[++i]);
            char *eq = std::strchr(spec, '=');
            if (eq) {
                *eq = '\0';
                const core::ParamInfo *info = core::param_info_by_symbol(spec);
                if (info) {
                    overrides[override_count].id = info->id;
                    overrides[override_count].value = std::atof(eq + 1);
                    ++override_count;
                } else {
                    std::fprintf(stderr, "unknown parameter: %s\n", spec);
                }
            }
        }
        else if (!std::strcmp(argv[i], "--no-audio"))
            use_audio = false;
        else if (!std::strcmp(argv[i], "--seconds") && i + 1 < argc)
            run_seconds = std::atof(argv[++i]);
        else if (!std::strcmp(argv[i], "-h") || !std::strcmp(argv[i], "--help")) {
            usage();
            return 0;
        }
    }

    auto *app = new App();
    app->source.synth().set_param(core::ParamId::Tune, tune);
    app->source.set_param(core::ParamId::Tune, core::param_to_normalised(core::ParamId::Tune, tune));

    for (int i = 0; i < override_count; ++i) {
        app->source.synth().set_param(overrides[i].id, overrides[i].value);
        app->source.set_param(overrides[i].id,
                             core::param_to_normalised(overrides[i].id, overrides[i].value));
    }

    bassel::gui::HostCallbacks cb{};
    cb.user = app;
    cb.param_get = param_get;
    cb.param_changed = param_changed;
    cb.snapshot_get = snapshot_get;
    cb.gesture_begin = gesture_begin;
    cb.gesture_end = gesture_end;
    cb.closed = closed;
    cb.note_on = note_on;
    cb.note_off = note_off;
    cb.apply_preset = apply_preset;
    cb.preset_index = preset_index;

    if (!app->gui.create(nullptr, 980, 700, cb)) {
        std::fprintf(stderr, "gui create failed: %s\n", app->gui.last_error());
        return 1;
    }
    // A named preset wins over --set, because it is the more specific request.
    if (start_preset) {
        const core::Preset *p = core::preset_by_name(start_preset);
        if (p) {
            const int idx = static_cast<int>(p - core::presets());
            apply_preset(app, idx);
        } else {
            std::fprintf(stderr, "unknown preset: %s\n", start_preset);
        }
    }

    if (disc_sum) app->gui.set_disc_sum(true);
    if (menu_open) app->gui.set_preset_menu_open(true);
    app->gui.select_tab(start_tab);

    // Headless screenshot mode: no audio device, fixed frame count.
    if (shot_path) {
        if (strike) app->source.note_on(36, 1.0f);

        float buf[800];
        const double dt = 1.0 / 60.0;
        for (int f = 0; f < shot_frames; ++f) {
            // Deliberately a single strike, no retriggering. Re-striking on a
            // frame interval made every capture land at the same point in the
            // note's decay, which hid the animation entirely and made two shots
            // at different frame counts byte-identical.
            const int n = static_cast<int>(48000.0 * dt);
            int done = 0;
            while (done < n) {
                const int chunk = (n - done < 800) ? n - done : 800;
                // Must go through render(), not the synth directly: render() is
                // what drains the note and parameter queues. Calling process()
                // here meant the queued strike was never applied, so no shot ever
                // contained a ringing head.
                app->source.render(buf, static_cast<std::uint32_t>(chunk));
                done += chunk;
            }
            app->gui.render_frame();
        }

        const bool ok = bassel::standalone::capture_frame_png(shot_path);
        std::printf("%s: %s\n", ok ? "wrote" : "failed", shot_path);
        app->gui.destroy();
        delete app;
        core::log::shutdown();
        return ok ? 0 : 1;
    }

    // Interactive: real audio output plus a per-frame GUI update.
    if (use_audio) {
        if (!bassel::standalone::audio_start(&app->source, 48000)) {
            std::fprintf(stderr, "no audio device; running silently\n");
        }
    }

    // The standalone drives its own frame loop. The GUI renders one frame per
    // call, exactly as the plugin's timer callback does.
    const double start = static_cast<double>(clock()) / CLOCKS_PER_SEC;
    while (!bassel::standalone::window_should_close()) {
        app->gui.render_frame();
        if (run_seconds > 0.0) {
            const double now = static_cast<double>(clock()) / CLOCKS_PER_SEC;
            if (now - start > run_seconds) break;
        }
    }

    bassel::standalone::audio_shutdown();
    app->gui.destroy();
    delete app;
    core::log::shutdown();
    return 0;
}
