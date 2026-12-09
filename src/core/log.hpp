#pragma once

namespace bassel::core::log {

enum class Level { Trace, Debug, Info, Warn, Error };

void init(const char *path = nullptr);

void shutdown();

void write(Level lvl, const char *fmt, ...);

void trace(const char *fmt, ...);
void debug(const char *fmt, ...);
void info(const char *fmt, ...);
void warn(const char *fmt, ...);
void error(const char *fmt, ...);

const char *path();

}
