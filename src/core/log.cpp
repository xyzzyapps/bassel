#include "core/log.hpp"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <mutex>

#ifdef _WIN32
#include <windows.h>
#endif

namespace bassel::core::log {
namespace {

std::mutex g_mutex;
std::FILE *g_file = nullptr;
bool g_inited = false;
bool g_echo_debugger = true;
char g_path[512] = {0};
char g_message[2048];

const char *level_name(Level lvl)
{
    switch (lvl) {
    case Level::Trace: return "TRACE";
    case Level::Debug: return "DEBUG";
    case Level::Info:  return "INFO ";
    case Level::Warn:  return "WARN ";
    case Level::Error: return "ERROR";
    }
    return "?????";
}

void resolve_path(char *out, std::size_t cap)
{
    const char *env = std::getenv("BASSEL_LOG_FILE");
    if (env && *env) {
        std::snprintf(out, cap, "%s", env);
        return;
    }
    const char *tmp = std::getenv("TEMP");
    if (!tmp || !*tmp) tmp = std::getenv("TMP");
    if (!tmp || !*tmp) tmp = ".";

    const std::size_t n = std::strlen(tmp);
    const bool has_sep = n > 0 && (tmp[n - 1] == '\\' || tmp[n - 1] == '/');
    if (has_sep)
        std::snprintf(out, cap, "%sbassel.log", tmp);
    else
        std::snprintf(out, cap, "%s\\bassel.log", tmp);
}

} // namespace

const char *path() { return g_path; }

void init(const char *path_override)
{
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_inited) return;
    g_inited = true;

    if (path_override && *path_override) {
        std::snprintf(g_path, sizeof(g_path), "%s", path_override);
    } else {
        resolve_path(g_path, sizeof(g_path));
    }

    g_file = std::fopen(g_path, "w");
    if (!g_file) {
        std::snprintf(g_path, sizeof(g_path), "");
        g_echo_debugger = true;
        return;
    }
    std::setvbuf(g_file, nullptr, _IOLBF, 0);
    std::fprintf(g_file, "# bassel log\n");
}

void shutdown()
{
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_file) {
        std::fclose(g_file);
        g_file = nullptr;
    }
    g_inited = false;
}

void write(Level lvl, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(g_message, sizeof(g_message), fmt, args);
    va_end(args);

    std::lock_guard<std::mutex> lock(g_mutex);

    const std::time_t now = std::time(nullptr);
    std::tm tm_buf{};
#ifdef _WIN32
    localtime_s(&tm_buf, &now);
#else
    localtime_r(&now, &tm_buf);
#endif

    if (g_file) {
        std::fprintf(g_file, "%02d:%02d:%02d.%03d %s %s\n",
                     tm_buf.tm_hour, tm_buf.tm_min, tm_buf.tm_sec, 0,
                     level_name(lvl), g_message);
        std::fflush(g_file);
    } else if (!g_inited) {
        // Logging was never initialised: keep output visible on stderr.
        std::fprintf(stderr, "[bassel] %s %s\n", level_name(lvl), g_message);
    }

#ifdef _WIN32
    if (g_echo_debugger) {
        char line[2200];
        std::snprintf(line, sizeof(line), "[bassel] %s %s", level_name(lvl), g_message);
        OutputDebugStringA(line);
        OutputDebugStringA("\n");
    }
#endif
}

#define BASSEL_LOG_IMPL(name, lvl)                     \
    void name(const char *fmt, ...)                    \
    {                                                  \
        va_list args;                                  \
        va_start(args, fmt);                           \
        char buf[2048];                                \
        std::vsnprintf(buf, sizeof(buf), fmt, args);   \
        va_end(args);                                  \
        write(lvl, "%s", buf);                         \
    }

BASSEL_LOG_IMPL(trace, Level::Trace)
BASSEL_LOG_IMPL(debug, Level::Debug)
BASSEL_LOG_IMPL(info, Level::Info)
BASSEL_LOG_IMPL(warn, Level::Warn)
BASSEL_LOG_IMPL(error, Level::Error)

#undef BASSEL_LOG_IMPL

} // namespace bassel::core::log