// Headless CLAP host for testing the built plugin without a DAW.
//
// Loads bassel.clap, enumerates plugins and parameters, activates the plugin,
// strikes a note, renders audio and reports statistics. Also exercises state
// save/load and the GUI extension's presence.
//
// This is the only tool that includes windows.h (for LoadLibrary) - it never
// includes raylib.h.
#include "core/log.hpp"

#include <clap/clap.h>

#include <windows.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

const clap_host_t *g_host = nullptr;
bool verbose_log = false;

// ---------------------------------------------------------------------------
// Minimal host implementation. Only the calls a plugin may make are valid.
// ---------------------------------------------------------------------------

void host_log(const clap_host_t *, clap_log_severity severity, const char *message)
{
    const char *name = "?";
    switch (severity) {
    case CLAP_LOG_DEBUG: name = "debug"; break;
    case CLAP_LOG_INFO: name = "info"; break;
    case CLAP_LOG_WARNING: name = "warn"; break;
    case CLAP_LOG_ERROR: name = "error"; break;
    case CLAP_LOG_FATAL: name = "fatal"; break;
    default: break;
    }
    // Warnings and errors always surface: a plugin complaining about a missing
    // extension is exactly the signal this harness exists to catch.
    if (verbose_log || severity >= CLAP_LOG_WARNING)
        std::printf("  [host %s] %s\n", name, message);
}

// The one host extension this harness provides: logging. Exposing it exercises
// the plugin's host-log path, which is how a real host surfaces plugin
// complaints. Everything else stays null on purpose.
clap_host_log_t g_host_log{};
bool g_host_log_ready = false;

const void *host_get_extension(const clap_host_t *, const char *id)
{
    if (id && !std::strcmp(id, CLAP_EXT_LOG)) {
        if (!g_host_log_ready) {
            g_host_log.log = host_log;
            g_host_log_ready = true;
        }
        if (verbose_log) std::printf("  [host] get_extension(%s) -> log\n", id);
        return &g_host_log;
    }
    if (verbose_log) std::printf("  [host] get_extension(%s) -> null\n", id ? id : "(null)");
    return nullptr;
}

void host_request_restart(const clap_host_t *) {}
void host_request_process(const clap_host_t *) {}
void host_request_callback(const clap_host_t *) {}

// ---------------------------------------------------------------------------
// Event list used to feed notes and parameter changes into process().
// ---------------------------------------------------------------------------

struct EventList {
    clap_input_events_t iface{};
    std::vector<const clap_event_header_t *> events;
};

std::uint32_t ev_size(const clap_input_events_t *list)
{
    return static_cast<std::uint32_t>(reinterpret_cast<const EventList *>(list->ctx)->events.size());
}

const clap_event_header_t *ev_get(const clap_input_events_t *list, std::uint32_t index)
{
    const auto *el = reinterpret_cast<const EventList *>(list->ctx);
    return index < el->events.size() ? el->events[index] : nullptr;
}

bool out_push(const clap_output_events_t *, const clap_event_header_t *) { return true; }

EventList make_event_list()
{
    EventList el;
    el.iface.ctx = &el;
    el.iface.size = ev_size;
    el.iface.get = ev_get;
    return el;
}

} // namespace

int main(int argc, char **argv)
{
    bassel::core::log::init();

    const char *path = (argc > 1) ? argv[1] : "build/bassel.clap";
    const bool verbose = argc > 2 && std::strcmp(argv[2], "-v") == 0;
    verbose_log = verbose;

    HMODULE mod = LoadLibraryA(path);
    if (!mod) {
        std::printf("cannot load %s (error %lu)\n", path, GetLastError());
        return 1;
    }
    std::printf("loaded %s\n", path);

    auto *entry = static_cast<const clap_plugin_entry_t *>(
        reinterpret_cast<const void *>(GetProcAddress(mod, "clap_entry")));
    if (!entry) {
        std::printf("no clap_entry symbol\n");
        return 1;
    }
    if (!clap_version_is_compatible(entry->clap_version)) {
        std::printf("incompatible CLAP version %d.%d.%d\n", entry->clap_version.major,
                    entry->clap_version.minor, entry->clap_version.revision);
        return 1;
    }
    std::printf("clap %d.%d.%d\n", entry->clap_version.major, entry->clap_version.minor,
                entry->clap_version.revision);

    if (!entry->init(path)) {
        std::printf("entry init failed\n");
        return 1;
    }

    const auto *factory =
        static_cast<const clap_plugin_factory_t *>(entry->get_factory(CLAP_PLUGIN_FACTORY_ID));
    if (!factory) {
        std::printf("no plugin factory\n");
        return 1;
    }

    const std::uint32_t count = factory->get_plugin_count(factory);
    std::printf("%u plugin(s)\n", count);
    for (std::uint32_t i = 0; i < count; ++i) {
        const clap_plugin_descriptor_t *d = factory->get_plugin_descriptor(factory, i);
        std::printf("  [%u] id=%s name=%s version=%s\n", i, d->id, d->name, d->version);
    }
    if (count == 0) return 1;

    const clap_plugin_descriptor_t *desc = factory->get_plugin_descriptor(factory, 0);

    clap_host_t host{};
    host.clap_version = CLAP_VERSION_INIT;
    host.name = "bassel_host";
    host.vendor = "bassel";
    host.url = "";
    host.version = "0.1.0";
    host.get_extension = host_get_extension;
    host.request_restart = host_request_restart;
    host.request_process = host_request_process;
    host.request_callback = host_request_callback;
    g_host = &host;

    const clap_plugin_t *plugin = factory->create_plugin(factory, &host, desc->id);
    if (!plugin) {
        std::printf("create_plugin failed\n");
        return 1;
    }
    if (!plugin->init(plugin)) {
        std::printf("plugin init failed\n");
        return 1;
    }
    std::printf("created %s\n", desc->name);

    // Extensions worth knowing about.
    const char *exts[] = {CLAP_EXT_AUDIO_PORTS,  CLAP_EXT_NOTE_PORTS, CLAP_EXT_PARAMS,
                          CLAP_EXT_STATE,        CLAP_EXT_LATENCY,    CLAP_EXT_GUI,
                          CLAP_EXT_TIMER_SUPPORT};
    for (const char *e : exts)
        std::printf("  ext %-22s %s\n", e, plugin->get_extension(plugin, e) ? "yes" : "no");

    // Audio ports.
    const auto *ports =
        static_cast<const clap_plugin_audio_ports_t *>(plugin->get_extension(plugin, CLAP_EXT_AUDIO_PORTS));
    if (ports) {
        std::printf("  inputs=%u outputs=%u\n", ports->count(plugin, true), ports->count(plugin, false));
        for (std::uint32_t i = 0; i < ports->count(plugin, false); ++i) {
            clap_audio_port_info_t info{};
            if (ports->get(plugin, i, false, &info))
                std::printf("  out[%u] %s channels=%u\n", i, info.name, info.channel_count);
        }
    }

    // Params.
    const auto *params =
        static_cast<const clap_plugin_params_t *>(plugin->get_extension(plugin, CLAP_EXT_PARAMS));
    if (!params) {
        std::printf("no params extension - cannot configure\n");
        return 1;
    }
    const std::uint32_t nparams = params->count(plugin);
    std::printf("%u params\n", nparams);
    for (std::uint32_t i = 0; i < nparams; ++i) {
        clap_param_info_t info{};
        if (!params->get_info(plugin, i, &info)) continue;
        char text[96];
        params->value_to_text(plugin, info.id, info.default_value, text, sizeof(text));
        if (verbose)
            std::printf("  [%2u] %-14s %.3f..%.3f def %.3f = %s\n", i, info.name, info.min_value,
                        info.max_value, info.default_value, text);
        else
            std::printf("  %-14s def %s\n", info.name, text);
    }

    // Activate and render.
    const std::uint32_t kBlock = 512;
    if (!plugin->activate(plugin, 48000.0, 1, kBlock)) {
        std::printf("activate failed\n");
        return 1;
    }
    if (!plugin->start_processing(plugin)) {
        std::printf("start_processing failed\n");
        return 1;
    }

    std::vector<float> left(kBlock), right(kBlock);
    EventList events = make_event_list();

    clap_event_note_t note_on{};
    note_on.header.size = sizeof(note_on);
    note_on.header.time = 0;
    note_on.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
    note_on.header.type = CLAP_EVENT_NOTE_ON;
    note_on.note_id = -1;
    note_on.port_index = 0;
    note_on.channel = 0;
    note_on.key = 36; // C1, a plausible timpani note
    note_on.velocity = 1.0;

    events.events.clear();
    events.events.push_back(&note_on.header);

    clap_output_events_t out_iface{};
    out_iface.ctx = nullptr;
    out_iface.try_push = out_push;

    double peak = 0.0;
    double sumsq = 0.0;
    std::size_t frames_total = 0;
    bool all_finite = true;

    const int blocks = static_cast<int>(48000.0 * 2.0 / kBlock);
    for (int b = 0; b < blocks; ++b) {
        for (std::uint32_t i = 0; i < kBlock; ++i) {
            left[i] = 0.0f;
            right[i] = 0.0f;
        }

        float *chans[2] = {left.data(), right.data()};
        clap_audio_buffer_t out{};
        out.data32 = chans;
        out.data64 = nullptr;
        out.channel_count = 2;
        out.latency = 0;
        out.constant_mask = 0;

        clap_process_t process{};
        process.steady_time = static_cast<std::int64_t>(frames_total);
        process.frames_count = kBlock;
        process.transport = nullptr;
        process.audio_inputs = nullptr;
        process.audio_outputs = &out;
        process.audio_inputs_count = 0;
        process.audio_outputs_count = 1;
        process.in_events = &events.iface;
        process.out_events = &out_iface;

        const clap_process_status st = plugin->process(plugin, &process);
        if (st == CLAP_PROCESS_ERROR) {
            std::printf("process returned error at block %d\n", b);
            return 1;
        }

        for (std::uint32_t i = 0; i < kBlock; ++i) {
            const double v = left[i];
            if (!std::isfinite(v)) all_finite = false;
            const double a = std::fabs(v);
            if (a > peak) peak = a;
            sumsq += v * v;
        }
        frames_total += kBlock;

        // The note event applies only to the first block.
        events.events.clear();
    }

    const double rms = std::sqrt(sumsq / static_cast<double>(frames_total));
    std::printf("\nrender: %zu frames, peak %.4f, rms %.5f, finite=%s\n", frames_total, peak, rms,
                all_finite ? "yes" : "NO");

    // State round-trip. A memory stream is enough to prove the format works, and
// unlike checking "the extension exists" it would catch a broken serialiser.
    const auto *state = static_cast<const clap_plugin_state_t *>(
        plugin->get_extension(plugin, CLAP_EXT_STATE));
    if (state) {
        std::printf("state extension present\n");

        // Provide a memory-backed stream pair.
        struct MemStream {
            clap_ostream_t out{};
            clap_istream_t in{};
            std::vector<char> data;
            std::size_t pos = 0;
        } mem;

        mem.out.ctx = &mem;
        mem.out.write = [](const clap_ostream_t *s, const void *buf, std::uint64_t size) -> std::int64_t {
            auto *m = static_cast<MemStream *>(s->ctx);
            const auto *p = static_cast<const char *>(buf);
            m->data.insert(m->data.end(), p, p + size);
            return static_cast<std::int64_t>(size);
        };
        mem.in.ctx = &mem;
        mem.in.read = [](const clap_istream_t *s, void *buf, std::uint64_t size) -> std::int64_t {
            auto *m = static_cast<MemStream *>(s->ctx);
            const std::size_t avail = m->data.size() - m->pos;
            const std::size_t n = (size < avail) ? static_cast<std::size_t>(size) : avail;
            std::memcpy(buf, m->data.data() + m->pos, n);
            m->pos += n;
            return static_cast<std::int64_t>(n);
        };

        const bool saved = state->save(plugin, &mem.out);
        std::printf("state save: %s (%zu bytes)\n", saved ? "ok" : "failed", mem.data.size());

        mem.pos = 0;
        const bool loaded = saved && state->load(plugin, &mem.in);
        std::printf("state load: %s\n", loaded ? "ok" : "failed");
        if (!saved || !loaded) {
            std::printf("state round-trip FAILED\n");
            return 1;
        }

        // A truncated stream must be rejected, not silently accepted.
        mem.pos = 0;
        mem.data.resize(4);
        const bool rejected = state->load(plugin, &mem.in);
        std::printf("truncated state rejected: %s\n", rejected ? "NO (bug)" : "yes");
        if (rejected) {
            std::printf("state validation FAILED\n");
            return 1;
        }
    }

    const auto *latency =
        static_cast<const clap_plugin_latency_t *>(plugin->get_extension(plugin, CLAP_EXT_LATENCY));
    if (latency) std::printf("latency: %u samples\n", latency->get(plugin));

    plugin->stop_processing(plugin);
    plugin->deactivate(plugin);
    plugin->destroy(plugin);
    entry->deinit();

    FreeLibrary(mod);
    bassel::core::log::shutdown();

    const bool ok = all_finite && peak > 0.0 && peak < 4.0;
    std::printf("%s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
