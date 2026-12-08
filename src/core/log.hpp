// bassel - circular membrane (timpani/bass drum) instrument with a 3D view.
// Minimal levelled logger. NOT realtime safe: never call from the audio thread.
#pragma once

namespace bassel::core::log {

enum class Level { Trace, Debug, Info, Warn, Error };

// Opens the log sink. Passing nullptr uses $BASSEL_LOG_FILE, else
// "%TEMP%/bassel.log". Safe to call more than once; extra calls are ignored.
void init(const char *path = nullptr);

// Flushes and closes the sink.
void shutdown();

// Raw write; prefer the helpers below.
void write(Level lvl, const char *fmt, ...);

void trace(const char *fmt, ...);
void debug(const char *fmt, ...);
void info(const char *fmt, ...);
void warn(const char *fmt, ...);
void error(const char *fmt, ...);

// Path the sink resolved to, or "" when logging is disabled.
const char *path();

} // namespace bassel::core::log
