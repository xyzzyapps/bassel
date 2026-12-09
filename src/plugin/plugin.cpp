// bassel - a CLAP instrument.
//
// One plugin instance owns one Synth (audio thread) and at most one Gui (main
// thread). The audio thread publishes display state through a seqlock; the GUI
// reads it and never touches the Synth directly.
//
// This is the only file that includes clap/clap.h.
#include <clap/clap.h>

#include "core/log.hpp"
#include "core/params.hpp"
#include "core/presets.hpp"
#include "core/synth.hpp"
#include "gui/gui.hpp"

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

namespace bassel_plugin {

using bassel::core::ParamId;
using bassel::core::ParamInfo;
using bassel::core::param_info;
using bassel::core::param_info_by_symbol;
using bassel::core::Snapshot;

constexpr int kParamCount = bassel::core::kParamCount;

const clap_plugin_descriptor_t kDescriptor = {
    CLAP_VERSION_INIT,
    "com.bassel.instrument",
    "bassel",
    "bassel audio",
    "https://example.invalid/bassel",
    "",
    "",
    "0.1.0",
    "Bessel-function drum head with a live 3D membrane view.",
    (const char *[]){CLAP_PLUGIN_FEATURE_INSTRUMENT, CLAP_PLUGIN_FEATURE_SYNTHESIZER,
                     CLAP_PLUGIN_FEATURE_STEREO, nullptr},
};

// ---------------------------------------------------------------------------
// Per-instance state
// ---------------------------------------------------------------------------

struct Plugin {
    clap_plugin_t plugin{};
    const clap_host_t *host = nullptr;

    bassel::core::Synth synth;

    // GUI, main thread only.
    bassel::gui::Gui *gui = nullptr;
    bool gui_requested = false;

    // Events from the GUI (main thread) to the audio thread. This is a proper
    // single-producer/single-consumer ring: the producer advances `head`, the
    // consumer advances `tail`, so neither can erase the other's work. The old
    // shared counter could lose a parameter change that arrived while the audio
    // thread was draining.
    struct PendingEvent {
        enum class Kind : int { Param, NoteOn, NoteOff, Choke, GestureBegin, GestureEnd };
        Kind kind = Kind::Param;
        int id = 0;       // parameter id, or MIDI note for note events
        float value = 0;  // physical parameter value, or velocity
    };
    struct EventQueue {
        static constexpr int kCapacity = 256; // power of two
        std::atomic<int> head{0};             // written only by the producer
        std::atomic<int> tail{0};             // written only by the consumer
        PendingEvent event[kCapacity];
    } pending;

    bool push_event(const PendingEvent &e)
    {
        const int head = pending.head.load(std::memory_order_relaxed);
        const int tail = pending.tail.load(std::memory_order_acquire);
        if (head - tail >= EventQueue::kCapacity) return false; // full: drop newest
        pending.event[head & (EventQueue::kCapacity - 1)] = e;
        pending.head.store(head + 1, std::memory_order_release);
        return true;
    }

    bool pop_event(PendingEvent &e)
    {
        const int tail = pending.tail.load(std::memory_order_relaxed);
        const int head = pending.head.load(std::memory_order_acquire);
        if (tail == head) return false;
        e = pending.event[tail & (EventQueue::kCapacity - 1)];
        pending.tail.store(tail + 1, std::memory_order_release);
        return true;
    }

    // Latency reported to the host.
    std::uint32_t latency = 0;

    // Thread checks, fetched in init().
    const clap_host_thread_check_t *host_thread_check = nullptr;
    const clap_host_log_t *host_log = nullptr;
    const clap_host_params_t *host_params = nullptr;
    const clap_host_state_t *host_state = nullptr;
    const clap_host_timer_support_t *host_timer = nullptr;
    const clap_host_gui_t *host_gui = nullptr;

    clap_id timer_id = CLAP_INVALID_ID;
    bool timer_active = false;
    bool gui_floating = false;
    void *gui_parent = nullptr;

    // Cached normalised parameter values, so param_get can answer without
    // touching the audio thread's Synth (which is not safe from the main thread
    // if it is being processed). Updated by the plugin whenever a change is
    // applied, which keeps the GUI in step.
    std::atomic<float> norm_values[kParamCount]{};

    // True once activate() has run.
    bool activated = false;
    double sample_rate = 48000.0;
};

Plugin *self(const clap_plugin_t *p) { return static_cast<Plugin *>(p->plugin_data); }

// Applies a parameter on the audio thread (or before audio starts). This is the
// only place that writes the Synth's parameter array.
void apply_param(Plugin *pl, ParamId id, double value)
{
    const int i = static_cast<int>(id);
    if (i < 0 || i >= kParamCount) return;
    value = bassel::core::param_clamp(id, value);
    pl->synth.set_param(id, value);
    pl->norm_values[i].store(
        static_cast<float>(bassel::core::param_to_normalised(id, value)),
        std::memory_order_relaxed);

    // A loading change needs the (non-real-time) solver, so ask the host for a
    // main-thread callback. The audio thread must never run the solve itself.
    if ((id == ParamId::LoadRadius || id == ParamId::LoadDensity) && pl->host)
        pl->host->request_callback(pl->host);
}

// Records a parameter change made on the main thread. The mirror is updated
// immediately, because the widget must follow the pointer, but the audio thread
// owns the actual Synth write.
void queue_param(Plugin *pl, ParamId id, double value)
{
    const int i = static_cast<int>(id);
    if (i < 0 || i >= kParamCount) return;
    value = bassel::core::param_clamp(id, value);
    pl->norm_values[i].store(
        static_cast<float>(bassel::core::param_to_normalised(id, value)),
        std::memory_order_relaxed);

    Plugin::PendingEvent e;
    e.kind = Plugin::PendingEvent::Kind::Param;
    e.id = i;
    e.value = static_cast<float>(value);
    pl->push_event(e);
}

// ---------------------------------------------------------------------------
// Audio ports: no input, one stereo output.
// ---------------------------------------------------------------------------

std::uint32_t audio_ports_count(const clap_plugin_t *, bool is_input) { return is_input ? 0 : 1; }

bool audio_ports_get(const clap_plugin_t *, std::uint32_t index, bool is_input,
                     clap_audio_port_info_t *info)
{
    if (is_input || index != 0) return false;
    info->id = 0;
    std::snprintf(info->name, sizeof(info->name), "Output");
    info->channel_count = 2;
    info->flags = CLAP_AUDIO_PORT_IS_MAIN;
    info->port_type = CLAP_PORT_STEREO;
    info->in_place_pair = CLAP_INVALID_ID;
    return true;
}

const clap_plugin_audio_ports_t kAudioPorts = {audio_ports_count, audio_ports_get};

// ---------------------------------------------------------------------------
// Note ports: one note input, CLAP dialect.
// ---------------------------------------------------------------------------

std::uint32_t note_ports_count(const clap_plugin_t *, bool is_input) { return is_input ? 1 : 0; }

bool note_ports_get(const clap_plugin_t *, std::uint32_t index, bool is_input,
                    clap_note_port_info_t *info)
{
    if (!is_input || index != 0) return false;
    info->id = 0;
    std::snprintf(info->name, sizeof(info->name), "Notes");
    info->supported_dialects =
        CLAP_NOTE_DIALECT_CLAP | CLAP_NOTE_DIALECT_MIDI | CLAP_NOTE_DIALECT_MIDI_MPE;
    info->preferred_dialect = CLAP_NOTE_DIALECT_CLAP;
    return true;
}

const clap_plugin_note_ports_t kNotePorts = {note_ports_count, note_ports_get};

// ---------------------------------------------------------------------------
// Params
// ---------------------------------------------------------------------------

std::uint32_t params_count(const clap_plugin_t *) { return static_cast<std::uint32_t>(kParamCount); }

bool params_get_info(const clap_plugin_t *, std::uint32_t index, clap_param_info_t *out)
{
    if (index >= static_cast<std::uint32_t>(kParamCount)) return false;
    const ParamInfo *p = param_info(static_cast<ParamId>(index));
    if (!p) return false;

    std::memset(out, 0, sizeof(*out));
    out->id = index;
    out->flags = CLAP_PARAM_IS_AUTOMATABLE | CLAP_PARAM_IS_MODULATABLE;
    std::snprintf(out->name, sizeof(out->name), "%s", p->name);
    std::snprintf(out->module, sizeof(out->module), "%s", "bassel");
    out->min_value = p->min;
    out->max_value = p->max;
    out->default_value = p->def;
    return true;
}

bool params_get_value(const clap_plugin_t *plugin, clap_id id, double *out_value)
{
    Plugin *pl = self(plugin);
    if (id >= static_cast<clap_id>(kParamCount) || !out_value) return false;
    const double norm = pl->norm_values[id].load(std::memory_order_relaxed);
    *out_value = bassel::core::param_from_normalised(static_cast<ParamId>(id), norm);
    return true;
}

bool params_value_to_text(const clap_plugin_t *, clap_id id, double value, char *out,
                          std::uint32_t capacity)
{
    if (id >= static_cast<clap_id>(kParamCount)) return false;
    char buf[96];
    bassel::core::param_text(static_cast<ParamId>(id), value, buf, sizeof(buf));
    std::snprintf(out, capacity, "%s", buf);
    return true;
}

bool params_text_to_value(const clap_plugin_t *, clap_id id, const char *text, double *out)
{
    if (id >= static_cast<clap_id>(kParamCount) || !text) return false;
    const ParamInfo *p = param_info(static_cast<ParamId>(id));
    if (!p) return false;
    char *end = nullptr;
    const double v = std::strtod(text, &end);
    if (end == text) return false;
    *out = bassel::core::param_clamp(static_cast<ParamId>(id), v);
    return true;
}

void params_flush(const clap_plugin_t *plugin, const clap_input_events_t *in,
                  const clap_output_events_t *out)
{
    Plugin *pl = self(plugin);
    const std::uint32_t n = in->size(in);
    for (std::uint32_t i = 0; i < n; ++i) {
        const clap_event_header_t *hdr = in->get(in, i);
        if (!hdr || hdr->space_id != CLAP_CORE_EVENT_SPACE_ID) continue;
        if (hdr->type == CLAP_EVENT_PARAM_VALUE) {
            const auto *ev = reinterpret_cast<const clap_event_param_value_t *>(hdr);
            // flush runs on the main thread, so the Synth write must be queued.
            queue_param(pl, static_cast<ParamId>(ev->param_id), ev->value);
        }
    }
    (void)out;
}

const clap_plugin_params_t kParams = {params_count,         params_get_info,
                                      params_get_value,     params_value_to_text,
                                      params_text_to_value, params_flush};

// ---------------------------------------------------------------------------
// State: a small versioned blob of parameter values.
// ---------------------------------------------------------------------------

// Version 2 appended Wires; version 3 appended H2 Pitch and Coupling. Older
// blobs are still accepted: a parameter missing from one takes its default.
constexpr char kStateMagic[8] = {'B', 'A', 'S', 'S', 'E', 'L', '0', '3'};
constexpr char kStateMagicV2[8] = {'B', 'A', 'S', 'S', 'E', 'L', '0', '2'};
constexpr char kStateMagicV1[8] = {'B', 'A', 'S', 'S', 'E', 'L', '0', '1'};

bool state_save(const clap_plugin_t *plugin, const clap_ostream_t *stream)
{
    Plugin *pl = self(plugin);
    double values[kParamCount];
    for (int i = 0; i < kParamCount; ++i) {
        const double norm = pl->norm_values[i].load(std::memory_order_relaxed);
        values[i] = bassel::core::param_from_normalised(static_cast<ParamId>(i), norm);
    }

    char header[16];
    std::memcpy(header, kStateMagic, 8);
    const std::uint32_t count = static_cast<std::uint32_t>(kParamCount);
    std::memcpy(header + 8, &count, 4);
    std::memcpy(header + 12, &pl->latency, 4);

    if (stream->write(stream, header, sizeof(header)) != static_cast<std::int64_t>(sizeof(header)))
        return false;
    const std::int64_t bytes = static_cast<std::int64_t>(sizeof(double) * kParamCount);
    return stream->write(stream, values, static_cast<std::uint64_t>(bytes)) == bytes;
}

bool state_load(const clap_plugin_t *plugin, const clap_istream_t *stream)
{
    Plugin *pl = self(plugin);
    char header[16];
    if (stream->read(stream, header, sizeof(header)) != static_cast<std::int64_t>(sizeof(header)))
        return false;
    const bool v1 = std::memcmp(header, kStateMagicV1, 8) == 0;
    const bool v2 = std::memcmp(header, kStateMagicV2, 8) == 0;
    if (!v1 && !v2 && std::memcmp(header, kStateMagic, 8) != 0) return false;

    std::uint32_t count = 0;
    std::memcpy(&count, header + 8, 4);
    // v1 had 12 parameters, v2 had 13, v3 has kParamCount. Parameters were only
    // ever appended, so an older blob is a prefix of the current value list.
    const std::uint32_t expected =
        v1 ? static_cast<std::uint32_t>(kParamCount - 3)
           : (v2 ? static_cast<std::uint32_t>(kParamCount - 2)
                 : static_cast<std::uint32_t>(kParamCount));
    if (count != expected) return false;

    // Defaults first: an older blob has no values for the appended parameters.
    double values[kParamCount];
    for (int i = 0; i < kParamCount; ++i) {
        const ParamInfo *info = param_info(static_cast<ParamId>(i));
        values[i] = info ? info->def : 0.0;
    }
    const std::int64_t bytes = static_cast<std::int64_t>(sizeof(double) * count);
    if (stream->read(stream, values, static_cast<std::uint64_t>(bytes)) != bytes) return false;

    for (int i = 0; i < kParamCount; ++i)
        queue_param(pl, static_cast<ParamId>(i), values[i]);

    if (pl->host_params) pl->host_params->rescan(pl->host, CLAP_PARAM_RESCAN_VALUES);
    return true;
}

const clap_plugin_state_t kState = {state_save, state_load};

// ---------------------------------------------------------------------------
// Latency
// ---------------------------------------------------------------------------

std::uint32_t latency_get(const clap_plugin_t *plugin) { return self(plugin)->latency; }

const clap_plugin_latency_t kLatency = {latency_get};

// ---------------------------------------------------------------------------
// GUI
// ---------------------------------------------------------------------------

double gui_param_get(void *user, ParamId id)
{
    auto *pl = static_cast<Plugin *>(user);
    const int i = static_cast<int>(id);
    if (i < 0 || i >= kParamCount) return 0.0;
    return pl->norm_values[i].load(std::memory_order_relaxed);
}

void gui_param_changed(void *user, ParamId id, double normalised)
{
    auto *pl = static_cast<Plugin *>(user);
    const int i = static_cast<int>(id);
    if (i < 0 || i >= kParamCount) return;

    // The mirror updates immediately so the widget follows the pointer; the
    // audio thread applies the value and reports it back to the host.
    const double value = bassel::core::param_from_normalised(id, normalised);
    pl->norm_values[i].store(static_cast<float>(normalised), std::memory_order_relaxed);

    Plugin::PendingEvent e;
    e.kind = Plugin::PendingEvent::Kind::Param;
    e.id = i;
    e.value = static_cast<float>(value);
    pl->push_event(e);
}

void gui_snapshot_get(void *user, Snapshot &out)
{
    auto *pl = static_cast<Plugin *>(user);
    pl->synth.read_snapshot(out);
}

void gui_gesture_begin(void *user, ParamId id)
{
    auto *pl = static_cast<Plugin *>(user);
    Plugin::PendingEvent e;
    e.kind = Plugin::PendingEvent::Kind::GestureBegin;
    e.id = static_cast<int>(id);
    pl->push_event(e);
}

void gui_gesture_end(void *user, ParamId id)
{
    auto *pl = static_cast<Plugin *>(user);
    Plugin::PendingEvent e;
    e.kind = Plugin::PendingEvent::Kind::GestureEnd;
    e.id = static_cast<int>(id);
    pl->push_event(e);
}

void gui_closed(void *user)
{
    (void)user;
}

// A note struck from the GUI's piano. Queued exactly like a host note, because
// strike() rewrites every modal state: calling it from the main thread while the
// audio thread is inside process() is a data race, not a rare torn read.
void gui_note_on(void *user, int midi_note, float velocity)
{
    auto *pl = static_cast<Plugin *>(user);
    const double hz = bassel::core::midi_note_to_hz(midi_note);
    pl->norm_values[static_cast<int>(ParamId::Tune)].store(
        static_cast<float>(bassel::core::param_to_normalised(ParamId::Tune, hz)),
        std::memory_order_relaxed);

    Plugin::PendingEvent e;
    e.kind = Plugin::PendingEvent::Kind::NoteOn;
    e.id = midi_note;
    e.value = velocity;
    pl->push_event(e);
}

void gui_note_off(void *user, int)
{
    // A struck head rings on; the release only matters for the on-screen key
    // colour. Choking is the explicit gesture, queued like any other event.
    (void)user;
}

void gui_choke(void *user)
{
    auto *pl = static_cast<Plugin *>(user);
    Plugin::PendingEvent e;
    e.kind = Plugin::PendingEvent::Kind::Choke;
    pl->push_event(e);
}

// Loading shown by the selector, derived from the parameter mirror rather than
// from the Synth, which the main thread must not touch while audio runs.
bassel::core::Loading gui_loading(Plugin *pl)
{
    bassel::core::Loading l;
    l.load_radius = bassel::core::param_from_normalised(
        ParamId::LoadRadius, pl->norm_values[static_cast<int>(ParamId::LoadRadius)].load(
                                 std::memory_order_relaxed));
    l.density_ratio = bassel::core::param_from_normalised(
        ParamId::LoadDensity, pl->norm_values[static_cast<int>(ParamId::LoadDensity)].load(
                                  std::memory_order_relaxed));
    if (!(l.load_radius > 0.0)) l.load_radius = 0.0;
    if (!(l.density_ratio > 1.0)) l.density_ratio = 1.0;
    return l;
}

// Applies a preset from the GUI's instrument selector. Presets are parameter
// bundles, so every value goes through the same queue as a slider move; the
// audio thread owns the Synth.
void gui_apply_preset(void *user, int index)
{
    auto *pl = static_cast<Plugin *>(user);
    if (index < 0 || index >= bassel::core::preset_count()) return;

    const bassel::core::Preset &p = bassel::core::presets()[index];
    const ParamId ids[] = {ParamId::Tune,       ParamId::Decay,        ParamId::Damping,
                           ParamId::Beater,     ParamId::PitchDrop,    ParamId::StrikeRadius,
                           ParamId::LoadRadius, ParamId::LoadDensity,  ParamId::Gain,
                           ParamId::Wires,      ParamId::Kettle};
    const double values[] = {p.tune_hz,       p.decay_s,       p.damping,      p.beater,
                             p.pitch_drop_st, p.strike_radius, p.load_radius, p.load_density,
                             p.gain_db,       p.wires,         p.kettle};
    for (int i = 0; i < 11; ++i) queue_param(pl, ids[i], values[i]);
    bassel::core::log::info("preset: %s", p.name);
}

int gui_preset_index(void *user)
{
    auto *pl = static_cast<Plugin *>(user);
    return bassel::core::preset_index_for_loading(gui_loading(pl));
}

const char *gui_instrument_name(void *user)
{
    auto *pl = static_cast<Plugin *>(user);
    const int idx = bassel::core::preset_index_for_loading(gui_loading(pl));
    if (idx < 0) return "Custom";
    return bassel::core::presets()[idx].name;
}

bool gui_is_api_supported(const clap_plugin_t *, const char *api, bool is_floating)
{
    if (!api) return false;
    (void)is_floating;
    return std::strcmp(api, CLAP_WINDOW_API_WIN32) == 0;
}

bool gui_get_preferred_api(const clap_plugin_t *, const char **api, bool *is_floating)
{
    if (api) *api = CLAP_WINDOW_API_WIN32;
    if (is_floating) *is_floating = false;
    return true;
}

bool gui_create(const clap_plugin_t *plugin, const char *, bool is_floating)
{
    Plugin *pl = self(plugin);
    if (pl->gui) return true;

    // In embedded mode the host hands us its window through set_parent(); we
    // create the GL window first and adopt the parent when it arrives.
    auto *gui = new bassel::gui::Gui();
    bassel::gui::HostCallbacks cb{};
    cb.user = pl;
    cb.param_changed = gui_param_changed;
    cb.param_get = gui_param_get;
    cb.snapshot_get = gui_snapshot_get;
    cb.gesture_begin = gui_gesture_begin;
    cb.gesture_end = gui_gesture_end;
    cb.closed = gui_closed;
    cb.note_on = gui_note_on;
    cb.note_off = gui_note_off;
    cb.choke = gui_choke;
    cb.apply_preset = gui_apply_preset;
    cb.preset_index = gui_preset_index;
    cb.instrument_name = gui_instrument_name;

    // Floating GUIs own their window, so there is no parent to adopt.
    void *parent = nullptr;
    pl->gui_floating = is_floating;
    pl->gui_parent = nullptr;

    if (!gui->create(parent, 980, 640, cb)) {
        bassel::core::log::warn("plugin: gui create failed: %s", gui->last_error());
        delete gui;
        return false;
    }

    pl->gui = gui;
    return true;
}

void gui_destroy(const clap_plugin_t *plugin)
{
    Plugin *pl = self(plugin);
    if (!pl->gui) return;
    pl->gui->destroy();
    delete pl->gui;
    pl->gui = nullptr;
    pl->gui_parent = nullptr;
}

bool gui_set_scale(const clap_plugin_t *, double) { return false; }

bool gui_get_size(const clap_plugin_t *plugin, std::uint32_t *w, std::uint32_t *h)
{
    Plugin *pl = self(plugin);
    if (!pl->gui) return false;
    if (w) *w = static_cast<std::uint32_t>(pl->gui->width());
    if (h) *h = static_cast<std::uint32_t>(pl->gui->height());
    return true;
}

bool gui_can_resize(const clap_plugin_t *) { return true; }

bool gui_get_resize_hints(const clap_plugin_t *, clap_gui_resize_hints_t *hints)
{
    if (!hints) return false;
    std::memset(hints, 0, sizeof(*hints));
    hints->can_resize_horizontally = true;
    hints->can_resize_vertically = true;
    hints->preserve_aspect_ratio = false;
    hints->aspect_ratio_width = 0;
    hints->aspect_ratio_height = 0;
    return true;
}

bool gui_adjust_size(const clap_plugin_t *, std::uint32_t *w, std::uint32_t *h)
{
    if (!w || !h) return false;
    // The layout clamps to a minimum; report what we will actually use so the
    // host can size the frame to match.
    if (*w < 560) *w = 560;
    if (*h < 380) *h = 380;
    return true;
}

bool gui_set_size(const clap_plugin_t *plugin, std::uint32_t w, std::uint32_t h)
{
    Plugin *pl = self(plugin);
    if (!pl->gui) return false;
    pl->gui->set_size(static_cast<int>(w), static_cast<int>(h));
    return true;
}

bool gui_set_parent(const clap_plugin_t *plugin, const clap_window_t *window)
{
    Plugin *pl = self(plugin);
    if (!pl->gui || !window) return false;
    if (std::strcmp(window->api, CLAP_WINDOW_API_WIN32) != 0) return false;

    pl->gui_parent = window->win32;
    // The GUI was created before the host gave us a window, so the raylib
    // window is currently a floating one. Re-parent it in place.
    if (!pl->gui->attach_to_parent(window->win32)) {
        bassel::core::log::warn("plugin: set_parent failed");
        return false;
    }
    return true;
}

bool gui_set_transient(const clap_plugin_t *, const clap_window_t *) { return false; }

void gui_suggest_title(const clap_plugin_t *, const char *) {}

bool gui_show(const clap_plugin_t *plugin)
{
    Plugin *pl = self(plugin);
    if (!pl->gui) return false;
    pl->gui->set_visible(true);
    pl->gui_requested = true;

    // Start a 60 Hz timer that renders on the main thread.
    if (pl->host_timer && pl->timer_id == CLAP_INVALID_ID) {
        if (pl->host_timer->register_timer(pl->host, 16, &pl->timer_id)) {
            pl->timer_active = true;
        } else {
            bassel::core::log::warn("plugin: could not register the GUI timer");
        }
    }
    return true;
}

bool gui_hide(const clap_plugin_t *plugin)
{
    Plugin *pl = self(plugin);
    if (!pl->gui) return false;
    pl->gui->set_visible(false);
    pl->gui_requested = false;
    if (pl->host_timer && pl->timer_active && pl->timer_id != CLAP_INVALID_ID) {
        pl->host_timer->unregister_timer(pl->host, pl->timer_id);
        pl->timer_id = CLAP_INVALID_ID;
        pl->timer_active = false;
    }
    return true;
}

const clap_plugin_gui_t kGui = {
    gui_is_api_supported, gui_get_preferred_api, gui_create,
    gui_destroy,          gui_set_scale,         gui_get_size,
    gui_can_resize,       gui_get_resize_hints,  gui_adjust_size,
    gui_set_size,         gui_set_parent,        gui_set_transient,
    gui_suggest_title,    gui_show,              gui_hide,
};

// ---------------------------------------------------------------------------
// Timer: drives one GUI frame from the host's main-thread timer.
// ---------------------------------------------------------------------------

bool timer_on(const clap_plugin_t *plugin, std::uint32_t ms)
{
    Plugin *pl = self(plugin);
    if (!pl->host_timer) return false;
    if (pl->timer_id != CLAP_INVALID_ID) pl->host_timer->unregister_timer(pl->host, pl->timer_id);
    return pl->host_timer->register_timer(pl->host, ms, &pl->timer_id);
}

void timer_off(const clap_plugin_t *plugin)
{
    Plugin *pl = self(plugin);
    if (pl->host_timer && pl->timer_id != CLAP_INVALID_ID)
        pl->host_timer->unregister_timer(pl->host, pl->timer_id);
    pl->timer_id = CLAP_INVALID_ID;
    pl->timer_active = false;
}

void timer_callback(const clap_plugin_t *plugin, clap_id)
{
    Plugin *pl = self(plugin);
    // Loading changes are solved here, on the main thread. The audio thread
    // only adopts the published table.
    if (pl->synth.solve_needed()) pl->synth.solve_loading();
    if (!pl->gui || !pl->gui_requested) return;
    pl->gui->render_frame();
}

const clap_plugin_timer_support_t kTimerSupport = {timer_callback};

// ---------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------

bool plugin_init(const clap_plugin_t *plugin)
{
    Plugin *pl = self(plugin);
    pl->host_log =
        static_cast<const clap_host_log_t *>(pl->host->get_extension(pl->host, CLAP_EXT_LOG));
    pl->host_thread_check = static_cast<const clap_host_thread_check_t *>(
        pl->host->get_extension(pl->host, CLAP_EXT_THREAD_CHECK));
    pl->host_params =
        static_cast<const clap_host_params_t *>(pl->host->get_extension(pl->host, CLAP_EXT_PARAMS));
    pl->host_state =
        static_cast<const clap_host_state_t *>(pl->host->get_extension(pl->host, CLAP_EXT_STATE));
    pl->host_timer = static_cast<const clap_host_timer_support_t *>(
        pl->host->get_extension(pl->host, CLAP_EXT_TIMER_SUPPORT));
    pl->host_gui =
        static_cast<const clap_host_gui_t *>(pl->host->get_extension(pl->host, CLAP_EXT_GUI));

    for (int i = 0; i < kParamCount; ++i)
        pl->norm_values[i].store(static_cast<float>(
            bassel::core::param_to_normalised(static_cast<ParamId>(i),
                                              param_info(static_cast<ParamId>(i))->def)));
    return true;
}

void plugin_destroy(const clap_plugin_t *plugin)
{
    Plugin *pl = self(plugin);
    pl->gui_requested = false;
    gui_destroy(plugin);
    timer_off(plugin);
    delete pl;
}

bool plugin_activate(const clap_plugin_t *plugin, double sample_rate, std::uint32_t min_frames,
                     std::uint32_t max_frames)
{
    Plugin *pl = self(plugin);
    (void)min_frames;
    (void)max_frames;
    pl->sample_rate = sample_rate;
    pl->synth.set_sample_rate(sample_rate);
    pl->activated = true;
    return true;
}

void plugin_deactivate(const clap_plugin_t *plugin)
{
    Plugin *pl = self(plugin);
    pl->activated = false;
    pl->synth.reset();
}

bool plugin_start_processing(const clap_plugin_t *) { return true; }

void plugin_stop_processing(const clap_plugin_t *) {}

void plugin_reset(const clap_plugin_t *plugin) { self(plugin)->synth.reset(); }

void handle_event(Plugin *pl, const clap_event_header_t *hdr)
{
    if (hdr->space_id != CLAP_CORE_EVENT_SPACE_ID) return;

    switch (hdr->type) {
    case CLAP_EVENT_NOTE_ON: {
        const auto *ev = reinterpret_cast<const clap_event_note_t *>(hdr);
        // A note sets the head's tuning, so the plugin plays melodies as well as
        // single hits.
        const double hz = bassel::core::midi_note_to_hz(ev->key < 0 ? 36 : ev->key);
        pl->synth.set_tuning_hz(hz);
        pl->norm_values[static_cast<int>(ParamId::Tune)].store(
            static_cast<float>(bassel::core::param_to_normalised(ParamId::Tune, hz)));
        pl->synth.strike(ev->velocity > 0.0 ? ev->velocity : 1.0);
        break;
    }
    case CLAP_EVENT_NOTE_OFF:
    case CLAP_EVENT_NOTE_CHOKE:
        // The head rings freely after release; choke is the explicit hand mute.
        if (hdr->type == CLAP_EVENT_NOTE_CHOKE) pl->synth.choke();
        break;
    case CLAP_EVENT_PARAM_VALUE: {
        const auto *ev = reinterpret_cast<const clap_event_param_value_t *>(hdr);
        // This already runs on the audio thread, so no queue is needed.
        apply_param(pl, static_cast<ParamId>(ev->param_id), ev->value);
        break;
    }
    case CLAP_EVENT_PARAM_MOD:
    case CLAP_EVENT_MIDI:
    case CLAP_EVENT_MIDI2:
    case CLAP_EVENT_MIDI_SYSEX:
    case CLAP_EVENT_NOTE_EXPRESSION:
    case CLAP_EVENT_TRANSPORT:
        break;
    }
}

// Reports a parameter change made by the GUI back to the host. The event is
// queued on the audio thread's output list, which is the CLAP way to keep
// automation and the generic UI in sync without rescanning every frame.
void emit_param_event(const clap_output_events_t *out, int id, double value)
{
    if (!out) return;
    clap_event_param_value_t ev{};
    ev.header.size = sizeof(ev);
    ev.header.time = 0;
    ev.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
    ev.header.type = CLAP_EVENT_PARAM_VALUE;
    ev.param_id = static_cast<clap_id>(id);
    ev.cookie = nullptr;
    ev.note_id = -1;
    ev.port_index = -1;
    ev.channel = -1;
    ev.key = -1;
    ev.value = value;
    out->try_push(out, &ev.header);
}

void emit_gesture_event(const clap_output_events_t *out, int id, bool begin)
{
    if (!out) return;
    clap_event_param_gesture_t ev{};
    ev.header.size = sizeof(ev);
    ev.header.time = 0;
    ev.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
    ev.header.type = begin ? CLAP_EVENT_PARAM_GESTURE_BEGIN : CLAP_EVENT_PARAM_GESTURE_END;
    ev.param_id = static_cast<clap_id>(id);
    out->try_push(out, &ev.header);
}

clap_process_status plugin_process(const clap_plugin_t *plugin, const clap_process_t *process)
{
    Plugin *pl = self(plugin);

    // Drain GUI events queued since the last block. The queue is SPSC, so
    // nothing the GUI pushes during this drain can be lost.
    const clap_output_events_t *out_events = process->out_events;
    Plugin::PendingEvent ev;
    while (pl->pop_event(ev)) {
        switch (ev.kind) {
        case Plugin::PendingEvent::Kind::Param:
            apply_param(pl, static_cast<ParamId>(ev.id), ev.value);
            emit_param_event(out_events, ev.id, ev.value);
            break;
        case Plugin::PendingEvent::Kind::GestureBegin:
            emit_gesture_event(out_events, ev.id, true);
            break;
        case Plugin::PendingEvent::Kind::GestureEnd:
            emit_gesture_event(out_events, ev.id, false);
            break;
        case Plugin::PendingEvent::Kind::NoteOn:
            pl->synth.set_tuning_hz(bassel::core::midi_note_to_hz(ev.id));
            pl->synth.strike(ev.value);
            break;
        case Plugin::PendingEvent::Kind::NoteOff:
            break;
        case Plugin::PendingEvent::Kind::Choke:
            pl->synth.choke();
            break;
        }
    }

    const std::uint32_t frames = process->frames_count;
    const std::uint32_t nev = process->in_events ? process->in_events->size(process->in_events) : 0;

    // Split the block at note boundaries so a strike lands on the right sample.
    std::uint32_t next_ev = 0;
    std::uint32_t ev_frame = 0;
    if (nev > 0) {
        const auto *hdr = process->in_events->get(process->in_events, 0);
        ev_frame = hdr ? hdr->time : frames;
    }

    std::uint32_t pos = 0;
    while (pos < frames) {
        const std::uint32_t chunk_end = (next_ev < nev) ? std::min(ev_frame, frames) : frames;
        if (chunk_end > pos) {
            pl->synth.process(process->audio_outputs[0].data32[0] + pos, chunk_end - pos);
            pos = chunk_end;
        }
        while (next_ev < nev && ev_frame <= pos) {
            const auto *hdr = process->in_events->get(process->in_events, next_ev++);
            if (hdr) handle_event(pl, hdr);
            if (next_ev < nev) {
                const auto *nh = process->in_events->get(process->in_events, next_ev);
                ev_frame = nh ? nh->time : frames;
            }
        }
    }

    // Duplicate to the right channel.
    if (process->audio_outputs[0].channel_count >= 2) {
        std::memcpy(process->audio_outputs[0].data32[1], process->audio_outputs[0].data32[0],
                    sizeof(float) * frames);
    }

    return CLAP_PROCESS_CONTINUE;
}

const void *plugin_get_extension(const clap_plugin_t *, const char *id)
{
    if (!std::strcmp(id, CLAP_EXT_AUDIO_PORTS)) return &kAudioPorts;
    if (!std::strcmp(id, CLAP_EXT_NOTE_PORTS)) return &kNotePorts;
    if (!std::strcmp(id, CLAP_EXT_PARAMS)) return &kParams;
    if (!std::strcmp(id, CLAP_EXT_STATE)) return &kState;
    if (!std::strcmp(id, CLAP_EXT_LATENCY)) return &kLatency;
    if (!std::strcmp(id, CLAP_EXT_GUI)) return &kGui;
    if (!std::strcmp(id, CLAP_EXT_TIMER_SUPPORT)) return &kTimerSupport;
    return nullptr;
}

void plugin_on_main_thread(const clap_plugin_t *plugin)
{
    Plugin *pl = self(plugin);
    // The audio thread requested this callback after a loading change, so this
    // is where the solver runs.
    if (pl->synth.solve_needed()) pl->synth.solve_loading();
    // Frame rendering is driven by the timer extension; this path only renders
    // when the host has no timer support at all.
    if (pl->gui && pl->gui_requested && !pl->host_timer) pl->gui->render_frame();
}

clap_plugin_t *create_plugin(const clap_host_t *host)
{
    if (!clap_version_is_compatible(host->clap_version)) return nullptr;

    auto *pl = new (std::nothrow) Plugin();
    if (!pl) return nullptr;

    pl->host = host;
    pl->plugin.desc = &kDescriptor;
    pl->plugin.plugin_data = pl;
    pl->plugin.init = plugin_init;
    pl->plugin.destroy = plugin_destroy;
    pl->plugin.activate = plugin_activate;
    pl->plugin.deactivate = plugin_deactivate;
    pl->plugin.start_processing = plugin_start_processing;
    pl->plugin.stop_processing = plugin_stop_processing;
    pl->plugin.reset = plugin_reset;
    pl->plugin.process = plugin_process;
    pl->plugin.get_extension = plugin_get_extension;
    pl->plugin.on_main_thread = plugin_on_main_thread;
    return &pl->plugin;
}

// ---------------------------------------------------------------------------
// Factory and entry
// ---------------------------------------------------------------------------

std::uint32_t factory_count(const clap_plugin_factory_t *) { return 1; }

const clap_plugin_descriptor_t *factory_descriptor(const clap_plugin_factory_t *, std::uint32_t index)
{
    return index == 0 ? &kDescriptor : nullptr;
}

const clap_plugin_t *factory_create(const clap_plugin_factory_t *, const clap_host_t *host,
                                    const char *plugin_id)
{
    if (!plugin_id || std::strcmp(plugin_id, kDescriptor.id) != 0) return nullptr;
    return create_plugin(host);
}

const clap_plugin_factory_t kFactory = {factory_count, factory_descriptor, factory_create};

bool entry_init(const char *)
{
    bassel::core::log::init();
    bassel::core::log::info("bassel %s starting", kDescriptor.version);
    return true;
}

void entry_deinit() { bassel::core::log::shutdown(); }

const void *entry_get_factory(const char *id)
{
    if (!std::strcmp(id, CLAP_PLUGIN_FACTORY_ID)) return &kFactory;
    return nullptr;
}

} // namespace bassel_plugin

// The single exported symbol, at global scope. `extern` is required: a
// namespace-scope const object defaults to internal linkage in C++, which
// dllexport rejects.
CLAP_EXPORT extern const clap_plugin_entry_t clap_entry = {
    CLAP_VERSION_INIT,
    bassel_plugin::entry_init,
    bassel_plugin::entry_deinit,
    bassel_plugin::entry_get_factory,
};
