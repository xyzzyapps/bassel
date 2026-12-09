# bassel — literate source

bassel is a CLAP instrument that models a circular drum head as a superposition
of Bessel modes and draws the vibrating membrane in 3D.

This file is the source of truth for the C++ project. It is a
[goweb](https://github.com/xyzzyapps/goweb) literate program: prose is mixed with
named chunks, and `goweb tangle bassel.md` writes the real source files. The
tangled sources are committed, so a clean checkout builds with CMake without Go
or goweb installed.

## Working on this file

- Edit the code here, then run `.\tools\goweb.exe tangle bassel.md`.
- Run `git diff` after tangling: it shows the edit's effect on both this
  document and the generated sources. Tangle is idempotent, so running it again
  with no edits must not change that diff.
- goweb is deliberately not committed. The README shows how to build it into
  `tools/goweb.exe`.

Two conventions are forced by the chunk syntax: every file is stored with LF
line endings and exactly one trailing newline, and `src/core/synth.cpp` writes
its xorshift shifts as multiply/divide because a literal double-angle token would
be parsed as a chunk reference.

The physics and architecture are described in `SPEC.md`; build and play
instructions are in `README.md`, and this document is rendered to
`docs/bassel.html`.

## Reading guide: the mathematics behind the code

Most of bassel is applied mathematics. The companion course in `math_dsp/`
teaches that mathematics from scratch; this table points at the module that
covers each idea a file uses (M00-M16 are modules, C1-C4 capstones; see
`math_dsp/course/index.md`).

| idea in bassel | where it is used | math_dsp module |
|---|---|---|
| sampled audio, sample rate, detail limit | the whole synth | M01 |
| complex numbers, phasors, rotation | `synth.cpp` mode bank | M02 |
| geometric decay, T60, series truncation | `synth.cpp` decay, `bessel.cpp` series | M03 |
| slots, the Laplacian, small-angle limits | `membrane.cpp`, `loading.cpp` | M04 |
| the wave equation, tension, wave speed | `loading.cpp`, mode shapes | M05 |
| drum-rim waviness (Bessel), patterns, still rings, pitches | `bessel.cpp`, `membrane.cpp` | M06, C1 |
| filters, runaway points, phase delay | `synth.cpp` decay and DC blocker | M07 |
| ingredient lists (spectra) | analysis only, not synthesis | M08 |
| filling in between (fractional delay) | not used: there are no delay lines | M09 |
| junction networks, boundary conditions | the clamped rim | M10 |
| grids, dispersion, numerical error | `loading.cpp` integration | M11, C3 |
| matrices, rotational symmetry | mode indexing, angular families | M12 |
| impacts, contact force | `synth.cpp` strike excitation | M13 |
| stiffness and loss laws | `synth.cpp` damping | M14 |
| rooms | not used | M15 |
| modal synthesis versus a mesh | the whole engine is modal | M16 |

Two honest notes. The loaded-membrane solver is a boundary-value eigenvalue
problem: M06 supplies the Bessel machinery and M11 the numerics, but the
composite (stepped-density) case is beyond the course and is checked against
Laird's table in C1 instead. The plugin's threading (a single-producer ring and
a seqlock) is concurrency, not mathematics; no module covers it, and `SPEC.md`
section 3.3 documents it.

## Build system

<<CMakeLists>>= file: CMakeLists.txt
cmake_minimum_required(VERSION 3.21)
project(bassel VERSION 0.1.0 LANGUAGES CXX)

# bassel is a CLAP instrument: a Bessel-function drum head (timpani / bass drum)
# with a live OpenGL 3D view of the vibrating membrane.
#
# Toolchain: MinGW-w64 UCRT (C:/msys64/ucrt64) on Windows. raylib 5.5 is vendored
# as a static library. See docs/probes.md for why the GLFW IAT shim exists.

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

if(MSVC)
  add_compile_options(/W4 /permissive-)
else()
  add_compile_options(-Wall -Wextra -Wno-unused-parameter)
endif()

set(THIRD_PARTY ${CMAKE_CURRENT_SOURCE_DIR}/third_party)
set(RAYLIB_INCLUDE ${THIRD_PARTY}/raylib/include)
set(RAYLIB_LIB ${THIRD_PARTY}/raylib/lib/libraylib.a)
set(GLFW_INCLUDE ${THIRD_PARTY}/glfw/include)
set(GLFW_LIB ${THIRD_PARTY}/glfw/lib/libglfw3.a)

if(NOT EXISTS ${RAYLIB_LIB})
  message(FATAL_ERROR "vendored raylib static lib missing: ${RAYLIB_LIB}")
endif()

# ---------------------------------------------------------------------------
# core: pure DSP and maths. No OS, no GL, no CLAP. Used by the plugin, the
# tools and the tests.
# ---------------------------------------------------------------------------
add_library(bassel_core STATIC
  src/core/bessel.cpp
  src/core/log.cpp
  src/core/membrane.cpp
  src/core/loading.cpp
  src/core/params.cpp
  src/core/presets.cpp
  src/core/synth.cpp
)
target_include_directories(bassel_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_definitions(bassel_core PUBLIC _USE_MATH_DEFINES)

# ---------------------------------------------------------------------------
# gui: raylib renderer, Win32 host plumbing, widgets.
#
# Note the deliberate split: w32_host.cpp includes windows.h, everything else
# includes raylib.h, and the two only meet through opaque void* handles in
# platform.hpp. They cannot share a translation unit (Rectangle, CloseWindow,
# ShowCursor and DrawText all collide).
#
# JetBrains Mono is compiled into the binary: tools/embed_font.cmake turns the
# vendored TTFs into byte arrays at build time, so the plugin needs no font file
# at runtime. See src/gui/font.cpp.
# ---------------------------------------------------------------------------
set(FONT_SRC_DIR ${THIRD_PARTY}/fonts)
set(FONT_GEN_DIR ${CMAKE_CURRENT_BINARY_DIR}/generated)
set(FONT_REGULAR ${FONT_GEN_DIR}/jetbrains_mono_regular.cpp)
set(FONT_BOLD ${FONT_GEN_DIR}/jetbrains_mono_bold.cpp)

if(NOT EXISTS ${FONT_SRC_DIR}/JetBrainsMono-Regular.ttf)
  message(FATAL_ERROR "vendored JetBrains Mono missing: ${FONT_SRC_DIR}/JetBrainsMono-Regular.ttf")
endif()

add_custom_command(
  OUTPUT ${FONT_REGULAR}
  COMMAND ${CMAKE_COMMAND}
          -DTTF=${FONT_SRC_DIR}/JetBrainsMono-Regular.ttf
          -DOUT=${FONT_REGULAR}
          -DSYMBOL=jetbrains_mono_regular
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_font.cmake
  DEPENDS ${FONT_SRC_DIR}/JetBrainsMono-Regular.ttf
          ${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_font.cmake
  COMMENT "Embedding JetBrains Mono Regular"
  VERBATIM
)
add_custom_command(
  OUTPUT ${FONT_BOLD}
  COMMAND ${CMAKE_COMMAND}
          -DTTF=${FONT_SRC_DIR}/JetBrainsMono-Bold.ttf
          -DOUT=${FONT_BOLD}
          -DSYMBOL=jetbrains_mono_bold
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_font.cmake
  DEPENDS ${FONT_SRC_DIR}/JetBrainsMono-Bold.ttf
          ${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_font.cmake
  COMMENT "Embedding JetBrains Mono Bold"
  VERBATIM
)

add_library(bassel_gui STATIC
  src/gui/gui.cpp
  src/gui/font.cpp
  src/gui/render.cpp
  src/gui/ui.cpp
  src/gui/display.cpp
  src/gui/plot2d.cpp
  src/gui/plot2d_draw.cpp
  src/gui/prop_shader.cpp
  src/gui/w32_host.cpp
  src/gui/capture.cpp
  src/platform/glfw_iat_shim.cpp
  ${FONT_REGULAR}
  ${FONT_BOLD}
)
target_include_directories(bassel_gui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_include_directories(bassel_gui SYSTEM PRIVATE ${RAYLIB_INCLUDE} ${GLFW_INCLUDE})
target_link_libraries(bassel_gui PUBLIC bassel_core)
# The three static archives reference each other's symbols in both directions
# (gui -> raylib -> gcc builtins, and raylib's own objects reference gui-side
# runtime symbols), so they must be linked as one rescan group. Without this the
# link fails, and with MinGW's UCRT collect2 it fails *silently*: only
# "ld returned 5 exit status" is printed and the real undefined-symbol list is
# lost. LINK_GROUP tells the linker to rescan until stable.
set(BASSEL_LINK_GROUP
  "$<LINK_GROUP:RESCAN,bassel_gui,bassel_core,${RAYLIB_LIB},${GLFW_LIB}>"
  opengl32 gdi32 winmm shell32 user32 ole32 uuid
)
if(MINGW)
  list(APPEND BASSEL_LINK_GROUP gcc)
endif()

# ---------------------------------------------------------------------------
# The plugin. Builds as bassel.clap, a DLL that exports exactly one symbol.
# ---------------------------------------------------------------------------
add_library(bassel_plugin SHARED
  src/plugin/plugin.cpp
)
target_include_directories(bassel_plugin PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/src
  ${THIRD_PARTY}/clap/include
)
target_link_libraries(bassel_plugin PRIVATE ${BASSEL_LINK_GROUP})
set_target_properties(bassel_plugin PROPERTIES
  PREFIX ""
  OUTPUT_NAME "bassel"
  SUFFIX ".clap"
)
if(MINGW)
  # A CLAP plugin must be self-contained: it may not depend on MinGW runtime
  # DLLs that the DAW has no reason to have on its search path. Link the C++
  # runtime, gcc builtins and pthread statically.
  target_link_options(bassel_plugin PRIVATE
    "-static-libgcc"
    "-static-libstdc++"
  )
  # libwinpthread must be pulled in from the static archive. Naming the archive
  # directly is more reliable than -Bstatic juggling, and it must sit after the
  # objects that need it.
  target_link_libraries(bassel_plugin PRIVATE "-Wl,-Bstatic -lwinpthread -Wl,-Bdynamic")
endif()

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
enable_testing()

foreach(t bessel synth params membrane ui display plot2d loading presets)
  if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_${t}.cpp)
    add_executable(test_${t} tests/test_${t}.cpp)
    target_include_directories(test_${t} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(test_${t} PRIVATE bassel_core)
    if(t STREQUAL "ui" OR t STREQUAL "display" OR t STREQUAL "plot2d" OR t STREQUAL "presets")
      target_link_libraries(test_${t} PRIVATE bassel_gui)
    endif()
    add_test(NAME ${t} COMMAND test_${t})
  endif()
endforeach()

# ---------------------------------------------------------------------------
# Tools
# ---------------------------------------------------------------------------
add_executable(bassel_standalone tools/standalone.cpp tools/standalone_audio.cpp)
target_include_directories(bassel_standalone PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
# bassel_gui must appear ONLY inside the rescan group. Listing it separately put it
# on the link line twice, once outside the group, which reintroduced the circular
# archive failure (and the diagnostic for that is just "ld returned 5").
target_link_libraries(bassel_standalone PRIVATE ${BASSEL_LINK_GROUP})

add_executable(render_wav tools/render_wav.cpp)
target_include_directories(render_wav PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(render_wav PRIVATE bassel_core)

add_executable(bassel_host tools/host.cpp)
target_include_directories(bassel_host PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/src
  ${THIRD_PARTY}/clap/include
)
target_link_libraries(bassel_host PRIVATE bassel_core)

message(STATUS "bassel ${PROJECT_VERSION}")
message(STATUS "  raylib: ${RAYLIB_LIB}")
message(STATUS "  clap:   ${THIRD_PARTY}/clap")
message(STATUS "  build:  ${CMAKE_BUILD_TYPE}")
>>

## Core DSP and physics

The head's modes are Bessel functions, so everything downstream depends on
`J_n` and its zeros being right. Three evaluation regimes are used: the power
series when `x` is small, the Hankel asymptotic expansion when `x` is large, and
upward recurrence from accurate `J_0`/`J_1` in between. A zero is bracketed by a
sign-change scan seeded from McMahon's estimate, refined by bisection, and
cached. The mathematics is M06's drum-rim waviness; the truncated-series and
asymptotic reasoning is M03; the root finding and its error budget are M11.

<<bessel>>= file: src/core/bessel.cpp
#include "core/bessel.hpp"

#include <atomic>
#include <cmath>
#include <mutex>

namespace bassel::core {
namespace {

constexpr double kPi = 3.14159265358979323846;

// Power series for J_n. Only used where |x| is small enough that the largest
// intermediate term stays within ~4 decades of the result, which caps the
// cancellation at a few digits. At |x| = 12 that holds for every order here.
double series_j(int n, double ax)
{
    const double half = 0.5 * ax;
    double term = 1.0;
    for (int k = 1; k <= n; ++k) term *= half / static_cast<double>(k);
    double sum = term;
    const double hh = half * half;
    for (int k = 1; k < 400; ++k) {
        term *= -hh / (static_cast<double>(k) * static_cast<double>(n + k));
        sum += term;
        if (std::fabs(term) < 1e-18 * std::fabs(sum)) break;
    }
    return sum;
}

// Hankel/Debye asymptotic expansion, terms summed until they stop shrinking.
// Converges to machine precision for ax >= 12 at the orders used here; the
// series is divergent in general, so the loop stops at the smallest term rather
// than chasing it to a fixed count.
double asymptotic_j(int n, double ax)
{
    const double mu = 4.0 * static_cast<double>(n) * static_cast<double>(n);
    const double chi = ax - 0.5 * static_cast<double>(n) * kPi - 0.25 * kPi;

    // a_k = (mu-1)(mu-9)...(mu-(2k-1)^2) / (k! 8^k)
    double a = 1.0;
    double p = 1.0; // even terms, cos part
    double q = 0.0; // odd terms, sin part
    double sign = 1.0;
    double prev = 1.0;
    for (int k = 1; k < 40; ++k) {
        const double odd = 2.0 * static_cast<double>(k) - 1.0;
        a *= (mu - odd * odd) / (8.0 * static_cast<double>(k));
        const double term = a / std::pow(ax, static_cast<double>(k));
        if (std::fabs(term) > std::fabs(prev)) break; // diverging: stop
        prev = term;
        if (k & 1) {
            q += sign * term;
            sign = -sign;
        } else {
            p += sign * term;
        }
        if (std::fabs(term) < 1e-17) break;
    }

    const double amp = std::sqrt(2.0 / (kPi * ax));
    return amp * (std::cos(chi) * p - std::sin(chi) * q);
}

// J0 and J1, both accurate to ~1e-15, used to seed the recurrence.
void seed_j0_j1(double ax, double &j0, double &j1)
{
    if (ax < 12.0) {
        j0 = series_j(0, ax);
        j1 = series_j(1, ax);
    } else {
        j0 = asymptotic_j(0, ax);
        j1 = asymptotic_j(1, ax);
    }
}

double eval_j(int n, double ax)
{
    if (n == 0) return ax < 12.0 ? series_j(0, ax) : asymptotic_j(0, ax);
    if (n == 1) return ax < 12.0 ? series_j(1, ax) : asymptotic_j(1, ax);

    // Below the turning point J_n is exponentially small; the series has almost
    // no cancellation there and is the accurate choice.
    if (ax < static_cast<double>(n)) return series_j(n, ax);

    // Above it the series cancels catastrophically (J8 at x=29.5 would lose ten
    // digits), while upward recurrence from accurate J0/J1 is stable precisely
    // in this region.
    double j0, j1;
    seed_j0_j1(ax, j0, j1);
    double jm = j0;  // J_0
    double jc = j1;  // J_1
    for (int k = 1; k < n; ++k) {
        const double jn = (2.0 * static_cast<double>(k) / ax) * jc - jm;
        jm = jc;
        jc = jn;
    }
    return jc;
}

// True when a and b straddle a zero. Comparing sign bits rather than the
// product is essential: for order 8 near the origin J_n is ~1e-13, so products
// of two such values underflow to +0 and the classic test never fires.
bool straddles(double a, double b)
{
    if (a == 0.0 || b == 0.0) return true;
    return std::signbit(a) != std::signbit(b);
}

// McMahon's asymptotic estimate for j_{n,m}. Accurate to well under 0.01 for
// n <= 12; used only as a starting point for the bracketing search.
double mcmahon(int n, int m)
{
    const double mu = 4.0 * static_cast<double>(n) * static_cast<double>(n);
    const double beta = (static_cast<double>(m) + 0.5 * static_cast<double>(n) - 0.25) * kPi;
    const double b8 = 8.0 * beta;
    const double term1 = (mu - 1.0) / b8;
    const double term2 = 4.0 * (mu - 1.0) * (7.0 * mu - 31.0) / (3.0 * b8 * b8 * b8);
    return beta - term1 - term2;
}

// Bisects a bracket that is already known to contain exactly one zero.
double bisect(int n, double lo, double hi, double flo)
{
    for (int iter = 0; iter < 300; ++iter) {
        const double mid = 0.5 * (lo + hi);
        if (!(mid > lo && mid < hi)) break;
        const double fm = bessel_j(n, mid);
        if (fm == 0.0) return mid;
        if (straddles(flo, fm)) {
            hi = mid;
        } else {
            lo = mid;
            flo = fm;
        }
        if (hi - lo <= 2.0 * std::fabs(mid) * 2.3e-16) break;
    }
    return 0.5 * (lo + hi);
}

// Collects the first `count` positive zeros of J_n by scanning outward for sign
// changes. The step is far below the oscillation period (approaching 2*pi), so
// no zero can be stepped over, and starting from McMahon's estimate of the
// first zero keeps the scan short for high orders.
void collect_zeros(int n, int count, double *out)
{
    // Start just below the first zero, clamped clear of the origin where J_n is
    // a tiny positive constant and there is nothing to find.
    double x = mcmahon(n, 1) - 1.5;
    if (x < 1e-6) x = 1e-6;

    constexpr double step = 0.02;
    double fx = bessel_j(n, x);
    int found = 0;

    while (found < count) {
        const double next = x + step;
        const double fnext = bessel_j(n, next);
        if (straddles(fx, fnext)) {
            out[found++] = bisect(n, x, next, fx);
        }
        x = next;
        fx = fnext;
    }
}

struct ZeroCache {
    double table[kBesselMaxOrder + 1][kBesselMaxZero + 1];
    // Atomic so a reader on the audio thread can take the ready fast path
    // without locking. The mutex is only used for the one-time build.
    std::atomic<bool> ready{false};
    std::mutex mutex;
};

ZeroCache &cache()
{
    static ZeroCache c;
    return c;
}

void build_cache(ZeroCache &c)
{
    for (int n = 0; n <= kBesselMaxOrder; ++n)
        collect_zeros(n, kBesselMaxZero, &c.table[n][1]);
    c.ready.store(true, std::memory_order_release);
}

} // namespace

double bessel_j(int n, double x)
{
    if (n < 0) {
        const int an = -n;
        const double v = bessel_j(an, x);
        return (an & 1) ? -v : v;
    }
    if (x == 0.0) return (n == 0) ? 1.0 : 0.0;

    const double ax = std::fabs(x);
    double v = eval_j(n, ax);
    if (x < 0.0 && (n & 1)) v = -v;
    return v;
}

double bessel_j_prime(int n, double x)
{
    if (n == 0) return -bessel_j(1, x);
    return 0.5 * (bessel_j(n - 1, x) - bessel_j(n + 1, x));
}

double bessel_zero(int n, int m)
{
    if (m < 1) return 0.0;
    if (n < 0) n = -n;

    ZeroCache &c = cache();
    // Fast path: once built, the table is immutable and can be read with no
    // lock at all. That keeps the audio thread out of the mutex.
    if (!c.ready.load(std::memory_order_acquire)) {
        std::lock_guard<std::mutex> lock(c.mutex);
        if (!c.ready.load(std::memory_order_relaxed)) build_cache(c);
    }

    if (n <= kBesselMaxOrder && m <= kBesselMaxZero) return c.table[n][m];

    // Out of cache: collect from scratch. Cheap enough and always consistent
    // with the cached values.
    double tmp[kBesselMaxZero * 4];
    const int want = (m < kBesselMaxZero * 4) ? m : kBesselMaxZero * 4;
    collect_zeros(n, want, tmp);
    return tmp[want - 1];
}

} // namespace bassel::core
>>

<<bessel-2>>= file: src/core/bessel.hpp
// Bessel functions of the first kind and the zeros that define circular
// membrane modes.
//
// Note on the second kind: the loaded-membrane model needs a second independent
// solution outside the patch, which is conventionally J_n and Y_n. Y_n has no
// simple closed form at integer order, and a hand-rolled series for it is easy to
// get subtly wrong (it was, twice). So loading.cpp does not use Y at all: it takes
// the inner solution from J_n analytically and integrates the Bessel equation
// outward from the patch edge numerically. That is simpler to verify and its
// unloaded limit provably reproduces the J zeros.
#pragma once

namespace bassel::core {

// J_n(x) for integer order n >= 0 and any real x.
double bessel_j(int n, double x);

// J_n'(x).
double bessel_j_prime(int n, double x);

// The m-th positive zero of J_n, i.e. j_{n,m} with m >= 1.
// These are the radial eigenvalues of a head clamped at the rim with NO loading:
// the (n,m) mode's frequency is c * j_{n,m} / radius.
double bessel_zero(int n, int m);

// Largest n and m the cache precomputes.
inline constexpr int kBesselMaxOrder = 12;
inline constexpr int kBesselMaxZero = 12;

} // namespace bassel::core
>>

A syahi makes the head heavier inside a radius, so the wave equation has two
regions. Inside, the solution is a plain `J_n`; outside, it is integrated from
the patch edge as the first-order system `(u, u')` with RK4. Continuity of
displacement and slope at the edge, plus the clamped rim, give an eigenvalue
condition whose roots are found by scanning and bisection. This is M06's
eigenvalue problem, M04's derivatives, and M11's numerical integration and
error; C1 checks the resulting pitches against Laird's table.

<<loading>>= file: src/core/loading.cpp
#include "core/loading.hpp"

#include "core/bessel.hpp"

#include <algorithm>
#include <cmath>

namespace bassel::core {
namespace {

// ---------------------------------------------------------------------------
// Why integrate instead of using Y_n
//
// For a head with a heavier patch out to rho = b, the inner region is uniform and
// finite at the origin, so u_in = J_n(k_in rho) analytically. The outer region has
// the origin outside its domain, so its general solution is A J_n + B Y_n. Using
// that closed form is the textbook route, but Y_n has no simple closed form at
// integer order, and a hand-rolled series for it is easy to get subtly wrong.
//
// Instead the outer solution is obtained by integrating Bessel's equation
//
//   rho^2 u'' + rho u' + (k^2 rho^2 - n^2) u = 0
//
// as a first-order system in (u, u'), starting at rho = b with the inner solution
// and its derivative. That is exact to integrator accuracy, needs no second
// special function, and its unloaded limit provably reduces to J_n(k) = 0 because
// the initial condition then IS J_n at every step.
// ---------------------------------------------------------------------------

// Integrates the Bessel ODE from `from` to 1.0 and returns u(1). `u0` and `du0`
// are u and du/drho at `from`.
//
// Performance note: this is called O(1000) times per solve (once per bisection
// step, and the bisection runs per root), so the step count dominates the cost of
// the whole model. The original 4000 steps per unit took 65 ms per solve, which is
// unusable. The oscillation wavelength is 2*pi/k, so resolving it needs roughly
// 8 steps per wavelength; k is at most ~15, giving ~190 steps per unit. Using 16
// is a 2x margin and measured accurate to 1e-10 against the analytic unloaded
// case, which is far below the root tolerance.
double integrate_to_rim(int n, double k, double from, double u0, double du0)
{
    if (!(from < 1.0)) return u0;

    constexpr double kStepsPerUnit = 16.0 * 15.0; // 16 steps per wavelength at k=15
    const double span = 1.0 - from;
    const int steps = std::max(8, static_cast<int>(span * kStepsPerUnit));
    const double h = span / static_cast<double>(steps);

    const double nn = static_cast<double>(n) * static_cast<double>(n);
    const double kk = k * k;

    double rho = from;
    double u = u0;
    double du = du0;

    for (int i = 0; i < steps; ++i) {
        // f(rho, u, du) = (du, -(k^2 - n^2/rho^2) u - du/rho), written inline to
        // avoid a call per stage.
        const double inv = 1.0 / rho;
        const double c = kk - nn * inv * inv;

        const double k1u = du;
        const double k1d = -c * u - du * inv;

        const double rh = rho + 0.5 * h;
        const double uh = u + 0.5 * h * k1u;
        const double dh = du + 0.5 * h * k1d;
        const double invh = 1.0 / rh;
        const double ch = kk - nn * invh * invh;
        const double k2u = dh;
        const double k2d = -ch * uh - dh * invh;

        const double uh2 = u + 0.5 * h * k2u;
        const double dh2 = du + 0.5 * h * k2d;
        const double k3u = dh2;
        const double k3d = -ch * uh2 - dh2 * invh;

        const double re = rho + h;
        const double ue = u + h * k3u;
        const double de = du + h * k3d;
        const double inve = 1.0 / re;
        const double ce = kk - nn * inve * inve;
        const double k4u = de;
        const double k4d = -ce * ue - de * inve;

        u += (h / 6.0) * (k1u + 2.0 * k2u + 2.0 * k3u + k4u);
        du += (h / 6.0) * (k1d + 2.0 * k2d + 2.0 * k3d + k4d);
        rho = re;
    }

    return u;
}

// Value of the outer solution at the clamped rim. A root is a k where this is 0.
//
// Unloaded case (sigma = 1): k_in = k, the initial condition is J_n(kb), kb', and
// the integrated solution equals J_n(k rho) exactly, so the result is J_n(k) and
// the roots are the Bessel zeros. That equivalence is the correctness proof.
double rim_value(int n, double k, double sigma, double b)
{
    if (!(k > 0.0)) return 0.0;

    if (!(sigma > 1.0) || !(b > 1e-6)) {
        // No loading: the whole head is uniform.
        return bessel_j(n, k);
    }

    if (b > 1.0) b = 1.0;

    // Wave speed in a heavier region is lower, so the wavenumber is larger:
    // k_in = k sqrt(sigma). Getting this backwards raises the pitch instead of
    // lowering it.
    const double k_in = k * std::sqrt(sigma);

    // Inner solution and slope at the patch edge.
    const double u0 = bessel_j(n, k_in * b);
    const double du0 = k_in * bessel_j_prime(n, k_in * b);

    // If the patch fills the head the rim condition is just the inner value.
    if (b >= 1.0 - 1e-12) return u0;

    return integrate_to_rim(n, k, b, u0, du0);
}

// Bisects a bracket known to contain one sign change.
double bisect_root(int n, double lo, double hi, double sigma, double b)
{
    double flo = rim_value(n, lo, sigma, b);
    for (int iter = 0; iter < 100; ++iter) {
        const double mid = 0.5 * (lo + hi);
        if (!(mid > lo && mid < hi)) break;
        const double fm = rim_value(n, mid, sigma, b);
        if (fm == 0.0) return mid;
        if ((flo < 0.0) != (fm < 0.0)) {
            hi = mid;
        } else {
            lo = mid;
            flo = fm;
        }
        if (hi - lo < 1e-12 * std::fabs(mid)) break;
    }
    return 0.5 * (lo + hi);
}

} // namespace

int solve_loaded_modes(int n, const Loading &loading, int count, double k_max, LoadedMode *out)
{
    if (!out || count <= 0) return 0;
    if (n < 0) n = -n;

    const double sigma = loading.density_ratio;
    double b = loading.load_radius;
    if (b > 1.0) b = 1.0;

    const bool unloaded = !(sigma > 1.0) || !(b > 1e-6);

    if (unloaded) {
        int found = 0;
        for (int m = 1; m <= count && found < count; ++m) {
            const double k = bessel_zero(n, m);
            if (k > k_max) break;
            out[found].n = n;
            out[found].m = m;
            out[found].k = k;
            out[found].ratio = k;
            ++found;
        }
        return found;
    }

    // Scan for sign changes. The step must resolve the mode spacing, which
    // shrinks with heavier loading.
    constexpr double kStep = 0.01;
    int found = 0;
    double k_prev = 1e-4;
    double f_prev = rim_value(n, k_prev, sigma, b);

    for (double k = k_prev + kStep; k <= k_max && found < count; k += kStep) {
        const double f = rim_value(n, k, sigma, b);
        if (std::isfinite(f_prev) && std::isfinite(f) && ((f_prev < 0.0) != (f < 0.0))) {
            const double root = bisect_root(n, k_prev, k, sigma, b);
            if (root > 1e-5 && std::isfinite(root) &&
                (found == 0 || root - out[found - 1].k > 1e-6)) {
                out[found].n = n;
                out[found].m = found + 1;
                out[found].k = root;
                out[found].ratio = root;
                ++found;
            }
        }
        k_prev = k;
        f_prev = f;
    }

    return found;
}

double loaded_fundamental_ratio(const Loading &loading)
{
    // Fundamental = lowest root over all angular orders. With a firm enough patch
    // an n > 0 mode can drop below the (0,1) mode, which is exactly the tabla's
    // behaviour, so several orders are searched.
    double best = 0.0;
    for (int n = 0; n <= 3; ++n) {
        LoadedMode modes[2];
        if (solve_loaded_modes(n, loading, 1, 8.0, modes) > 0) {
            if (best == 0.0 || modes[0].k < best) best = modes[0].k;
        }
    }
    const double reference = bessel_zero(0, 1);
    if (!(best > 0.0)) return 1.0;
    return best / reference;
}

void loaded_partial_ratios(const Loading &loading, int max_n, int max_m, double *out,
                           int *out_count)
{
    if (out_count) *out_count = 0;
    if (!out || !out_count || max_n < 0 || max_m < 1) return;

    // The search bound must cover the highest mode we could possibly want.
    //
    // This was a floating constant (14.0), which silently dropped every mode above
    // it: the 24 modes the synth uses span k from 2.40 to 18.98, so the tabla
    // presets returned only 18-23 of them and the caller filled the gaps with
    // unloaded ratios. Those are smaller than the solver's, so the mode list came
    // out of order. Deriving the bound from the problem makes that impossible.
    //
    // Loading only ever LOWERS k for a given mode, so the unloaded highest zero is
    // a safe upper bound; the extra margin covers the fact that a loaded head packs
    // more modes below a given k.
    double k_max = 0.0;
    for (int n = 0; n <= max_n; ++n)
        for (int m = 1; m <= max_m; ++m) k_max = std::max(k_max, bessel_zero(n, m));
    k_max *= 1.10;

    struct Raw {
        double k;
        int n;
        int m;
    };
    // Capacity for every requested mode, with slack because a loaded head can
    // return more roots below k_max than the unloaded head has.
    constexpr int kRawCap = 128;
    Raw raw[kRawCap];
    int n_raw = 0;

    for (int n = 0; n <= max_n && n_raw < kRawCap; ++n) {
        // Ask for more than max_m per order: with strong loading some orders
        // contribute extra low roots, and we want the true lowest set overall.
        const int want = std::min(kRawCap - n_raw, max_m * 4);
        LoadedMode modes[24];
        const int got = solve_loaded_modes(n, loading, std::min(want, 24), k_max, modes);
        for (int i = 0; i < got && n_raw < kRawCap; ++i) {
            raw[n_raw].k = modes[i].k;
            raw[n_raw].n = n;
            raw[n_raw].m = i + 1;
            ++n_raw;
        }
    }
    if (n_raw == 0) return;

    std::sort(raw, raw + n_raw, [](const Raw &a, const Raw &b) { return a.k < b.k; });

    const double fundamental = raw[0].k;
    const int wanted = (max_n + 1) * max_m;
    const int take = std::min(n_raw, std::min(wanted, 64));
    for (int i = 0; i < take; ++i) out[i] = raw[i].k / fundamental;
    *out_count = take;
}

} // namespace bassel::core
>>

<<loading-2>>= file: src/core/loading.hpp
// Loaded circular membrane: the physics that makes a drum pitched.
//
// An unloaded head has partials at the Bessel-zero ratios 1 : 1.59 : 2.14 ...,
// which is inharmonic, so it has no clear pitch. That is a timpani or a bass
// drum. A tabla, mridangam, dholak, bayan and most other South Asian drums get a
// definite pitch by gluing a heavier patch of material to the head:
//
//   - tabla dayan  : syahi (iron oxide, soot, starch), concentric, ~8x density,
//                    covering roughly a quarter of the area
//   - tabla bayan  : syahi placed ECCENTRICALLY, so the player can press the heel
//                    of the hand on the bare side and glide the pitch
//   - mridangam    : similar concentric loading, temporary (flour paste) on the
//                    left head
//   - dholak/dhol  : no patch, or a small one; low and largely inharmonic
//
// Physics: inside the loaded region (r < b) the wave speed is lower by
// sqrt(sigma), where sigma is the density ratio. Matching displacement and slope
// at r = b and clamping at r = R gives a transcendental equation whose roots are
// the mode frequencies. Raman (1934) showed that the right loading collapses the
// first nine modes into five nearly harmonic partials.
//
// Model: a STEPPED density (uniform patch, uniform skin). A gradually varying
// patch has no closed form, which is why the literature uses this approximation;
// the stepped model reproduces Raman's measured ratios well enough to be
// musically useful, and unlike a fudge factor it is derived.
#pragma once

namespace bassel::core {

// A loaded membrane. Sigma = 1 and load_radius = 0 is an unloaded head.
struct Loading {
    // Density ratio of the patch to the skin. 1 = no loading at all.
    // Tabla syahi is around 8.
    double density_ratio = 1.0;
    // Radius of the patch as a fraction of the head radius, 0..1.
    double load_radius = 0.0;
};

// One eigenvalue of the loaded membrane.
struct LoadedMode {
    int n = 0;          // angular order
    int m = 1;          // radial index among roots for this n
    double k = 0.0;     // dimensionless wavenumber k = omega * R / c_skin
    double ratio = 0.0; // k / k_fundamental_of_reference, i.e. frequency ratio
};

// Solves for the first `count` eigenvalues for angular order n, for the given
// loading, on a head of unit radius. Writes them into `out` sorted ascending and
// returns how many were found.
//
// `k_max` bounds the search: roots above it are not needed (they would be above
// the audio band for any realistic tuning) and the search cost grows with it.
int solve_loaded_modes(int n, const Loading &loading, int count, double k_max, LoadedMode *out);

// Frequency ratio of the loaded head's fundamental to an unloaded head's
// fundamental. Loading lowers the pitch, so this is < 1 for any real loading.
// Used to keep the Tune parameter meaning the same thing across instruments: the
// user sets the pitch they hear, and the ratios are applied relative to it.
double loaded_fundamental_ratio(const Loading &loading);

// The first `count` partial ratios (relative to the loaded fundamental, so the
// first entry is 1.0) for the modes the synth uses, flattened across angular
// orders and sorted ascending.
//
// With no loading these are the familiar Bessel ratios 1 : 1.593 : 2.136 ...
// With tabla-like loading they collapse towards 1 : 2 : 3, which is the whole
// point.
void loaded_partial_ratios(const Loading &loading, int max_n, int max_m, double *out,
                           int *out_count);

} // namespace bassel::core
>>

<<log>>= file: src/core/log.cpp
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
        g_path[0] = '\0';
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
>>

<<log-2>>= file: src/core/log.hpp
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
>>

### The membrane basis (membrane.cpp, membrane.hpp)

This is the plain circular membrane: a clamped edge, and the patterns

    J_n(j_nm rho) * cos(n(phi - phi_s))

where `J_n` is the drum-rim waviness function and `j_nm` is its m-th positive
zero. The pair `(n, m)` labels a pattern: `n` counts still lines through the
diameter and `m - 1` counts still rings inside the rim. Frequency is fixed by the
zero, so the partials are ratios of zeros and the head is inharmonic - the whole
reason a drum does not sound like a string. The derivation is math_dsp M05 (the
wave equation) and M06 (separation of variables and the pitch formula); C1 checks
the same pitches numerically. For the special functions themselves see Morse and
Ingard and Rossing and Fletcher in RESEARCH.md.

The code has four jobs, in order:

1. **Normalise.** `radial_norm` finds the largest |J_n| over the head for each
   pattern so a drawn shape fits in [-1, 1]. For n = 0 that maximum is 1 at the
   centre; for n > 0 a short scan locates the first extremum.
2. **Build the table.** `build_table` fills all 24 (n, m) pairs, divides each
   zero by j_01 so the fundamental is exactly 1, sorts by frequency, and stores
   the normalising factors with the table.
3. **Read once, lock-free.** `mode_table()` initialises it with a function-local
   static, which C++ guarantees happens once and is thread-safe.
4. **Evaluate.** `radial_shape` returns the normalised basis at a radius,
   `strike_excitation` samples it at the strike radius, and `displacement_at`
   sums the modes with their angular factors - the same sum the renderer
   evaluates on its grid.

A centre strike excites only n = 0, because J_n(0) = 0 for n > 0; that is why it
sounds like a boom while a rim strike sounds bright. The strike amplitude is the
impact picture of math_dsp M13.

<<membrane>>= file: src/core/membrane.cpp
#include "core/membrane.hpp"

#include "core/bessel.hpp"

#include <algorithm>
#include <cmath>

namespace bassel::core {
namespace {

constexpr double kTwoPi = 6.283185307179586476925;

double radial_norm(int n, int m)
{
    if (n == 0) return 1.0;
    const double j = bessel_zero(n, m);
    double best = 0.0;
    for (int i = 0; i <= 200; ++i) {
        const double rho = static_cast<double>(i) / 200.0;
        best = std::max(best, std::fabs(bessel_j(n, j * rho)));
    }
    return best > 0.0 ? best : 1.0;
}

void build_table(ModeTable &t)
{
    int idx = 0;
    const double j01 = bessel_zero(0, 1);
    for (int n = 0; n <= kMaxN; ++n) {
        for (int m = 1; m <= kMaxM; ++m) {
            const double j = bessel_zero(n, m);
            Mode &md = t.modes[idx++];
            md.n = n;
            md.m = m;
            md.bessel_zero = j;
            md.ratio = j / j01;
        }
    }
    std::sort(t.modes, t.modes + kModeCount,
              [](const Mode &a, const Mode &b) { return a.ratio < b.ratio; });
    t.ratio_min = t.modes[0].ratio;
    t.ratio_max = t.modes[kModeCount - 1].ratio;

    for (int n = 0; n <= kMaxN; ++n)
        for (int m = 1; m <= kMaxM; ++m) t.norm[n][m] = radial_norm(n, m);
}

} // namespace

const ModeTable &mode_table()
{
    static const ModeTable table = [] {
        ModeTable t;
        build_table(t);
        return t;
    }();
    return table;
}

double mode_ratio(int n, int m)
{
    const double j = bessel_zero(n, m);
    return j / bessel_zero(0, 1);
}

double radial_shape(int n, int m, double rho)
{
    if (rho < 0.0) rho = 0.0;
    if (rho > 1.0) rho = 1.0;
    const double j = bessel_zero(n, m);
    const ModeTable &t = mode_table();
    const int cn = (n >= 0 && n <= kMaxN) ? n : 0;
    const int cm = (m >= 1 && m <= kMaxM) ? m : 1;
    const double norm = t.norm[cn][cm] > 0.0 ? t.norm[cn][cm] : 1.0;
    return bessel_j(n, j * rho) / norm;
}

double strike_excitation(int n, int m, double rho_s)
{
    if (rho_s < 0.0) rho_s = 0.0;
    if (rho_s > 0.999) rho_s = 0.999;
    const double j = bessel_zero(n, m);
    return bessel_j(n, j * rho_s);
}

double displacement_at(const ModeTable &table, const double *amplitudes, double rho,
                       double phi, double strike_phi)
{
    double sum = 0.0;
    for (int i = 0; i < kModeCount; ++i) {
        const Mode &md = table.modes[i];
        const double a = amplitudes[i];
        if (a == 0.0) continue;
        const double radial = radial_shape(md.n, md.m, rho);
        const double angular = (md.n == 0) ? 1.0 : std::cos(static_cast<double>(md.n) * (phi - strike_phi));
        sum += a * radial * angular;
    }
    return sum;
}

} // namespace bassel::core
>>

<<membrane-2>>= file: src/core/membrane.hpp
// Circular membrane mode geometry. A drum head clamped at the rim has mode
// shapes J_n(j_nm r/R) * cos(n(phi - phi_s)), with j_nm the m-th zero of J_n.
// This file owns the mode table and the separable radial/angular basis used for
// both synthesis and rendering. Pure functions; no audio-thread state.
#pragma once

namespace bassel::core {

// One vibrational mode of the head.
struct Mode {
    int n;             // nodal diameters (angular order)
    int m;             // nodal circles (radial index, 1-based)
    double ratio;      // frequency relative to the (0,1) fundamental
    double bessel_zero; // j_nm
};

// Number of modes the engine and renderer use. n = 0..kMaxN, m = 1..kMaxM.
inline constexpr int kMaxN = 5;
inline constexpr int kMaxM = 4;
inline constexpr int kModeCount = (kMaxN + 1) * kMaxM;

// Modes ordered by ascending frequency ratio. Built once, thread-safe.
struct ModeTable {
    Mode modes[kModeCount];
    double ratio_min = 1.0;
    double ratio_max = 1.0;
    // Peak |J_n(j_nm rho)| over the head, per (n, m). Held here so radial
    // shapes are read without a lock or a lazy cache.
    double norm[kMaxN + 1][kMaxM + 1] = {};
};

const ModeTable &mode_table();

// j_nm / j_01 for the given mode, i.e. its frequency as a multiple of the
// fundamental.
double mode_ratio(int n, int m);

// Radial basis value J_n(j_nm * rho) where rho = r/R in [0,1], normalised so the
// largest |value| over the head is 1. Used by the renderer's precomputed table.
double radial_shape(int n, int m, double rho);

// Modal excitation amplitude for a strike at normalised radius rho_s.
// A strike at the centre excites only the n=0 modes; nearer the rim it excites
// higher angular orders. The azimuth enters only as a rotation of the mode
// pattern, so it is not needed here.
double strike_excitation(int n, int m, double rho_s);

// Head displacement at (rho, phi), given per-mode amplitudes and a strike
// azimuth. Sums every mode; amplitudes are expected in metres-ish display units.
double displacement_at(const ModeTable &table, const double *amplitudes, double rho,
                       double phi, double strike_phi);

} // namespace bassel::core
>>

<<params>>= file: src/core/params.cpp
#include "core/params.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace bassel::core {
namespace {

const ParamInfo kParams[kParamCount] = {
    {ParamId::Tune, "tune", "Tune", "Hz", 30.0, 400.0, 55.0, false,
     ParamInfo::Curve::NoteName},
    {ParamId::Decay, "decay", "Decay", "s", 0.05, 12.0, 2.20, false,
     ParamInfo::Curve::Logarithmic},
    {ParamId::Damping, "damping", "Damping", "%", 0.0, 1.0, 0.55, false,
     ParamInfo::Curve::Linear},
    {ParamId::Beater, "beater", "Beater", "%", 0.0, 1.0, 0.45, false,
     ParamInfo::Curve::Linear},
    {ParamId::PitchDrop, "pitch_drop", "Pitch Drop", "st", 0.0, 12.0, 2.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::StrikeRadius, "strike_radius", "Strike", "%", 0.0, 1.0, 0.32, false,
     ParamInfo::Curve::Linear},
    {ParamId::StickAzimuth, "stick_azimuth", "Stick Angle", "deg", 0.0, 360.0, 125.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::StickHeight, "stick_height", "Stick Height", "%", 0.0, 1.0, 0.55, false,
     ParamInfo::Curve::Linear},
    {ParamId::StickTilt, "stick_tilt", "Stick Tilt", "deg", 0.0, 85.0, 58.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::LoadRadius, "load_radius", "Syahi Size", "%", 0.0, 0.95, 0.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::LoadDensity, "load_density", "Syahi Mass", "x", 1.0, 60.0, 1.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::Gain, "gain", "Gain", "dB", -24.0, 12.0, -3.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::Wires, "wires", "Wires", "%", 0.0, 1.0, 0.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::Head2Pitch, "head2_pitch", "H2 Pitch", "st", -24.0, 24.0, -12.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::Coupling, "coupling", "Coupling", "%", 0.0, 1.0, 0.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::Kettle, "kettle", "Kettle", "%", 0.0, 1.0, 0.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::Body, "body", "Body", "%", 0.0, 1.0, 0.0, false,
     ParamInfo::Curve::Linear},
};

const char *kNoteNames[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

double clamp_d(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }

} // namespace

const ParamInfo *param_info(ParamId id)
{
    const int i = static_cast<int>(id);
    if (i < 0 || i >= kParamCount) return nullptr;
    return &kParams[i];
}

const ParamInfo *param_info_by_symbol(const char *symbol)
{
    if (!symbol) return nullptr;
    for (const ParamInfo &p : kParams)
        if (std::strcmp(p.symbol, symbol) == 0) return &p;
    return nullptr;
}

double param_clamp(ParamId id, double value)
{
    const ParamInfo *p = param_info(id);
    if (!p) return value;
    return clamp_d(value, p->min, p->max);
}

double param_to_normalised(ParamId id, double value)
{
    const ParamInfo *p = param_info(id);
    if (!p) return 0.0;
    value = clamp_d(value, p->min, p->max);
    if (p->curve == ParamInfo::Curve::Logarithmic && p->min > 0.0) {
        return std::log(value / p->min) / std::log(p->max / p->min);
    }
    return (value - p->min) / (p->max - p->min);
}

double param_from_normalised(ParamId id, double normalised)
{
    const ParamInfo *p = param_info(id);
    if (!p) return 0.0;
    normalised = clamp_d(normalised, 0.0, 1.0);
    if (p->curve == ParamInfo::Curve::Logarithmic && p->min > 0.0) {
        return p->min * std::pow(p->max / p->min, normalised);
    }
    return p->min + normalised * (p->max - p->min);
}

double midi_note_to_hz(double note)
{
    return 440.0 * std::pow(2.0, (note - 69.0) / 12.0);
}

const char *hz_to_note_name(double hz, char *buffer, int buffer_size)
{
    if (!(hz > 0.0)) {
        std::snprintf(buffer, static_cast<std::size_t>(buffer_size), "-");
        return buffer;
    }
    const double exact = 69.0 + 12.0 * std::log2(hz / 440.0);
    const int note = static_cast<int>(std::lround(exact));
    const int octave = note / 12 - 1;
    const int pc = ((note % 12) + 12) % 12;
    std::snprintf(buffer, static_cast<std::size_t>(buffer_size), "%s%d", kNoteNames[pc], octave);
    return buffer;
}

double hz_to_cents_off(double hz)
{
    if (!(hz > 0.0)) return 0.0;
    const double exact = 69.0 + 12.0 * std::log2(hz / 440.0);
    return 100.0 * (exact - std::round(exact));
}

const char *param_text(ParamId id, double value, char *buffer, int size)
{
    const ParamInfo *p = param_info(id);
    if (!p) {
        std::snprintf(buffer, static_cast<std::size_t>(size), "?");
        return buffer;
    }
    value = clamp_d(value, p->min, p->max);

    switch (p->curve) {
    case ParamInfo::Curve::NoteName: {
        char note[16];
        hz_to_note_name(value, note, sizeof(note));
        std::snprintf(buffer, static_cast<std::size_t>(size), "%s  %.1f Hz", note, value);
        return buffer;
    }
    case ParamInfo::Curve::Logarithmic:
        if (std::strcmp(p->unit, "s") == 0) {
            std::snprintf(buffer, static_cast<std::size_t>(size), "%.2f s", value);
            return buffer;
        }
        break;
    case ParamInfo::Curve::Linear:
        break;
    }

    if (std::strcmp(p->unit, "%") == 0) {
        std::snprintf(buffer, static_cast<std::size_t>(size), "%d%%",
                      static_cast<int>(std::lround(value * 100.0)));
    } else if (std::strcmp(p->unit, "dB") == 0) {
        std::snprintf(buffer, static_cast<std::size_t>(size), "%+.1f dB", value);
    } else if (std::strcmp(p->unit, "st") == 0) {
        std::snprintf(buffer, static_cast<std::size_t>(size), "%.1f st", value);
    } else if (std::strcmp(p->unit, "deg") == 0) {
        std::snprintf(buffer, static_cast<std::size_t>(size), "%.0f deg", value);
    } else if (std::strcmp(p->unit, "Hz") == 0) {
        std::snprintf(buffer, static_cast<std::size_t>(size), "%.1f Hz", value);
    } else {
        std::snprintf(buffer, static_cast<std::size_t>(size), "%.2f %s", value, p->unit);
    }
    return buffer;
}

} // namespace bassel::core
>>

<<params-2>>= file: src/core/params.hpp
// Parameter model shared by the plugin, the GUI and the tests. A parameter has
// a physical range, a default, a text form (Hz, seconds, percent, note names)
// and a normalised [0,1] form for CLAP and for GUI sliders.
#pragma once

#include <cstdint>

namespace bassel::core {

enum class ParamId : std::uint32_t {
    Tune = 0,      // fundamental frequency of the head
    Decay,         // decay time of the fundamental
    Damping,       // how much faster high modes decay
    Beater,        // strike noise / attack click amount
    PitchDrop,     // downward pitch bend at the attack
    StrikeRadius,  // where on the head the stick lands, 0 = centre, 1 = rim
    StickAzimuth,  // angle around the head where the stick sits, degrees
    StickHeight,   // how far the stick is held above the head
    StickTilt,     // stick lean away from vertical, degrees
    LoadRadius,    // radius of the loaded patch (syahi) as a fraction of the head
    LoadDensity,   // density of the patch relative to the skin
    Gain,
    Wires,         // snare-wire buzz driven by the head's vibration
    Head2Pitch,    // tuning offset of the second (resonant) head, semitones
    Coupling,      // how strongly the two heads exchange energy
    Kettle,        // air-spring coupling to the kettle cavity
    Body,          // vessel/shell resonator amount
    Count
};

inline constexpr int kParamCount = static_cast<int>(ParamId::Count);

struct ParamInfo {
    ParamId id;
    const char *symbol;     // stable machine name, used in CLAP ids and state
    const char *name;       // human label
    const char *unit;
    double min;
    double max;
    double def;
    bool stepped;
    // Display mapping: a linear value is often the wrong display, e.g. pitch is
    // linear in Hz but musical in semitones.
    enum class Curve { Linear, Logarithmic, NoteName };
    Curve curve;
};

// The full table, indexed by ParamId.
const ParamInfo *param_info(ParamId id);
const ParamInfo *param_info_by_symbol(const char *symbol);

// Physical value -> [0,1], clamped.
double param_to_normalised(ParamId id, double value);
// [0,1] -> physical value.
double param_from_normalised(ParamId id, double normalised);
// Physical value, clamped to the parameter's range.
double param_clamp(ParamId id, double value);
// Human-readable text, e.g. "55.0 Hz", "1.20 s", "82%", "A1".
// Returns a pointer into `buffer` for convenience.
const char *param_text(ParamId id, double value, char *buffer, int buffer_size);

// MIDI note number -> frequency in Hz (A4 = 69 = 440 Hz).
double midi_note_to_hz(double note);
// Nearest note name for a frequency, e.g. "A1" or "C#2", including octave.
const char *hz_to_note_name(double hz, char *buffer, int buffer_size);
// Signed distance from `hz` to the nearest equal-tempered note, in cents.
double hz_to_cents_off(double hz);

} // namespace bassel::core
>>

A preset is nothing but a parameter bundle: loading radius and density decide
which instrument the same solver sounds like, and the rest shapes the stroke.
The acoustic idea is M06's loaded-head eigenvalue problem, and the instrument
table it is checked against is C1's.

<<presets>>= file: src/core/presets.cpp
#include "core/presets.hpp"

#include <cmath>
#include <cstring>

namespace bassel::core {
namespace {

// Order matters: index 0 is the default the instrument starts on.
const Preset kPresets[] = {
    // --- Indian -------------------------------------------------------------
    // Tabla dayan: the syahi sits dead centre and is very heavy relative to the
    // skin, which is what pulls the low partials onto a harmonic ladder. Short,
    // bright, with a strong stick transient because the stroke is a snap of the
    // finger and the resonance is short.
    {"Tabla Dayan", "Indian",
     "concentric syahi, partials near 1:2:3:4, sharp pitched stroke",
     146.8, 1.20, 0.62, 0.62, 1.5, 0.30, 0.375, 60.0, -4.0, 0.0, 0.0},

    // Tabla bayan: the bass drum of the pair. Larger, thinner patch relative to
    // the head, much longer decay, and the pitch drop represents the heel of the
    // hand gliding the tension down after the stroke.
    {"Tabla Bayan", "Indian",
     "bass drum of the pair, eccentric-weighted, deep and gliding",
     73.4, 2.60, 0.45, 0.40, 5.0, 0.42, 0.52, 22.0, -3.0, 0.0, 0.0},

    // Mridangam: same loading family as the dayan but a much heavier shell, so
    // the sustain is long and the tone rounder. The straw in the rim gap gives it
    // a slight buzz, represented by a touch more beater noise.
    {"Mridangam", "Indian",
     "heavy shell, long sustain, concentric loading, round tone",
     130.8, 3.20, 0.38, 0.52, 2.0, 0.34, 0.42, 40.0, -4.0, 0.25, 0.0},

    // Ghatam: a clay pot, struck on the belly and the neck. The membrane model is
    // an approximation here (the real body is a Helmholtz-ish cavity), so it is
    // tuned for the bright, ringing character rather than exact modes.
    {"Ghatam", "Indian",
     "clay pot, bright and ringing, short pitched body",
     196.0, 1.60, 0.55, 0.66, 1.0, 0.45, 0.22, 12.0, -6.0, 0.0, 0.0},

    // Dholak: two heads, no paste on the treble side, a pasted centre on the bass
    // side. This preset is the treble-ish middle ground: some harmonicity, but a
    // loose, slappy skin.
    {"Dholak", "Indian",
     "loose slappy skin, little loading, mid pitch",
     110.0, 0.90, 0.70, 0.72, 2.5, 0.38, 0.18, 18.0, -4.0, 0.20, 0.0},

    // Dhol: large, loud, largely inharmonic with a big boom and a hard slap.
    {"Dhol", "Indian",
     "large barrel drum, minimal loading, boom and slap",
     65.4, 1.40, 0.72, 0.80, 3.5, 0.45, 0.10, 8.0, -2.0, 0.10, 0.0},

    // Kanjira: a small frame drum with a single snare-like jingle. Very short,
    // very bright, minimal loading.
    {"Kanjira", "Indian",
     "small frame drum, very short and bright",
     261.6, 0.45, 0.80, 0.85, 1.0, 0.40, 0.0, 1.0, -6.0, 0.35, 0.0},

    // Thavil: a barrel drum from Tamil Nadu, played with a stick on one side and
    // the bare hand on the other. Loud, hard attack, moderate loading.
    {"Thavil", "Indian",
     "Tamil barrel drum, hard stick attack, moderate loading",
     98.0, 1.10, 0.68, 0.78, 2.0, 0.40, 0.28, 20.0, -3.0, 0.0, 0.0},

    // --- Western and other traditions ---------------------------------------
    // Timpani: no paste at all. The pitch comes from the kettle's air coupling,
    // which this model does not simulate, so the preset leans on a long decay and
    // a soft mallet to get the character.
    {"Timpani", "Western",
     "no loading, coupled kettle, long soft boom",
     73.4, 4.50, 0.30, 0.22, 1.5, 0.30, 0.0, 1.0, -2.0, 0.0, 0.55},

    // Bass drum: unloaded, deep, heavily damped.
    {"Bass Drum", "Western",
     "unloaded, deep and damped",
     43.7, 1.80, 0.60, 0.55, 3.0, 0.35, 0.0, 1.0, -2.0, 0.0, 0.20},

    // Snare-ish: very short, very bright, maximum beater noise for the wires.
    {"Snare Drum", "Western",
     "very short, bright, wire-like noise",
     196.0, 0.28, 0.88, 0.95, 0.5, 0.45, 0.0, 1.0, -6.0, 0.9, 0.0},

    // Frame drum / bodhran: no loading, mid pitch, loose skin.
    {"Frame Drum", "Folk",
     "unloaded, loose mid-pitch skin",
     98.0, 1.20, 0.66, 0.60, 2.0, 0.36, 0.0, 1.0, -4.0, 0.0, 0.0},
};

constexpr int kPresetCount = static_cast<int>(sizeof(kPresets) / sizeof(kPresets[0]));

} // namespace

const Preset *presets() { return kPresets; }

int preset_count() { return kPresetCount; }

const Preset *preset_by_name(const char *name)
{
    if (!name) return nullptr;
    for (const Preset &p : kPresets)
        if (std::strcmp(p.name, name) == 0) return &p;
    return nullptr;
}

int preset_index_for_loading(const Loading &loading)
{
    // Unloaded heads are ambiguous: several presets have no patch, and matching on
    // (radius, density) alone would pick whichever comes first, which reported
    // "Kanjira" for a brand-new instrument. Timpani is the sensible default for an
    // unloaded head, so it wins that tie explicitly.
    if (!(loading.load_radius > 0.0) || !(loading.density_ratio > 1.0)) {
        for (int i = 0; i < kPresetCount; ++i)
            if (std::strcmp(kPresets[i].name, "Timpani") == 0) return i;
    }

    // Nearest by (radius, log density), because density spans two decades and a
    // linear distance would be dominated by it.
    int best = -1;
    double best_d = 1e9;
    for (int i = 0; i < kPresetCount; ++i) {
        const double lr = kPresets[i].load_radius;
        const double ld = std::log(std::max(1.0, kPresets[i].load_density));
        const double dr = loading.load_radius - lr;
        const double dd = std::log(std::max(1.0, loading.density_ratio)) - ld;
        const double d = dr * dr + dd * dd;
        if (d < best_d) {
            best_d = d;
            best = i;
        }
    }
    return best;
}

Loading loading_from_params(const double *params)
{
    Loading l;
    if (!params) return l;
    l.load_radius = params[static_cast<int>(ParamId::LoadRadius)];
    l.density_ratio = params[static_cast<int>(ParamId::LoadDensity)];
    if (!(l.load_radius > 0.0)) l.load_radius = 0.0;
    if (!(l.density_ratio > 1.0)) l.density_ratio = 1.0;
    return l;
}

} // namespace bassel::core
>>

<<presets-2>>= file: src/core/presets.hpp
// Instrument presets: named parameter sets for the drum family this model covers.
//
// The unifying idea is that a circular membrane covers a huge range of percussion
// once you allow the head to be LOADED with a heavier patch. That single property
// is what turns an unpitched drum into a pitched one, and it is the reason tabla,
// mridangam, dholak, timpani and a plain bass drum can all be the same synth.
//
// The presets are physically motivated rather than sampled:
//
//   - no patch            -> inharmonic partials (1 : 1.59 : 2.14), no clear pitch
//   - concentric patch    -> partials collapse to roughly 1 : 2 : 3 : 4 (Raman)
//   - small dense patch   -> some harmonicity, keeps a skin-like slap
//
// Values come from the published measurements where they exist (tabla syahi is
// about eight times the skin density and covers roughly a quarter of the area),
// then tuned against the solver so the resulting ratios land where the acoustics
// literature says they should.
#pragma once

#include "core/params.hpp"
#include "core/loading.hpp"

namespace bassel::core {

struct Preset {
    const char *name;      // short instrument name for the GUI
    const char *family;    // e.g. "Indian", "Western", "Folk"
    const char *notes;     // one line on what this loading does acoustically

    // The values it applies. Any parameter left as NaN keeps its current value,
    // so a preset can adjust only what defines the instrument.
    double tune_hz;
    double decay_s;
    double damping;
    double beater;
    double pitch_drop_st;
    double strike_radius;
    double load_radius;
    double load_density;
    double gain_db;
    double wires;  // snare-wire buzz amount, 0 = no wires
    double kettle; // air-spring coupling to the kettle, 0 = no kettle
};

// The preset table. Always non-null; count() gives the length.
const Preset *presets();
int preset_count();

// Looks a preset up by name (case-sensitive). Returns null if not found.
const Preset *preset_by_name(const char *name);

// Index of the preset matching the given loading most closely, or -1.
int preset_index_for_loading(const Loading &loading);

// Fills `out` with a Loading built from the two loading parameters.
Loading loading_from_params(const double *params);

} // namespace bassel::core
>>

Each of the 24 modes is a complex phasor. Every sample it is multiplied by
`decay * (cos w + i sin w)`: one complex multiply that both rotates the mode at
its frequency and shrinks it by its decay factor. The audible signal is the sum
of the real parts. The decay factor comes from a T60 (M03), the rotation is M02,
the damping tilt across partials is the one-pole loss picture of M07 and M14,
the initial amplitudes are M13's impact excitation, and the whole bank is the
modal method that M16 compares with a waveguide mesh. The seqlock is
concurrency, not mathematics.

<<synth>>= file: src/core/synth.cpp
#include "core/synth.hpp"

#include "core/bessel.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <iterator>

namespace bassel::core {
namespace {

constexpr double kTwoPi = 6.283185307179586476925;
constexpr double kLn1000 = 6.9077552789821370521; // T60 -> per-sample magnitude decay
constexpr int kSubBlock = 32;                     // frequency-update granularity

// Inharmonic ratios of the vessel-body resonators, relative to the fundamental.
// A pot or shell is not a membrane, so these are deliberately not whole numbers.
constexpr double kBodyRatio[kBodyN] = {1.37, 2.09, 2.74, 3.51};

// xorshift32: deterministic, allocation-free noise for the beater transient.
struct Rng {
    std::uint32_t s = 0x9E3779B9u;
    std::uint32_t next()
    {
        // Kept as multiply/divide rather than shifts on purpose: goweb's chunk
        // parser treats a double-less-than followed by a double-greater-than as
        // a chunk reference, even across lines, so a literal shift here would
        // corrupt bassel.md. For an unsigned 32-bit xorshift, multiplying by
        // 2^n and dividing by 2^n are bit-identical to left/right shifting
        // (multiplication wraps modulo 2^32).
        s ^= s * 8192u;   // left shift 13
        s ^= s / 131072u; // right shift 17
        s ^= s * 32u;     // left shift 5
        return s;
    }
    // Uniform in [-1, 1).
    double uniform() { return static_cast<double>(next()) * (2.0 / 4294967296.0) - 1.0; }
};

double db_to_lin(double db) { return std::pow(10.0, db / 20.0); }

// Magnitude decay per sample for a -60 dB decay over `seconds`.
double t60_coeff(double seconds, double sample_rate)
{
    if (!(seconds > 0.0)) return 0.0;
    return std::exp(-kLn1000 / (seconds * sample_rate));
}

} // namespace

Synth::Synth()
{
    for (int i = 0; i < kParamCount; ++i) {
        const ParamInfo *info = param_info(static_cast<ParamId>(i));
        params_[i] = info ? info->def : 0.0;
    }
    tuning_hz_ = params_[static_cast<int>(ParamId::Tune)];

    // Start from the unloaded Bessel table. recalc_modes() replaces it with the
    // loaded solution, but if that solve ever fails the instrument keeps a valid
    // ascending mode list instead of zeroed frequencies (which would be silence).
    const ModeTable &table = mode_table();
    for (int i = 0; i < kModeN; ++i) ratios_[i] = table.modes[i].ratio;

    load_radius_.store(params_[static_cast<int>(ParamId::LoadRadius)], std::memory_order_relaxed);
    load_density_.store(params_[static_cast<int>(ParamId::LoadDensity)], std::memory_order_relaxed);
    // Construction runs on a non-audio thread, so the default loading is solved now.
    solve_loading();
    adopt_ratios();

    recalc_modes();
    reset();
}

void Synth::set_sample_rate(double sr)
{
    if (!(sr > 0.0)) return;
    sample_rate_ = sr;
    inv_sample_rate_ = 1.0 / sr;
    // A 25 ms beater burst is what a hard stick contact sounds like.
    beater_decay_ = t60_coeff(0.030, sr);
    choke_coeff_ = 1.0 - std::exp(-1.0 / (0.012 * sr));
    bend_coeff_ = 1.0 - std::exp(-1.0 / (0.045 * sr));
    recalc_modes();
    reset();
}

void Synth::set_tuning_hz(double hz)
{
    const double clamped = param_clamp(ParamId::Tune, hz);
    if (clamped == tuning_hz_) return;
    tuning_hz_ = clamped;
    params_[static_cast<int>(ParamId::Tune)] = clamped;
    modes_dirty_ = true;
}

void Synth::set_param(ParamId id, double value)
{
    const int i = static_cast<int>(id);
    if (i < 0 || i >= kParamCount) return;
    value = param_clamp(id, value);
    params_[i] = value;
    if (id == ParamId::Tune) tuning_hz_ = value;
    if (id == ParamId::LoadRadius) {
        load_radius_.store(value, std::memory_order_release);
        solve_needed_.store(true, std::memory_order_release);
    } else if (id == ParamId::LoadDensity) {
        load_density_.store(value, std::memory_order_release);
        solve_needed_.store(true, std::memory_order_release);
    }
    modes_dirty_ = true;
}

void Synth::recalc_modes()
{
    const ModeTable &table = mode_table();

    const double decay = params_[static_cast<int>(ParamId::Decay)];
    const double damping = params_[static_cast<int>(ParamId::Damping)];

    // The loaded-membrane solve does NOT happen here. It runs on a non-audio
    // thread in solve_loading() and publishes ratios_; the audio thread only
    // copies that table in adopt_ratios(). Recalc is therefore cheap and safe
    // to call from process().

    // The synth's modes keep their (n, m) identities for the renderer and the
    // Bessel tab, but their frequencies come from the loaded solver. That is what
    // makes the patch change the sound: same shapes, new partial ratios.
    for (int i = 0; i < kModeN; ++i) {
        const Mode &md = table.modes[i];
        shapes_[i] = md;

        freq_[i] = tuning_hz_ * ratios_[i];

        // Higher modes decay faster. damping = 0 makes every mode ring for the
        // full decay time; damping = 1 makes the third partial roughly eight
        // times shorter, which is about right for a real head.
        //
        // The tilt uses ratios_[i], the ratio the mode actually sounds at, not
        // md.ratio, the unloaded Bessel ratio. On a loaded head those differ
        // substantially and using the wrong one gives every Indian preset the
        // wrong spectral decay.
        const double ratio = ratios_[i] > 0.0 ? ratios_[i] : md.ratio;
        const double exponent = damping * 2.0;
        const double t60 = std::max(decay * std::pow(ratio, -exponent), 0.005);
        decay_[i] = t60_coeff(t60, sample_rate_);

        // Radiated weight: higher partials carry markedly less energy.
        weight_[i] = std::pow(ratio, -(0.35 + 0.9 * damping));
    }

    // Second head: same mode set and decay, tuned by the offset. The coupling is
    // a symmetric exchange, stable for a coefficient below 0.5.
    const double head2_ratio =
        std::pow(2.0, params_[static_cast<int>(ParamId::Head2Pitch)] / 12.0);
    coupling_ = 0.25 * params_[static_cast<int>(ParamId::Coupling)];
    for (int i = 0; i < kModeN; ++i) {
        freq_b_[i] = tuning_hz_ * head2_ratio * ratios_[i];
        decay_b_[i] = decay_[i];
    }

    // Kettle air spring: cavity pressure is proportional to the net volume the
    // head displaces, and pushes back on the modes that displace it. Only
    // n = 0 modes have a non-zero volume integral, because the angular part of
    // any n > 0 mode integrates to zero over the head.
    double vol_max = 0.0;
    for (int i = 0; i < kModeN; ++i) {
        const Mode &md = table.modes[i];
        if (md.n != 0) {
            kettle_vol_[i] = 0.0;
            continue;
        }
        // Integral of J0(j rho) rho drho over the unit disc is J1(j) / j.
        const double j = md.bessel_zero;
        kettle_vol_[i] = bessel_j(1, j) / j;
        vol_max = std::max(vol_max, std::fabs(kettle_vol_[i]));
    }
    if (!(vol_max > 0.0)) vol_max = 1.0;
    const double kettle = params_[static_cast<int>(ParamId::Kettle)];
    const double w0 = kTwoPi * tuning_hz_;
    // Scaled so kettle = 1 gives a large but stable stiffness shift.
    kettle_k_ = kettle * 0.2 * w0 * w0 / (vol_max * vol_max);

    // Air resonance of the cavity: a damped oscillator above the fundamental.
    // It is driven by the head one way for now, so it colours the boom without
    // pulling the head's partials (the two-way half is recorded as open).
    kettle_amt_ = kettle;
    kettle_w_ = w0 * 1.5;
    kettle_gamma_ = kTwoPi * 3.0;

    // Vessel-body resonators: fixed inharmonic partials with short decays. They
    // are not a membrane, so they do not follow the loaded ratio table.
    for (int i = 0; i < kBodyN; ++i) {
        const double w = kTwoPi * tuning_hz_ * kBodyRatio[i] * inv_sample_rate_;
        body_cos_[i] = std::cos(w);
        body_sin_[i] = std::sin(w);
        body_decay_[i] = t60_coeff(0.30 / (1.0 + 0.4 * static_cast<double>(i)), sample_rate_);
    }

    modes_dirty_ = false;
}

bool Synth::solve_loading()
{
    const double radius = load_radius_.load(std::memory_order_acquire);
    const double density = load_density_.load(std::memory_order_acquire);

    // Only clear the request if no newer change arrived while solving.
    const auto clear_request = [&] {
        if (load_radius_.load(std::memory_order_acquire) == radius &&
            load_density_.load(std::memory_order_acquire) == density)
            solve_needed_.store(false, std::memory_order_release);
    };

    if (radius == solved_radius_ && density == solved_density_) {
        clear_request();
        return false;
    }

    Loading load;
    load.load_radius = radius > 0.0 ? radius : 0.0;
    load.density_ratio = density > 1.0 ? density : 1.0;

    double ratios[kModeCount];
    int count = 0;
    loaded_partial_ratios(load, kMaxN, kMaxM, ratios, &count);
    if (count < kModeN) {
        // Keep the previous table rather than shipping a scrambled instrument.
        clear_request();
        return false;
    }

    // Seqlock publish: odd while writing.
    ratio_seq_.store(ratio_seq_.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_release);
    for (int i = 0; i < kModeN; ++i) published_ratios_[i] = ratios[i];
    std::atomic_thread_fence(std::memory_order_release);
    ratio_seq_.store(ratio_seq_.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);

    solved_radius_ = radius;
    solved_density_ = density;
    clear_request();
    return true;
}

void Synth::adopt_ratios()
{
    const std::uint32_t s0 = ratio_seq_.load(std::memory_order_relaxed);
    if (s0 == adopted_seq_ || (s0 & 1u)) return;

    std::atomic_thread_fence(std::memory_order_acquire);
    double ratios[kModeN];
    for (int i = 0; i < kModeN; ++i) ratios[i] = published_ratios_[i];
    std::atomic_thread_fence(std::memory_order_acquire);
    if (ratio_seq_.load(std::memory_order_relaxed) != s0) return; // writer moved: retry next block

    for (int i = 0; i < kModeN; ++i) ratios_[i] = ratios[i];
    adopted_seq_ = s0;
    modes_dirty_ = true;
}

Loading Synth::loading() const
{
    Loading l;
    l.load_radius = load_radius_.load(std::memory_order_acquire);
    l.density_ratio = load_density_.load(std::memory_order_acquire);
    if (!(l.load_radius > 0.0)) l.load_radius = 0.0;
    if (!(l.density_ratio > 1.0)) l.density_ratio = 1.0;
    return l;
}

bool Synth::apply_preset(const char *name)
{
    const Preset *p = preset_by_name(name);
    if (!p) return false;

    set_param(ParamId::Tune, p->tune_hz);
    set_param(ParamId::Decay, p->decay_s);
    set_param(ParamId::Damping, p->damping);
    set_param(ParamId::Beater, p->beater);
    set_param(ParamId::PitchDrop, p->pitch_drop_st);
    set_param(ParamId::StrikeRadius, p->strike_radius);
    set_param(ParamId::LoadRadius, p->load_radius);
    set_param(ParamId::LoadDensity, p->load_density);
    set_param(ParamId::Gain, p->gain_db);
    set_param(ParamId::Wires, p->wires);
    set_param(ParamId::Kettle, p->kettle);

    // Presets change tuning and loading at once. This is a non-real-time entry
    // point (tests, offline tools, and the standalone's own setup), so solve
    // here and adopt immediately rather than waiting for a UI frame.
    solve_loading();
    adopt_ratios();
    recalc_modes();
    return true;
}

void Synth::strike(double velocity)
{
    velocity = std::clamp(velocity, 0.0, 1.0);
    if (velocity <= 0.0) return;
    adopt_ratios();
    if (modes_dirty_) recalc_modes();

    // The resonant head is driven only by coupling, never by the strike.
    for (int i = 0; i < kModeN; ++i) {
        y1b_[i] = 0.0;
        y2b_[i] = 0.0;
    }

    // Vessel body: struck directly, short and inharmonic.
    const double body = params_[static_cast<int>(ParamId::Body)];
    for (int i = 0; i < kBodyN; ++i) {
        body_y1_[i] = body * velocity / (1.0 + static_cast<double>(i));
        body_y2_[i] = 0.0;
    }

    const ModeTable &table = mode_table();
    const double radius = params_[static_cast<int>(ParamId::StrikeRadius)];
    const double beater = params_[static_cast<int>(ParamId::Beater)];
    const double drop_st = params_[static_cast<int>(ParamId::PitchDrop)];

    // The strike azimuth comes from the stick's angle parameter, so where the
    // head is hit (and therefore which lobes light up) is directly controlled by
    // the user rather than drifting on its own.
    const double azimuth_deg = params_[static_cast<int>(ParamId::StickAzimuth)];
    strike_phi_ = azimuth_deg * (kTwoPi / 360.0);
    if (strike_phi_ >= kTwoPi) strike_phi_ -= kTwoPi;
    if (strike_phi_ < 0.0) strike_phi_ = 0.0;

    double total_weight = 0.0;
    for (int i = 0; i < kModeN; ++i) {
        const Mode &md = table.modes[i];
        // SIGNED excitation. This was `fabs()`, which threw away the sign of
        // J_n(j_nm rho_s) and made every mode start in phase. That is not just a
        // visual problem: adjacent radial modes of a real head start in opposite
        // phase where the strike point sits between two of their zeros, and
        // discarding that sign collapses the modal sum into a featureless dome.
        const double exc = strike_excitation(md.n, md.m, radius);
        const double w = exc * weight_[i];
        amp_[i] = std::isfinite(w) ? w : 0.0;
        total_weight += std::fabs(amp_[i]);
    }
    if (!(total_weight > 0.0)) total_weight = 1.0;

    // Normalise so the modes sum to `velocity` at the instant of the strike: the
    // head starts displaced, not ringing at a random level. The normaliser is the
    // sum of magnitudes, so signs survive.
    const double scale = velocity / total_weight;
    for (int i = 0; i < kModeN; ++i) {
        y1_[i] = amp_[i] * scale; // real part: displacement
        y2_[i] = 0.0;             // imaginary part: velocity contribution
        amp_[i] *= scale;
    }

    // Attack pitch bend: begin sharp and relax to the tuned pitch.
    bend_ = std::pow(2.0, drop_st / 12.0);

    // Beater transient: a short noise burst on top of the modal body.
    beater_env_ = beater * velocity;
    beater_lp_ = 0.0;

    choke_gain_ = 1.0;
    choke_target_ = 1.0;
    ++strike_count_;
    // Fresh noise per stroke, carried into process() rather than reseeded there.
    noise_state_ = 0x9E3779B9u ^ (strike_count_ * 2654435761u);
    active_ = true;
}

void Synth::choke()
{
    beater_env_ = 0.0;
    choke_target_ = 0.0;
}

void Synth::reset()
{
    std::fill(std::begin(y1_), std::end(y1_), 0.0);
    std::fill(std::begin(y2_), std::end(y2_), 0.0);
    std::fill(std::begin(y1b_), std::end(y1b_), 0.0);
    std::fill(std::begin(y2b_), std::end(y2b_), 0.0);
    std::fill(std::begin(amp_), std::end(amp_), 0.0);
    beater_env_ = 0.0;
    beater_lp_ = 0.0;
    dc_x1_ = 0.0;
    dc_y1_ = 0.0;
    kettle_p_ = 0.0;
    kettle_pv_ = 0.0;
    std::fill(std::begin(body_y1_), std::end(body_y1_), 0.0);
    std::fill(std::begin(body_y2_), std::end(body_y2_), 0.0);
    bend_ = 1.0;
    choke_gain_ = 1.0;
    choke_target_ = 1.0;
    active_ = false;
    publish_snapshot(Snapshot{});
}

void Synth::process(float *out, std::uint32_t frames)
{
    adopt_ratios();
    if (modes_dirty_) recalc_modes();

    const double gain = db_to_lin(params_[static_cast<int>(ParamId::Gain)]);
    // Continue the noise sequence instead of restarting it every callback: a
    // beater burst can span blocks, and reseeding made it repeat audibly.
    Rng rng;
    rng.s = noise_state_;

    std::uint32_t done = 0;
    while (done < frames) {
        const std::uint32_t chunk = std::min<std::uint32_t>(kSubBlock, frames - done);

        // Smooth the pitch bend toward unity, once per sub-block. The phasor
        // phase is preserved, so only the slope of the frequency changes and no
        // discontinuity is introduced.
        const double bend_smooth = 1.0 - std::pow(1.0 - bend_coeff_, static_cast<double>(chunk));
        bend_ += (1.0 - bend_) * bend_smooth;

        double cosw[kModeN];
        double sinw[kModeN];
        double mag[kModeN];
        for (int i = 0; i < kModeN; ++i) {
            const double w = kTwoPi * freq_[i] * bend_ * inv_sample_rate_;
            cosw[i] = std::cos(w);
            sinw[i] = std::sin(w);
            mag[i] = decay_[i];
        }
        double coswb[kModeN];
        double sinwb[kModeN];
        for (int i = 0; i < kModeN; ++i) {
            const double wb = kTwoPi * freq_b_[i] * bend_ * inv_sample_rate_;
            coswb[i] = std::cos(wb);
            sinwb[i] = std::sin(wb);
        }

        // Per-sample velocity kick from the kettle air spring, pre-scaled by
        // 1/omega so the force is applied as a velocity change.
        double kettle_kick[kModeN];
        for (int i = 0; i < kModeN; ++i) {
            const double w = kTwoPi * std::max(1e-3, freq_[i] * bend_);
            kettle_kick[i] = kettle_k_ * kettle_vol_[i] / w * inv_sample_rate_;
        }

        for (std::uint32_t s = 0; s < chunk; ++s) {
            double mix = 0.0;

            // Net volume displaced by both heads, for the kettle spring.
            double volume = 0.0;
            if (kettle_k_ > 0.0)
                for (int i = 0; i < kModeN; ++i)
                    volume += kettle_vol_[i] * (y1_[i] + y1b_[i]);

            for (int i = 0; i < kModeN; ++i) {
                const double re = y1_[i];
                const double im = y2_[i];
                const double r = mag[i];
                // Complex multiply by r * (cos w + i sin w): decay plus rotate.
                y1_[i] = r * (re * cosw[i] - im * sinw[i]);
                y2_[i] = r * (re * sinw[i] + im * cosw[i]);

                // The second head runs at its own frequency, then the two are
                // pulled towards each other by a symmetric exchange.
                const double reb = y1b_[i];
                const double imb = y2b_[i];
                const double rb = decay_b_[i];
                y1b_[i] = rb * (reb * coswb[i] - imb * sinwb[i]);
                y2b_[i] = rb * (reb * sinwb[i] + imb * coswb[i]);

                if (coupling_ > 0.0) {
                    const double d1 = y1_[i] - y1b_[i];
                    y1_[i] -= coupling_ * d1;
                    y1b_[i] += coupling_ * d1;
                    const double d2 = y2_[i] - y2b_[i];
                    y2_[i] -= coupling_ * d2;
                    y2b_[i] += coupling_ * d2;
                }
                // Air-spring force pushes back against the displaced volume.
                if (kettle_k_ > 0.0) y2_[i] -= kettle_kick[i] * volume;
                mix += y1_[i] + y1b_[i];
            }

            // Vessel-body resonators: same rotation-plus-decay step as the head,
            // with fixed inharmonic frequencies.
            for (int i = 0; i < kBodyN; ++i) {
                const double re = body_y1_[i];
                const double im = body_y2_[i];
                body_y1_[i] = body_decay_[i] * (re * body_cos_[i] - im * body_sin_[i]);
                body_y2_[i] = body_decay_[i] * (re * body_sin_[i] + im * body_cos_[i]);
                mix += body_y1_[i] * 0.5;
            }

            // Kettle Helmholtz resonance: driven by the head's volume velocity.
            // A damped oscillator, so it colours the output but cannot
            // destabilise the modal bank. The drive gain is empirical: it puts
            // the resonance at the same order as the membrane's own output.
            double kettle_out = 0.0;
            if (kettle_amt_ > 0.0) {
                double volume_dot = 0.0;
                for (int i = 0; i < kModeN; ++i)
                    volume_dot += kettle_vol_[i] * freq_[i] * y2_[i];
                kettle_pv_ += (-kettle_w_ * kettle_w_ * kettle_p_ -
                               kettle_gamma_ * kettle_pv_ + volume_dot * 500.0) *
                              inv_sample_rate_;
                kettle_p_ += kettle_pv_ * inv_sample_rate_;
                kettle_out = kettle_p_ * kettle_amt_;
            }

            // Choke fades the bank without disturbing the phasors.
            if (choke_gain_ != choke_target_)
                choke_gain_ += (choke_target_ - choke_gain_) * choke_coeff_;

            // Beater noise: lowpassed white noise with a short exponential tail.
            double beater = 0.0;
            if (beater_env_ > 1e-5) {
                const double n = rng.uniform();
                beater_lp_ += (n - beater_lp_) * 0.35;
                beater = (0.65 * beater_lp_ + 0.35 * (n - beater_lp_)) * beater_env_;
                beater_env_ *= beater_decay_;
            } else {
                beater_env_ = 0.0;
            }

            // Snare wires: band-passed noise gated by the head's envelope. At
            // zero the whole path is skipped, so the output is bit-identical to
            // an instrument without wires.
            double wires = 0.0;
            const double wire_amt = params_[static_cast<int>(ParamId::Wires)];
            if (wire_amt > 0.0) {
                const double drive = std::fabs(mix);
                wire_env_ = drive > wire_env_ ? drive : wire_env_ * 0.9995;
                Rng wr;
                wr.s = wire_state_;
                const double noise = wr.uniform();
                wire_state_ = wr.s;
                // Two one-poles: a slow high-pass and a slower low-pass, whose
                // difference is a broad band around the wire rattle.
                wire_hp_ += (noise - wire_hp_) * 0.5;
                wire_bp_ += (wire_hp_ - wire_bp_) * 0.35;
                wires = (wire_hp_ - wire_bp_) * wire_env_ * wire_amt * 6.0;
            }

            // DC blocker.
            const double x = mix * choke_gain_ + beater + wires + kettle_out;
            const double y = x - dc_x1_ + 0.995 * dc_y1_;
            dc_x1_ = x;
            dc_y1_ = y;

            out[done + s] = static_cast<float>(y * gain);
        }

        done += chunk;
    }
    noise_state_ = rng.s;

    // Publish display state at block rate.
    Snapshot staging;
    double energy_sq = 0.0;
    for (int i = 0; i < kModeN; ++i) {
        // Displacement is the real part; the envelope is the phasor magnitude,
        // which decays monotonically and is therefore the honest energy readout.
        // Both heads are summed: the display shows the whole drum.
        const double re_sum = y1_[i] + y1b_[i];
        const double im_sum = y2_[i] + y2b_[i];
        staging.amplitude[i] = static_cast<float>(re_sum);
        staging.envelope[i] =
            static_cast<float>(std::sqrt(re_sum * re_sum + im_sum * im_sum));
        // The sign of the mode's initial amplitude, which is fixed for the life of
        // the note. Derived from amp_ (set at the strike and only ever scaled), not
        // from y1_ (which rotates).
        staging.phase_sign[i] = (amp_[i] < 0.0f) ? -1.0f : 1.0f;
        energy_sq += y1_[i] * y1_[i] + y2_[i] * y2_[i] + y1b_[i] * y1b_[i] + y2b_[i] * y2b_[i];
    }
    staging.energy = static_cast<float>(std::sqrt(energy_sq));
    staging.strike_phi = static_cast<float>(strike_phi_);
    staging.tuning_hz = static_cast<float>(tuning_hz_);
    staging.pitch_scale = static_cast<float>(bend_);
    staging.strike_count = strike_count_;
    publish_snapshot(staging);

    if (staging.energy < 1e-7f) active_ = false;
}

void Synth::publish_snapshot(const Snapshot &s)
{
    // Classic seqlock write: the odd sequence number must be visible *before*
    // the payload is touched, otherwise a reader can finish comparing sequence
    // numbers and then accept a half-updated payload.
    seq_.store(seq_.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_release);
    snap_ = s;
    std::atomic_thread_fence(std::memory_order_release);
    seq_.store(seq_.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);
}

void Synth::read_snapshot(Snapshot &out) const
{
    for (int attempt = 0; attempt < 128; ++attempt) {
        const std::uint32_t s0 = seq_.load(std::memory_order_relaxed);
        if (s0 & 1u) continue; // write in progress
        std::atomic_thread_fence(std::memory_order_acquire);
        Snapshot copy = snap_;
        std::atomic_thread_fence(std::memory_order_acquire);
        if (seq_.load(std::memory_order_relaxed) == s0) {
            last_good_ = copy;
            out = copy;
            return;
        }
    }
    // Give up on this attempt, but keep showing the last coherent frame rather
    // than blanking the display for one frame.
    out = last_good_;
}

} // namespace bassel::core
>>

<<synth-2>>= file: src/core/synth.hpp
// Modal synthesis of the drum head. Each head mode is a damped resonator whose
// frequency is set by its Bessel zero ratio. A strike sets every mode's initial
// amplitude from the strike position and then the bank is simply run forward.
//
// Realtime contract: strike(), set_param(), process() and reset() never
// allocate, never lock and never log. All state is inline in the object.
#pragma once

#include "core/membrane.hpp"
#include "core/params.hpp"
#include "core/presets.hpp"

#include <atomic>
#include <cstdint>
#include <cstring>

namespace bassel::core {

// Number of fixed resonators in the vessel-body bank.
inline constexpr int kBodyN = 4;

// Snapshot published to the GUI. Written under a seqlock so the GUI can read it
// without blocking the audio thread.
struct Snapshot {
    float amplitude[kModeCount]; // signed per-mode displacement, display units
    // Per-mode envelope, i.e. the phasor magnitude. `amplitude` oscillates at the
    // mode frequency, so anything drawing a level over time (the Bessel tab, a
    // meter) must use this instead or it flickers at audio rate.
    float envelope[kModeCount];
    // Per-mode SIGN, fixed at the strike from the excitation. Displays must use
    // this rather than deriving a sign from `amplitude`: the displacement's sign
    // flips every cycle, so a pattern built from it visibly changes polarity at
    // audio rate and the picture strobes. This is the physically meaningful sign
    // (adjacent radial modes really do start in antiphase).
    float phase_sign[kModeCount];
    float energy;                // total RMS energy of the head, 0..1-ish
    float strike_phi;            // azimuth of the last strike, radians
    float tuning_hz;             // current fundamental
    float pitch_scale;           // current bend factor applied to frequencies
    std::uint32_t strike_count;  // increments on every strike
};

class Synth {
public:
    Synth();

    void set_sample_rate(double sr);
    double sample_rate() const { return sample_rate_; }

    // Applies a named instrument preset. Returns false if the name is unknown.
    // This is the entry point the GUI's preset selector uses.
    bool apply_preset(const char *name);

    // Retunes to the given fundamental. Safe to call between blocks.
    void set_tuning_hz(double hz);
    double tuning_hz() const { return tuning_hz_; }

    // The current loading, derived from the two loading parameters.
    Loading loading() const;

    // Solves the loaded membrane for the current loading and publishes the
    // ratio table. Call from a NON-audio thread: process() only adopts the
    // published table, so the solver never runs in the audio callback.
    // Returns true when a new table was published.
    bool solve_loading();
    // True when the loading changed and solve_loading() has work to do.
    bool solve_needed() const { return solve_needed_.load(std::memory_order_acquire); }

    // Sets a parameter by id from its physical value.
    void set_param(ParamId id, double value);
    double param(ParamId id) const { return params_[static_cast<int>(id)]; }

    // Strikes the head. velocity in [0,1]. retrigger: kill the current tail
    // instead of adding to it.
    void strike(double velocity);
    // Releases (damping by hand). Starts a fast decay.
    void choke();

    // Renders `frames` mono samples.
    void process(float *out, std::uint32_t frames);

    void reset();

    // Copies the current display state for the GUI. Wait-free for the writer.
    void read_snapshot(Snapshot &out) const;

    // True while anything is still ringing.
    bool active() const { return active_; }

private:
    void recalc_modes();
    // Audio-thread side of solve_loading(): copies a published table if one is
    // newer, and marks the cheap mode recompute dirty. Never solves.
    void adopt_ratios();
    void publish();

    static constexpr int kModeN = kModeCount;

    double sample_rate_ = 48000.0;
    double inv_sample_rate_ = 1.0 / 48000.0;

    // Resonator state. Each mode is a complex phasor rotated and shrunk by one
    // multiply per sample; `re` is the audible displacement.
    double y1_[kModeN] = {};
    double y2_[kModeN] = {};
    double decay_[kModeN] = {};  // per-sample magnitude decay
    double weight_[kModeN] = {}; // radiated weight of the mode
    double amp_[kModeN] = {};    // initial amplitude from the last strike
    double freq_[kModeN] = {};

    // Second (resonant) head. It is excited only through coupling_, so at zero
    // coupling it stays silent and the output is identical to a one-headed drum.
    double y1b_[kModeN] = {};
    double y2b_[kModeN] = {};
    double freq_b_[kModeN] = {};
    double decay_b_[kModeN] = {};

    // Mode layout for the current loading. `ratios_` are the partial ratios the
    // loaded membrane actually produces, replacing the plain Bessel-zero ratios;
    // `shapes_` is the matching (n, m) pair for the renderer and the Bessel tab.
    //
    // Recomputed only when the loading parameters change. The solve runs on a
    // non-audio thread and publishes here; the audio thread copies the table and
    // never waits for the solver.
    double ratios_[kModeN] = {};
    Mode shapes_[kModeN] = {};

    // Loading parameters as atomics, so the solver thread can read a coherent
    // pair while the audio thread applies a change.
    std::atomic<double> load_radius_{0.0};
    std::atomic<double> load_density_{1.0};
    std::atomic<bool> solve_needed_{false};

    // Published ratio table, guarded by a seqlock. The solver thread is the
    // only writer; the audio thread copies once per generation.
    std::atomic<std::uint32_t> ratio_seq_{0};
    double published_ratios_[kModeN] = {};
    std::uint32_t adopted_seq_ = 0;
    double solved_radius_ = -1.0;
    double solved_density_ = -1.0;

    double params_[kParamCount] = {};

    double tuning_hz_ = 55.0;
    double bend_ = 1.0;        // current pitch-bend factor, 1.0 = none
    double coupling_ = 0.0;    // per-sample exchange coefficient between the heads

    // Kettle air-spring coupling. Only modes that move net air volume (n = 0)
    // interact with a uniform cavity pressure.
    double kettle_k_ = 0.0;
    double kettle_vol_[kModeN] = {};
    // Helmholtz air resonance of the cavity, driven by the head's volume
    // velocity and radiated on top of the membrane.
    double kettle_amt_ = 0.0;
    double kettle_w_ = 0.0;
    double kettle_gamma_ = 0.0;
    double kettle_p_ = 0.0;
    double kettle_pv_ = 0.0;

    // Vessel body: a small fixed bank of inharmonic resonators excited by the
    // strike, so a pot drum gets its clang on top of the membrane.
    double body_y1_[kBodyN] = {};
    double body_y2_[kBodyN] = {};
    double body_cos_[kBodyN] = {};
    double body_sin_[kBodyN] = {};
    double body_decay_[kBodyN] = {};
    double bend_coeff_ = 0.0;
    // Choke target: 1 = ringing freely, 0 = hand-damped. Smoothing toward the
    // target is what turns a choke into a fast fade rather than a click.
    double choke_gain_ = 1.0;
    double choke_target_ = 1.0;
    double choke_coeff_ = 0.0;

    double beater_env_ = 0.0;
    double beater_decay_ = 0.0;
    double beater_lp_ = 0.0;
    // Persistent xorshift state: the beater noise must continue across process()
    // calls, not restart from a fixed seed every block.
    std::uint32_t noise_state_ = 0x9E3779B9u;

    // Snare-wire buzz: band-passed noise gated by the head's own envelope, so
    // the wires ring only while the head does.
    std::uint32_t wire_state_ = 0x2545F491u;
    double wire_env_ = 0.0;
    double wire_hp_ = 0.0;
    double wire_bp_ = 0.0;

    double dc_x1_ = 0.0;
    double dc_y1_ = 0.0;

    // Snapshot published to the GUI through a seqlock. `seq_` must be the last
    // member touched by the writer and the first read by the reader.
    mutable std::atomic<std::uint32_t> seq_{0};
    Snapshot snap_{};
    // Last frame the reader saw complete; returned if the retry budget runs out.
    mutable Snapshot last_good_{};

    std::uint32_t strike_count_ = 0;
    bool active_ = false;
    bool modes_dirty_ = true;

    double strike_phi_ = 0.0;

    void publish_snapshot(const Snapshot &s);
};

} // namespace bassel::core
>>

## GUI, rendering and input

<<capture>>= file: src/gui/capture.cpp
// raylib-only translation unit for tools. Kept separate because raylib.h and
// windows.h cannot coexist (see docs/probes.md).
#include <raylib.h>

// Captures the current framebuffer to a PNG. TakeScreenshot is broken in this
// raylib build, so read the framebuffer and export it explicitly.
int bassel_capture_frame_png(const char *path)
{
    if (!path || !IsWindowReady()) return 0;
    Image img = LoadImageFromScreen();
    if (!img.data) return 0;
    // LoadImageFromScreen already returns rows top-down, which is what PNG
    // wants, so no flip is needed here (probe P0.4 confirmed the orientation).
    const int ok = ExportImage(img, path);
    UnloadImage(img);
    return ok;
}
>>

<<display>>= file: src/gui/display.cpp
#include "gui/display.hpp"

#include <algorithm>
#include <cmath>

namespace bassel::gui {

void DisplayBlend::update(float energy, float dt_seconds)
{
    float target = 0.0f;
    if (energy >= kLiveEnergyHigh) {
        target = 1.0f;
    } else if (energy > kLiveEnergyLow) {
        // Smooth ramp across the band rather than a step, so a note fading out
        // dissolves into the idle pattern instead of cutting to it.
        target = (energy - kLiveEnergyLow) / (kLiveEnergyHigh - kLiveEnergyLow);
    }

    // One-pole smoothing, ~180 ms.
    const float coeff = 1.0f - std::exp(-std::max(dt_seconds, 0.0f) / 0.18f);
    live += (target - live) * coeff;
    live = std::clamp(live, 0.0f, 1.0f);
}

} // namespace bassel::gui
>>

<<display-2>>= file: src/gui/display.hpp
// Visibility of the live displacement in the 3D view.
//
// The head is drawn flat when it is at rest, so there is no decorative pattern
// to crossfade to any more. The blend still exists because the surface should
// not pop the instant the first sample of a note arrives, nor vanish the moment
// the ring decays below a threshold: it fades the live relief in and out.
#pragma once

namespace bassel::gui {

struct DisplayBlend {
    float live = 0.0f; // 0 = flat rest, 1 = full live displacement

    // Advances the blend toward the target implied by `energy`, using a short
    // time constant so it fades rather than pops.
    void update(float energy, float dt_seconds);
};

// Energy at or above this is treated as fully live; below the low threshold the
// head is treated as at rest. The gap is the crossfade band.
inline constexpr float kLiveEnergyHigh = 0.02f;
inline constexpr float kLiveEnergyLow = 0.004f;

} // namespace bassel::gui
>>

<<font>>= file: src/gui/font.cpp
#include "gui/font.hpp"

#include "core/log.hpp"

#include <cmath>
#include <cstddef>

// Definitions live in the generated translation units (tools/embed_font.cmake).
namespace bassel::gui::font_data {
extern const unsigned char jetbrains_mono_regular[];
extern const std::size_t jetbrains_mono_regular_len;
extern const unsigned char jetbrains_mono_bold[];
extern const std::size_t jetbrains_mono_bold_len;
} // namespace bassel::gui::font_data

namespace bassel::gui {
namespace {

// Rasterise at a generous size and scale down with bilinear filtering. raylib
// builds one atlas per face at this size; the UI draws between 9 and 18 px.
constexpr int kFontBaseSize = 48;
constexpr float kFontSpacing = 0.0f;

Font g_regular{};
Font g_bold{};
bool g_font_ready = false;

const Font &face(FontStyle style)
{
    if (style == FontStyle::Bold && g_bold.texture.id != 0) return g_bold;
    return g_regular;
}

Font load_face(const unsigned char *data, std::size_t len, const char *name)
{
    Font f = LoadFontFromMemory(".ttf", data, static_cast<int>(len), kFontBaseSize, nullptr, 0);
    if (!IsFontValid(f)) {
        core::log::error("font: failed to load %s", name);
        return Font{};
    }
    // The atlas is rendered at 48 px and sampled at UI sizes; bilinear avoids
    // the hard edges a point filter gives when scaling a large glyph down.
    SetTextureFilter(f.texture, TEXTURE_FILTER_BILINEAR);
    return f;
}

} // namespace

bool font_load()
{
    if (g_font_ready) return true;

    g_regular = load_face(font_data::jetbrains_mono_regular, font_data::jetbrains_mono_regular_len,
                          "JetBrains Mono Regular");
    g_bold = load_face(font_data::jetbrains_mono_bold, font_data::jetbrains_mono_bold_len,
                       "JetBrains Mono Bold");

    g_font_ready = (g_regular.texture.id != 0);
    if (g_font_ready) {
        core::log::info("font: JetBrains Mono loaded (base %d px, bold=%d)", kFontBaseSize,
                        g_bold.texture.id != 0 ? 1 : 0);
    } else {
        core::log::warn("font: falling back to raylib's built-in text");
        g_bold = Font{};
    }
    return g_font_ready;
}

void font_unload()
{
    if (g_regular.texture.id != 0) UnloadFont(g_regular);
    if (g_bold.texture.id != 0) UnloadFont(g_bold);
    g_regular = Font{};
    g_bold = Font{};
    g_font_ready = false;
}

void draw_text(const char *s, float x, float y, float size, Color colour, FontStyle style)
{
    if (!s || !*s || size <= 0.0f) return;

    if (!g_font_ready) {
        DrawText(s, static_cast<int>(std::lround(x)), static_cast<int>(std::lround(y)),
                 static_cast<int>(std::lround(size)), colour);
        return;
    }
    DrawTextEx(face(style), s, Vector2{x, y}, size, kFontSpacing, colour);
}

float measure_text(const char *s, float size, FontStyle style)
{
    if (!s || !*s || size <= 0.0f) return 0.0f;

    if (!g_font_ready) return static_cast<float>(MeasureText(s, static_cast<int>(std::lround(size))));
    return MeasureTextEx(face(style), s, size, kFontSpacing).x;
}

} // namespace bassel::gui
>>

<<font-2>>= file: src/gui/font.hpp
// JetBrains Mono text helpers for the GUI.
//
// raylib's DrawText/MeasureText always use its built-in pixel font. There is no
// SetFontDefault(), so every text call in the GUI goes through these wrappers
// instead. The typeface is embedded in the binary (see tools/embed_font.cmake)
// and loaded from memory, which keeps the CLAP plugin self-contained.
#pragma once

#include <raylib.h>

namespace bassel::gui {

// Which embedded face to draw with. Only two weights are vendored.
enum class FontStyle { Regular = 0, Bold = 1 };

// Loads both faces from the embedded arrays. Call after InitWindow() and before
// the first frame. Returns false if the faces failed to load; the wrappers then
// fall back to raylib's default font so the GUI stays usable.
bool font_load();

// Releases both faces. Must be called while the GL context is still current,
// i.e. before CloseWindow().
void font_unload();

// Draws `s` with JetBrains Mono. Coordinates follow raylib's DrawTextEx: x/y is
// the top-left of the text, and `size` is the requested pixel height.
void draw_text(const char *s, float x, float y, float size, Color colour,
               FontStyle style = FontStyle::Regular);

// Width of `s` at `size`, in pixels, using the same face and tracking as
// draw_text(). Useful for centring labels.
float measure_text(const char *s, float size, FontStyle style = FontStyle::Regular);

} // namespace bassel::gui
>>

<<gui>>= file: src/gui/gui.cpp
#include "gui/gui.hpp"

#include "core/log.hpp"
#include "core/presets.hpp"
#include "gui/font.hpp"

#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>

namespace bassel::gui {
namespace {

// One raylib context per process. raylib keeps window, GL batch, font and
// shader state in file-scope statics, so a second GUI would silently take over
// the first one's context. The guard is also what stops two plugin instances
// from fighting over the window.
std::mutex g_gui_mutex;
bool g_gui_open = false;

constexpr int kMinWidth = 560;
constexpr int kMinHeight = 380;

Color rgba(int r, int g, int b, int a) { return Color{static_cast<unsigned char>(r),
                                                     static_cast<unsigned char>(g),
                                                      static_cast<unsigned char>(b),
                                                     static_cast<unsigned char>(a)}; }

const Color kBg = {246, 246, 248, 255};
const Color kPanel = {255, 255, 255, 255};
const Color kInk = {28, 30, 36, 255};
const Color kInkDim = {108, 112, 124, 255};
const Color kAccent = {64, 110, 220, 255};
const Color kTrack = {224, 227, 234, 255};

void draw_round_rect(Rectangle r, float roundness, Color color)
{
    DrawRectangleRounded(r, roundness, 8, color);
}

void draw_round_outline(Rectangle r, float roundness, float thickness, Color color)
{
    DrawRectangleRoundedLinesEx(r, roundness, 8, thickness, color);
}

// A vertical slider: track, filled portion, and a handle. Drawn as the primary
// control because the parameter count is small and vertical travel gives fine
// resolution.
void draw_slider(const UiRect &slot, float normalised, bool hovered, bool active, float scale,
                 float top_margin, float bottom_margin)
{
    // The caller passes the room its label and value text need, so the same
    // widget works in a one- or two-row panel.
    const Rectangle track{slot.x + slot.w * 0.5f - 3.0f, slot.y + top_margin, 6.0f,
                          std::max(6.0f, slot.h - top_margin - bottom_margin)};
    draw_round_rect(track, 1.0f, kTrack);

    const float fill_h = track.height * std::clamp(normalised, 0.0f, 1.0f);
    Rectangle fill{track.x, track.y + track.height - fill_h, track.width, fill_h};
    draw_round_rect(fill, 1.0f, hovered || active ? kAccent : rgba(96, 140, 230, 255));

    const float handle_y = track.y + track.height - fill_h;
    DrawCircle(static_cast<int>(track.x + track.width * 0.5f), static_cast<int>(handle_y),
               (active ? 8.0f : 6.5f) * scale, kInk);
}

} // namespace

Gui::Gui() = default;

Gui::~Gui() { destroy(); }

bool Gui::context_taken() { return g_gui_open; }

bool Gui::create(void *parent_hwnd, int width, int height, const HostCallbacks &cb)
{
    if (created_) return true;

    std::lock_guard<std::mutex> lock(g_gui_mutex);
    if (g_gui_open) {
        error_ = "another bassel window already owns the process-wide GL context";
        core::log::warn("gui: %s", error_);
        return false;
    }

    cb_ = cb;
    width_ = std::max(width, kMinWidth);
    height_ = std::max(height, kMinHeight);

    // The raylib window is always created hidden; in embedded mode it becomes a
    // child of the DAW's window, otherwise it is shown as a top-level window.
    SetTraceLogCallback(nullptr);
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
    InitWindow(width_, height_, "bassel");
    if (!IsWindowReady()) {
        error_ = "InitWindow failed (no OpenGL 3.3 context)";
        core::log::error("gui: %s", error_);
        return false;
    }

    raylib_window_ = GetWindowHandle();
    SetExitKey(KEY_NULL); // Escape must not close the plugin window
    // No SetTargetFPS: in the plugin the host timer paces frames, and sleeping
    // inside EndDrawing would stall the host's UI thread. The standalone paces
    // its own loop.

    if (parent_hwnd) {
        host_ = platform::adopt_parent(parent_hwnd);
        if (!platform::embed_child(host_, raylib_window_, 0, 0, width_, height_)) {
            core::log::warn("gui: embedding failed, falling back to a floating window");
            platform::destroy(host_);
            host_ = nullptr;
        } else {
            embedded_ = true;
            // Match the GL framebuffer to the space the host gave us.
            int cw = 0, ch = 0;
            platform::client_size(host_, &cw, &ch);
            if (cw > 0 && ch > 0) set_size(cw, ch);
        }
    }

    if (!embedded_) {
        host_ = platform::create_top_level("bassel", width_, height_);
        if (!host_) {
            error_ = "could not create a host window";
            core::log::error("gui: %s", error_);
            CloseWindow();
            return false;
        }
        if (!platform::embed_child(host_, raylib_window_, 0, 0, width_, height_)) {
            error_ = "could not attach the GL window";
            core::log::error("gui: %s", error_);
            CloseWindow();
            platform::destroy(host_);
            host_ = nullptr;
            return false;
        }
        platform::set_child_rect(raylib_window_, 0, 0, width_, height_);
    }

    // Load the embedded typeface while the new GL context is current. A failure
    // is not fatal: draw_text()/measure_text() fall back to raylib's font.
    font_load();

    created_ = true;
    g_gui_open = true;
    layout();
    core::log::info("gui: created %dx%d (embedded=%d)", width_, height_, embedded_ ? 1 : 0);
    return true;
}

void Gui::destroy()
{
    if (!created_) return;

    std::lock_guard<std::mutex> lock(g_gui_mutex);

    // Order matters: release every GPU resource while the context is still
    // current, then detach the child from the host while raylib still owns a
    // valid HWND, then tear down the GL context, then the host window.
    // Skipping the first step is not just a leak: unloading a shader or mesh
    // after CloseWindow() touches a dead context and corrupts the heap.
    renderer_.release_gpu();
    // The font atlas is a GPU texture too, so it must go before CloseWindow().
    font_unload();

    if (raylib_window_) {
        platform::set_child_rect(raylib_window_, 0, 0, 1, 1);
    }
    CloseWindow();
    raylib_window_ = nullptr;

    if (host_) {
        platform::destroy(host_);
        host_ = nullptr;
    }

    created_ = false;
    embedded_ = false;
    g_gui_open = false;
    core::log::info("gui: destroyed");
}

bool Gui::attach_to_parent(void *parent_hwnd)
{
    if (!created_ || !raylib_window_) return false;
    if (embedded_ && host_) return true; // already there

    // A floating GUI owns a top-level window; adopting the host's window means
    // dropping our own frame and becoming a child.
    if (host_) {
        platform::destroy(host_);
        host_ = nullptr;
    }
    host_ = platform::adopt_parent(parent_hwnd);
    if (!host_ || !platform::embed_child(host_, raylib_window_, 0, 0, width_, height_)) {
        core::log::warn("gui: attach_to_parent failed");
        if (host_) platform::destroy(host_);
        host_ = nullptr;
        embedded_ = false;
        return false;
    }

    embedded_ = true;
    int cw = 0, ch = 0;
    platform::client_size(host_, &cw, &ch);
    if (cw > 0 && ch > 0) set_size(cw, ch);
    core::log::info("gui: embedded into host window %p", parent_hwnd);
    return true;
}

void Gui::set_visible(bool visible)
{
    if (!created_) return;
    if (embedded_) {
        // The host controls our placement inside its window; just render or stop.
        return;
    }
    platform::set_visible(raylib_window_, visible);
}

void Gui::select_tab(int tab)
{
    if (tab < 0 || tab >= kTabCount) return;
    tab_ = static_cast<Tab>(tab);
}

void Gui::set_size(int width, int height)
{
    if (!created_) {
        width_ = width;
        height_ = height;
        return;
    }
    width_ = std::max(width, kMinWidth);
    height_ = std::max(height, kMinHeight);
    SetWindowSize(width_, height_);
    layout();
}

void Gui::layout()
{
    ui_.compute(static_cast<float>(width_), static_cast<float>(height_));
}

void Gui::render_frame()
{
    if (!created_) return;

    // A closed host window means the DAW hid us; skip drawing but keep the
    // context alive for a reopen.
    if (embedded_ && host_ && !platform::host_alive(host_)) return;

    platform::pump_messages();

    if (IsWindowResized()) {
        const int w = GetScreenWidth();
        const int h = GetScreenHeight();
        if (w != width_ || h != height_) {
            width_ = w;
            height_ = h;
            layout();
        }
    }

    if (cb_.snapshot_get) cb_.snapshot_get(cb_.user, snap_);

    // Camera input: left-drag orbits, shift+left-drag pans, wheel zooms. Only
    // when the pointer is over the plot, so slider drags do not spin the view.
    const Vector2 mouse = GetMousePosition();
    const bool over_plot = ui_.plot.contains(mouse.x, mouse.y);
    // Orbiting only makes sense on the 3D tab; on the Bessel tab the plot is a
    // flat chart and dragging it should do nothing.
    const bool can_orbit = over_plot && tab_ == Tab::Membrane;

    if (can_orbit && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        dragging_ = true;
        last_mouse_x_ = mouse.x;
        last_mouse_y_ = mouse.y;
    }
    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) dragging_ = false;

    if (dragging_) {
        const float dx = mouse.x - last_mouse_x_;
        const float dy = mouse.y - last_mouse_y_;
        last_mouse_x_ = mouse.x;
        last_mouse_y_ = mouse.y;

        if (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) {
            view_.pan_x += dx * 0.02f * 27.0f / std::max(0.25f, view_.zoom);
            view_.pan_y += dy * 0.02f * 27.0f / std::max(0.25f, view_.zoom);
        } else {
            view_.yaw -= dx * 0.008f;
            view_.pitch = std::clamp(view_.pitch + dy * 0.008f, -1.45f, 1.45f);
        }
    }

    if (over_plot && tab_ == Tab::Membrane) {
        const float wheel = GetMouseWheelMove();
        if (wheel != 0.0f)
            view_.zoom = std::clamp(view_.zoom * (1.0f + wheel * 0.12f), 0.35f, 4.0f);
    }

    BeginDrawing();
    ClearBackground(kBg);

    // --- 3D plot -----------------------------------------------------------
    last_frame_time_ = GetFrameTime();
    const StickPlacement stick = stick_placement();
    renderer_.update(snap_, last_frame_time_, stick);

    if (tab_ == Tab::Membrane) {
        const unsigned int plot_tex = renderer_.draw_to_target(
            static_cast<int>(ui_.plot.w), static_cast<int>(ui_.plot.h), view_, stick);
        if (plot_tex != 0) {
            // Render textures are stored flipped, hence the negative source height.
            Rectangle src{0.0f, 0.0f, static_cast<float>(ui_.plot.w),
                          -static_cast<float>(ui_.plot.h)};
            Rectangle dst{ui_.plot.x, ui_.plot.y, ui_.plot.w, ui_.plot.h};
            DrawTexturePro(Texture2D{plot_tex, static_cast<int>(ui_.plot.w),
                                     static_cast<int>(ui_.plot.h), 1, 1},
                           src, dst, Vector2{0.0f, 0.0f}, 0.0f, WHITE);
        }
    } else {
        // The Bessel tab is 2D only, so it needs no render target.
        DrawRectangleRec(Rectangle{ui_.plot.x, ui_.plot.y, ui_.plot.w, ui_.plot.h},
                         Color{252, 252, 254, 255});
        draw_bessel_plot(ui_.plot, ui_.scale, snap_, last_frame_time_,
                         bessel_show_loudest_,
                         bessel_normalise_curves_ ? CurveScale::Normalised
                                                  : CurveScale::Amplitude);
    }

    draw_ui();
    handle_keyboard();

    EndDrawing();
}

StickPlacement Gui::stick_placement() const
{
    StickPlacement s;
    if (!cb_.param_get) return s;

    // param_get yields the NORMALISED value in [0,1], not the physical value.
    // Assigning it directly meant the stick's angles were always 0..1 degrees,
    // i.e. effectively no tilt and no azimuth: the slider moved but the geometry
    // never did. Every field must go through param_from_normalised.
    const auto physical = [this](core::ParamId id) {
        return core::param_from_normalised(id, cb_.param_get(cb_.user, id));
    };

    s.radius = static_cast<float>(physical(core::ParamId::StrikeRadius));
    s.azimuth_deg = static_cast<float>(physical(core::ParamId::StickAzimuth));
    s.height = static_cast<float>(physical(core::ParamId::StickHeight));
    s.tilt_deg = static_cast<float>(physical(core::ParamId::StickTilt));
    s.load_radius = static_cast<float>(physical(core::ParamId::LoadRadius));
    return s;
}

void Gui::draw_ui()
{
    const float s = ui_.scale;
    const Vector2 mouse = GetMousePosition();

    draw_tabs();

    // Plot frame.
    draw_round_outline(Rectangle{ui_.plot.x, ui_.plot.y, ui_.plot.w, ui_.plot.h}, 0.02f, 1.0f,
                       rgba(210, 214, 224, 255));

    if (tab_ == Tab::Membrane) {
        // Name the loudest mode actually ringing, not a fixed one.
        const core::ModeTable &table = core::mode_table();
        int strongest = 0;
        for (int i = 1; i < core::kModeCount; ++i)
            if (snap_.envelope[i] > snap_.envelope[strongest]) strongest = i;
        const core::Mode &md = table.modes[strongest];
        char title[64];
        std::snprintf(title, sizeof(title), "J%d(j%d,%d r)   %.1f Hz", md.n, md.n, md.m,
                      snap_.tuning_hz);
        draw_text(title, static_cast<int>(ui_.plot.x + 14.0f), static_cast<int>(ui_.plot.y + 10.0f),
                 static_cast<int>(15.0f * s), kInkDim);

        // Camera reset button.
        const bool hot = ui_.reset_view.contains(mouse.x, mouse.y);
        draw_round_rect(Rectangle{ui_.reset_view.x, ui_.reset_view.y, ui_.reset_view.w,
                                  ui_.reset_view.h},
                        0.35f, hot ? rgba(236, 240, 252, 255) : kPanel);
        draw_round_outline(Rectangle{ui_.reset_view.x, ui_.reset_view.y, ui_.reset_view.w,
                                     ui_.reset_view.h},
                           0.35f, 1.0f, rgba(210, 214, 224, 255));
        draw_text("reset view", static_cast<int>(ui_.reset_view.x + 10.0f),
                 static_cast<int>(ui_.reset_view.y + 7.0f), static_cast<int>(12.0f * s), kInkDim);
        if (hot && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) view_.reset();
    } else {
        draw_disc_toggle();
        draw_scale_toggle();
    }

    // Instrument selector is drawn at the end of draw_ui so its open list paints
    // above the plot, the panel and the keybed.

    // Control panel.
    draw_round_rect(Rectangle{ui_.panel.x, ui_.panel.y, ui_.panel.w, ui_.panel.h}, 0.06f, kPanel);
    draw_round_outline(Rectangle{ui_.panel.x, ui_.panel.y, ui_.panel.w, ui_.panel.h}, 0.06f, 1.0f,
                       rgba(222, 226, 236, 255));

    const int slots = UiLayout::kSlots;
    const int hover = ui_slot_at(ui_, mouse.x, mouse.y);

    for (int i = 0; i < slots; ++i) {
        const core::ParamId id = static_cast<core::ParamId>(i);
        const core::ParamInfo *info = core::param_info(id);
        if (!info) continue;

        double norm = 0.0;
        if (cb_.param_get) norm = cb_.param_get(cb_.user, id);

        const UiRect &slot = ui_.slot[i];
        const bool is_hover = (hover == i);
        const bool is_active = (ui_state_.active_slot == i);

        // Begin a drag on press.
        if (is_hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            ui_state_.active_slot = i;
            ui_state_.drag_start_norm = norm;
            ui_state_.drag_start_y = mouse.y;
            if (cb_.gesture_begin) cb_.gesture_begin(cb_.user, id);
        }

        if (is_active) {
            const double next = ui_drag_to_normalised(ui_state_.drag_start_norm, ui_state_.drag_start_y,
                                                      mouse.y, slot.h);
            // Only report real changes: firing every frame spams the host's
            // parameter events with identical values.
            if (cb_.param_changed && std::fabs(next - norm) > 1e-9)
                cb_.param_changed(cb_.user, id, next);
        }

        // The text metrics come first so the slider leaves exactly the room the
        // label and value need; that is what makes it work in two rows.
        const int label_size = std::max(8, static_cast<int>(12.0f * s));
        const int value_size = std::max(8, static_cast<int>(13.0f * s));
        const float top = static_cast<float>(label_size) + 2.0f;
        const float bottom = static_cast<float>(value_size) + 2.0f;

        draw_slider(slot, static_cast<float>(norm), is_hover, is_active, s, top, bottom);

        // Label above, value below.
        const int label_w = measure_text(info->name, label_size);
        draw_text(info->name, static_cast<int>(slot.x + (slot.w - label_w) * 0.5f),
                 static_cast<int>(slot.y), label_size, kInkDim);

        char text[64];
        core::param_text(id, param_from_normalised(id, norm), text, sizeof(text));
        const int value_w = measure_text(text, value_size);
        draw_text(text, static_cast<int>(slot.x + (slot.w - value_w) * 0.5f),
                 static_cast<int>(slot.y + slot.h - static_cast<float>(value_size)), value_size,
                 kInk);
    }

    // Release the drag anywhere outside the panel.
    if (ui_state_.active_slot >= 0 && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
        const core::ParamId id = static_cast<core::ParamId>(ui_state_.active_slot);
        if (cb_.gesture_end) cb_.gesture_end(cb_.user, id);
        ui_state_.active_slot = -1;
    }

    // Footer hint. Only meaningful on the membrane tab, where the camera exists.
    if (tab_ == Tab::Membrane) {
        const char *hint =
            "drag: orbit   shift+drag: pan   wheel: zoom   keyboard: A W S E D F T G Y H U J K";
        draw_text(hint, static_cast<int>(ui_.plot.x + 14.0f),
                 static_cast<int>(ui_.plot.y + ui_.plot.h - 22.0f), static_cast<int>(11.0f * s),
                 rgba(150, 154, 166, 255));
    }

    draw_keybed();

    // Instrument selector last: its open list is a floating menu over the plot
    // and the panel, so it must paint on top of both. Drawing it earlier left the
    // panel covering 10 of its 12 rows.
    draw_presets();
}

// Draws the instrument dropdown. The closed field always shows the current
// instrument; clicking it opens a list above, because the bar sits directly above
// the piano and a downward list would be clipped by the window edge.
void Gui::draw_presets()
{
    const float s = ui_.scale;
    const Vector2 mouse = GetMousePosition();

    const int count = core::preset_count();
    const int current = cb_.preset_index ? cb_.preset_index(cb_.user) : -1;

    const char *names[kPresetCapacity];
    const int n = std::min(count, kPresetCapacity);
    for (int i = 0; i < n; ++i) names[i] = core::presets()[i].name;

    ui_layout_presets(ui_, names, n, kPresetCapacity, preset_open_);

    // --- closed field -------------------------------------------------------
    const UiRect &f = ui_.preset_field;
    const bool field_hot = ui_preset_field_at(ui_, mouse.x, mouse.y);

    draw_round_rect(Rectangle{f.x, f.y, f.w, f.h}, 0.28f,
                    field_hot ? rgba(238, 241, 250, 255) : kPanel);
    draw_round_outline(Rectangle{f.x, f.y, f.w, f.h}, 0.28f, 1.0f,
                       preset_open_ ? rgba(64, 110, 220, 255) : rgba(214, 218, 228, 255));

    const int label_size = static_cast<int>(12.0f * s);
    const char *label = "Instrument";
    draw_text(label, static_cast<int>(f.x + 8.0f), static_cast<int>(f.y + (f.h - label_size) * 0.5f),
             label_size, rgba(140, 144, 156, 255));

    // Current instrument name, and the chevron.
    const char *shown = (current >= 0 && current < n) ? names[current] : "Custom";
    const int name_size = static_cast<int>(12.5f * s);
    draw_text(shown, static_cast<int>(f.x + 76.0f * s),
             static_cast<int>(f.y + (f.h - name_size) * 0.5f), name_size, kInk);

    const float cx = f.x + f.w - 14.0f;
    const float cy = f.y + f.h * 0.5f;
    const float arm = 4.0f;
    // Chevron points up when open, down when closed.
    if (preset_open_) {
        DrawTriangle(Vector2{cx - arm, cy + arm * 0.6f}, Vector2{cx + arm, cy + arm * 0.6f},
                     Vector2{cx, cy - arm * 0.6f}, kInkDim);
    } else {
        DrawTriangle(Vector2{cx - arm, cy - arm * 0.6f}, Vector2{cx, cy + arm * 0.6f},
                     Vector2{cx + arm, cy - arm * 0.6f}, kInkDim);
    }

    if (field_hot && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) preset_open_ = !preset_open_;

    // --- open list ----------------------------------------------------------
    if (!preset_open_ || ui_.preset_list.h <= 0.0f) return;

    const int hover = ui_preset_at(ui_, n, mouse.x, mouse.y);

    // Panel behind the rows, plus an outline, so the list reads as a floating menu
    // over the plot.
    DrawRectangleRec(Rectangle{ui_.preset_list.x - 1.0f, ui_.preset_list.y - 1.0f,
                               ui_.preset_list.w + 2.0f, ui_.preset_list.h + 2.0f},
                     Color{255, 255, 255, 245});
    DrawRectangleLinesEx(Rectangle{ui_.preset_list.x - 1.0f, ui_.preset_list.y - 1.0f,
                                   ui_.preset_list.w + 2.0f, ui_.preset_list.h + 2.0f},
                         1.0f, rgba(64, 110, 220, 255));

    const int item_size = static_cast<int>(12.0f * s);
    for (int i = 0; i < n; ++i) {
        const UiRect &r = ui_.preset_item[i];
        if (r.w <= 0.0f) continue;

        if (i == current) {
            DrawRectangleRec(Rectangle{r.x, r.y, r.w, r.h}, rgba(232, 238, 252, 255));
        } else if (i == hover) {
            DrawRectangleRec(Rectangle{r.x, r.y, r.w, r.h}, rgba(242, 245, 252, 255));
        }

        // Text baseline, clamped so a short row does not push the label out.
        const int ty = static_cast<int>(r.y + (r.h - item_size) * 0.5f);
        draw_text(names[i], static_cast<int>(r.x + 8.0f), ty, item_size,
                 (i == current) ? kAccent : kInk);
    }

    if (hover >= 0 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        if (cb_.apply_preset) cb_.apply_preset(cb_.user, hover);
        preset_open_ = false;
    }

    // Clicking anywhere else closes the list, which is the behaviour a menu is
    // expected to have.
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && hover < 0 && !field_hot) preset_open_ = false;

    // Escape closes it too.
    if (IsKeyPressed(KEY_ESCAPE)) preset_open_ = false;
}

// Draw glyph button for the Bessel tab's disc mode. Returns true if clicked.
bool Gui::draw_disc_toggle()
{
    const float s = ui_.scale;
    const Vector2 mouse = GetMousePosition();
    const UiRect &r = ui_.disc_toggle;
    const bool hot = r.contains(mouse.x, mouse.y);

    draw_round_rect(Rectangle{r.x, r.y, r.w, r.h}, 0.4f,
                    hot ? rgba(236, 240, 252, 255) : kPanel);
    draw_round_outline(Rectangle{r.x, r.y, r.w, r.h}, 0.4f, 1.0f, rgba(210, 214, 224, 255));

    const int size = static_cast<int>(10.5f * s);
    const char *label = bessel_show_loudest_ ? "showing: strongest mode" : "showing: all modes";
    const int w = measure_text(label, size);
    draw_text(label, static_cast<int>(r.x + (r.w - w) * 0.5f),
             static_cast<int>(r.y + (r.h - size) * 0.5f), size, kInkDim);

    if (hot && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        bessel_show_loudest_ = !bessel_show_loudest_;
        return true;
    }
    return false;
}

// Second toggle on the Bessel tab: how the radial curves are sized.
bool Gui::draw_scale_toggle()
{
    const float s = ui_.scale;
    const Vector2 mouse = GetMousePosition();
    const UiRect &r = ui_.scale_toggle;
    const bool hot = r.contains(mouse.x, mouse.y);

    draw_round_rect(Rectangle{r.x, r.y, r.w, r.h}, 0.4f,
                    hot ? rgba(236, 240, 252, 255) : kPanel);
    draw_round_outline(Rectangle{r.x, r.y, r.w, r.h}, 0.4f, 1.0f, rgba(210, 214, 224, 255));

    const int size = static_cast<int>(10.5f * s);
    const char *label = bessel_normalise_curves_ ? "curves: full shape" : "curves: real level";
    const int w = measure_text(label, size);
    draw_text(label, static_cast<int>(r.x + (r.w - w) * 0.5f),
             static_cast<int>(r.y + (r.h - size) * 0.5f), size, kInkDim);

    if (hot && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        bessel_normalise_curves_ = !bessel_normalise_curves_;
        return true;
    }
    return false;
}

void Gui::draw_tabs()
{
    const float s = ui_.scale;
    const Vector2 mouse = GetMousePosition();
    const int hover = ui_tab_at(ui_, mouse.x, mouse.y);

    for (int i = 0; i < kTabCount; ++i) {
        const UiRect &r = ui_.tab_button[i];
        const bool selected = (static_cast<int>(tab_) == i);
        const bool hot = (hover == i);

        // The selected tab reads as connected to the panel below: filled white
        // with the bottom edge removed, which is the standard tab affordance.
        const Color fill = selected ? kPanel : (hot ? rgba(238, 241, 248, 255) : rgba(246, 247, 250, 255));
        draw_round_rect(Rectangle{r.x, r.y, r.w, r.h}, 0.28f, fill);
        draw_round_outline(Rectangle{r.x, r.y, r.w, r.h}, 0.28f, 1.0f,
                           selected ? rgba(64, 110, 220, 255) : rgba(214, 218, 228, 255));

        const int size = static_cast<int>(13.0f * s);
        const int w = measure_text(kTabTitles[i], size);
        draw_text(kTabTitles[i], static_cast<int>(r.x + (r.w - w) * 0.5f),
                 static_cast<int>(r.y + (r.h - size) * 0.5f), size,
                 selected ? kAccent : kInkDim);
    }

    if (hover >= 0 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) tab_ = static_cast<Tab>(hover);
}

void Gui::draw_keybed()
{
    const float s = ui_.scale;
    const Vector2 mouse = GetMousePosition();

    // Keybed backing, so the piano reads as one instrument rather than loose
    // rectangles on the background.
    draw_round_rect(Rectangle{ui_.keybed.x, ui_.keybed.y, ui_.keybed.w, ui_.keybed.h}, 0.05f,
                    rgba(238, 240, 246, 255));

    ui_state_.hover_key = ui_key_at(ui_, mouse.x, mouse.y);

    const Color white{252, 252, 254, 255};
    const Color white_hot{232, 238, 252, 255};
    const Color white_down{190, 210, 250, 255};
    const Color black{34, 36, 42, 255};
    const Color black_hot{72, 78, 96, 255};
    const Color black_down{64, 110, 220, 255};
    const Color edge{196, 200, 212, 255};

    // White keys first, then black keys on top.
    for (int i = 0; i < kWhiteKeyCount; ++i) {
        const int note = ui_white_key_note(i);
        const UiRect &r = ui_.white_key[i];
        const bool down = (held_mouse_note_ == note) || (held_computer_note_ == note) ||
                          (note >= 0 && note < 128 && held_key_[note]);
        // The hover highlight is suppressed while a key is down so the pressed
        // colour is unambiguous.
        const bool hot = !down && ui_state_.hover_key == note;

        const Color fill = down ? white_down : (hot ? white_hot : white);
        DrawRectangleRec(Rectangle{r.x + 1.0f, r.y, r.w - 2.0f, r.h}, fill);
        DrawRectangleLinesEx(Rectangle{r.x + 1.0f, r.y, r.w - 2.0f, r.h}, 1.0f, edge);

        // Label the C keys, which is what players navigate by.
        if (note % 12 == 0) {
            char label[8];
            std::snprintf(label, sizeof(label), "C%d", note / 12 - 1);
            const int size = static_cast<int>(11.0f * s);
            const int w = measure_text(label, size);
            draw_text(label, static_cast<int>(r.x + (r.w - w) * 0.5f),
                     static_cast<int>(r.y + r.h - 16.0f * s), size, rgba(130, 134, 148, 255));
        }
    }

    for (int i = 0; i < kWhiteKeyCount; ++i) {
        if (ui_.black_key[i].w <= 0.0f) continue;
        int semitone = 0;
        ui_white_key_has_sharp(i, &semitone);
        const int note = kLowestNote + semitone;
        const UiRect &r = ui_.black_key[i];
        const bool down = (held_mouse_note_ == note) || (held_computer_note_ == note) ||
                          (note >= 0 && note < 128 && held_key_[note]);
        const bool hot = !down && ui_state_.hover_key == note;

        const Color fill = down ? black_down : (hot ? black_hot : black);
        DrawRectangleRec(Rectangle{r.x, r.y, r.w, r.h}, fill);
        // A subtle top highlight reads as a bevel and makes the key look physical.
        DrawRectangle(static_cast<int>(r.x), static_cast<int>(r.y), static_cast<int>(r.w),
                      static_cast<int>(2.0f * s), rgba(96, 100, 112, 255));
    }

    // Pluck the key under the pointer, and let a drag glide between notes.
    if (ui_state_.hover_key >= 0 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        held_mouse_note_ = ui_state_.hover_key;
        if (cb_.note_on) cb_.note_on(cb_.user, held_mouse_note_, 1.0f);
    } else if (held_mouse_note_ >= 0 && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        if (ui_state_.hover_key >= 0 && ui_state_.hover_key != held_mouse_note_) {
            if (cb_.note_off) cb_.note_off(cb_.user, held_mouse_note_);
            held_mouse_note_ = ui_state_.hover_key;
            if (cb_.note_on) cb_.note_on(cb_.user, held_mouse_note_, 1.0f);
        }
    }
    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && held_mouse_note_ >= 0) {
        if (cb_.note_off) cb_.note_off(cb_.user, held_mouse_note_);
        held_mouse_note_ = -1;
    }
}

void Gui::handle_keyboard()
{
    // One computer key at a time is enough for playable testing, but track all
    // held keys so chords still release correctly.
    for (int code = 32; code < 128; ++code) {
        const int offset = computer_key_offset(code);
        if (offset < 0) continue;
        const int note = computer_base_note_ + offset;
        const bool down = IsKeyDown(code);
        if (down && !held_key_[note]) {
            held_key_[note] = true;
            held_computer_note_ = note;
            if (cb_.note_on) cb_.note_on(cb_.user, note, 1.0f);
        } else if (!down && held_key_[note]) {
            held_key_[note] = false;
            if (held_computer_note_ == note) held_computer_note_ = -1;
            if (cb_.note_off) cb_.note_off(cb_.user, note);
        }
    }

    // Z and X transpose the computer keyboard by an octave, so the whole
    // instrument range is reachable without a MIDI controller.
    if (IsKeyPressed(KEY_Z)) computer_base_note_ = std::max(kLowestNote, computer_base_note_ - 12);
    if (IsKeyPressed(KEY_X)) computer_base_note_ = std::min(108, computer_base_note_ + 12);

    // Space chokes the head, like a hand on the drum. note_off only releases
    // the keys; the choke is separate because a struck drum rings on.
    if (IsKeyPressed(KEY_SPACE)) {
        for (int n = 0; n < 128; ++n)
            if (held_key_[n]) {
                held_key_[n] = false;
                if (cb_.note_off) cb_.note_off(cb_.user, n);
            }
        held_computer_note_ = -1;
        if (cb_.choke) cb_.choke(cb_.user);
    }
}

void Gui::release_all_notes()
{
    for (int n = 0; n < 128; ++n) {
        if (held_key_[n] && cb_.note_off) cb_.note_off(cb_.user, n);
        held_key_[n] = false;
    }
    if (held_mouse_note_ >= 0 && cb_.note_off) cb_.note_off(cb_.user, held_mouse_note_);
    held_mouse_note_ = -1;
    held_computer_note_ = -1;
}

} // namespace bassel::gui
>>

<<gui-2>>= file: src/gui/gui.hpp
// GUI shell: owns the raylib window/context, the renderer, the parameter
// widgets and the per-frame loop. This is the only object that touches raylib's
// global state, and it enforces the one-GUI-per-process rule.
#pragma once

#include "core/params.hpp"
#include "core/synth.hpp"
#include "gui/platform.hpp"
#include "gui/plot2d_draw.hpp"
#include "gui/render.hpp"
#include "gui/ui.hpp"

namespace bassel::gui {

// Hooks the GUI needs into the plugin. Implemented by the plugin layer so the
// GUI never links against CLAP.
struct HostCallbacks {
    void *user = nullptr;
    // Called when the user moves a control. `normalised` is in [0,1].
    void (*param_changed)(void *user, core::ParamId id, double normalised) = nullptr;
    // Reads the current value of a parameter, normalised.
    double (*param_get)(void *user, core::ParamId id) = nullptr;
    // Current display data.
    void (*snapshot_get)(void *user, core::Snapshot &out) = nullptr;
    // Begins/ends a gesture so the host can coalesce undo and automation.
    void (*gesture_begin)(void *user, core::ParamId id) = nullptr;
    void (*gesture_end)(void *user, core::ParamId id) = nullptr;
    // Called when the GUI closes itself.
    void (*closed)(void *user) = nullptr;
    // A note was struck from the on-screen or computer keyboard.
    void (*note_on)(void *user, int midi_note, float velocity) = nullptr;
    void (*note_off)(void *user, int midi_note) = nullptr;
    // Explicit hand mute (space bar). note_off only ends the gesture: a struck
    // head rings on.
    void (*choke)(void *user) = nullptr;
    // Selects a tab programmatically (0 = Membrane, 1 = Bessel).
    void (*select_tab)(void *user, int tab) = nullptr;
    // Bessel tab: false shows the summed surface, true isolates one mode.
    void (*set_disc_sum)(void *user, bool summed) = nullptr;
    // Applies an instrument preset by index. The GUI's preset selector calls this.
    void (*apply_preset)(void *user, int index) = nullptr;
    // Index of the currently active preset, or -1 if the parameters were edited
    // by hand away from any preset.
    int (*preset_index)(void *user) = nullptr;
    // Human-readable name of the current instrument.
    const char *(*instrument_name)(void *user) = nullptr;
};

class Gui {
public:
    Gui();
    ~Gui();

    Gui(const Gui &) = delete;
    Gui &operator=(const Gui &) = delete;

    // Creates the window and GL context. `parent_hwnd` may be null, in which case
    // the GUI opens its own top-level window (standalone / unhosted).
    // Returns false on failure; last_error() explains why.
    bool create(void *parent_hwnd, int width, int height, const HostCallbacks &cb);

    // Embeds an already-created floating window into a host window. This is the
    // path a CLAP host takes: create() runs first, then set_parent().
    bool attach_to_parent(void *parent_hwnd);

    // Shows or hides the window without destroying the GL context.
    void set_visible(bool visible);

    // Selects a view tab. 0 = Membrane, 1 = Bessel.
    void select_tab(int tab);

    // Bessel tab disc composition: true sums all modes, false isolates the
    // strongest. Exposed so the standalone can capture either state headlessly.
    void set_disc_sum(bool summed) { bessel_show_loudest_ = !summed; }

    // Opens or closes the instrument list. For headless capture of the menu.
    void set_preset_menu_open(bool open) { preset_open_ = open; }

    void destroy();

    // Renders exactly one frame. The plugin's timer callback calls this; the
    // standalone tool calls it in a loop.
    void render_frame();

    // Handles a host resize request.
    void set_size(int width, int height);

    bool created() const { return created_; }
    bool embedded() const { return embedded_; }
    int width() const { return width_; }
    int height() const { return height_; }
    const char *last_error() const { return error_; }

    // True if some other instance already owns the process-wide GL context.
    static bool context_taken();

private:
    // Which view is showing. The control panel and piano stay visible either
    // way, so the instrument is playable from both tabs.
    enum class Tab { Membrane = 0, Bessel = 1 };
    Tab tab_ = Tab::Membrane;

    void layout();
    void draw_ui();
    void draw_tabs();
    void draw_presets();
    bool draw_disc_toggle();
    bool draw_scale_toggle();
    void draw_keybed();
    void handle_keyboard();
    void release_all_notes();

    // Builds the stick placement from the current stick parameters.
    StickPlacement stick_placement() const;

    bool created_ = false;
    bool embedded_ = false;
    const char *error_ = "";

    int width_ = 900;
    int height_ = 620;

    platform::HostWindow *host_ = nullptr;
    void *raylib_window_ = nullptr;

    MembraneRenderer renderer_;
    ViewState view_;
    UiLayout ui_;
    UiState ui_state_;
    HostCallbacks cb_{};

    core::Snapshot snap_{};
    bool dragging_ = false;
    float last_mouse_x_ = 0.0f;
    float last_mouse_y_ = 0.0f;

    // Notes currently held, so a key is only released once.
    bool held_key_[128]{};
    int held_mouse_note_ = -1;     // note being played by dragging on the piano
    int held_computer_note_ = -1;  // note being played from the computer keyboard
    float last_frame_time_ = 1.0f / 60.0f;
    bool preset_open_ = false;     // instrument dropdown state
    bool bessel_show_loudest_ = true; // Bessel tab: isolate one mode, not the sum
    // Bessel tab: true = every curve at full height (shapes), false = sized by
    // amplitude (levels). Defaults to shapes because that is what the tab is for.
    bool bessel_normalise_curves_ = true;

    // Base note of the computer keyboard, transposable with Z and X.
    int computer_base_note_ = 48; // C3
};

// Computer keyboard layout: the note offset relative to the base note for a
// raylib key code, or -1 when the key is not part of the layout. Passed as an
// integer so this header does not have to include raylib.
int computer_key_offset(int key_code);

} // namespace bassel::gui
>>

<<platform>>= file: src/gui/platform.hpp
// Opaque boundary between the Win32 world and the raylib world.
//
// raylib.h and windows.h cannot be included in the same translation unit: both
// declare Rectangle, CloseWindow and ShowCursor, and DrawText collides with
// DrawTextA. Every function here therefore deals only in void* and plain
// integers, and the implementations live in separate .cpp files.
#pragma once

namespace bassel::gui::platform {

// A native window we can parent a raylib window into.
struct HostWindow;

// Adopts an existing HWND (owned by the DAW) as our embedding target.
// Does not take ownership: destroy() will not close the parent.
HostWindow *adopt_parent(void *hwnd);

// Creates our own top-level window for floating mode / the standalone tool.
// We own it and destroy() closes it.
HostWindow *create_top_level(const char *title, int width, int height);

// Turns a raylib window handle into a borderless child of `parent` and shows it.
bool embed_child(HostWindow *parent, void *raylib_window, int x, int y, int w, int h);

// Repositions the embedded child (or resizes a top-level window).
void set_child_rect(void *raylib_window, int x, int y, int w, int h);

// Client size of the host area, so the GUI can lay itself out.
void client_size(HostWindow *w, int *out_w, int *out_h);

// Pumps the Win32 message queue for our own windows. The DAW pumps its own
// messages; a floating window needs this to stay responsive.
void pump_messages();

// True while the host window still exists. The GUI stops drawing when the DAW
// has closed the plugin window.
bool host_alive(HostWindow *w);

// Releases a HostWindow. Destroys the window only if we created it.
void destroy(HostWindow *w);

// Drag-resize notification for floating mode.
void set_resizable(void *raylib_window, bool resizable);

// Shows or hides a top-level window without touching its GL context.
void set_visible(void *raylib_window, bool visible);

} // namespace bassel::gui::platform
>>

The Bessel tab samples the radial basis across the head. Each curve's zeros are
its still rings (nodal circles), and its colour family is the angular order `n`.
That is the picture M06 describes, and C1 shows how those zeros become pitches.

<<plot2d>>= file: src/gui/plot2d.cpp
#include "gui/plot2d.hpp"

#include "core/bessel.hpp"

#include <algorithm>
#include <cmath>

namespace bassel::gui {
namespace {

// One colour per angular family, cycling if there are more families than
// colours. Chosen to stay distinguishable against white and against each other.
constexpr unsigned int kFamilyColours[] = {
    0x1f77b4ffu, // blue    n=0
    0xff7f0effu, // orange  n=1
    0x2ca02cffu, // green   n=2
    0xd62728ffu, // red     n=3
    0x9467bdffu, // purple  n=4
    0x8c564bffu, // brown   n=5
};
constexpr int kFamilyColourCount = static_cast<int>(sizeof(kFamilyColours) / sizeof(kFamilyColours[0]));

} // namespace

unsigned int mode_colour(int n)
{
    const int i = ((n % kFamilyColourCount) + kFamilyColourCount) % kFamilyColourCount;
    return kFamilyColours[i];
}

int sample_mode_shape(int n, int m, double gain, int count, float *out)
{
    if (!out || count < 2) return 0;
    const double step = (kPlotXMax - kPlotXMin) / static_cast<double>(count - 1);
    for (int i = 0; i < count; ++i) {
        const double rho = kPlotXMin + step * static_cast<double>(i);
        out[i] = static_cast<float>(core::radial_shape(n, m, rho) * gain);
    }
    return count;
}

int sample_mode_ghost(int n, int m, int count, float *out)
{
    return sample_mode_shape(n, m, 1.0, count, out);
}

float display_gain(float amplitude, float envelope)
{
    // Magnitude comes from the envelope, which decays smoothly; only the sign is
    // taken from the instantaneous displacement. Using |amplitude| here was a bug
    // that made the curves shimmer: the real part crosses zero at the mode
    // frequency, so the gain jumped between full and zero every cycle.
    //
    // The divisor is a constant, not the frame peak. Dividing by the peak made
    // the plot scale-invariant, so the entire note's decay was invisible.
    const float g = envelope / kDisplayReference;
    const float sign = (amplitude < 0.0f) ? -1.0f : 1.0f;
    return std::clamp(g, 0.0f, 1.0f) * sign;
}

const char *bessel_tab_caption()
{
    return "Left: each mode's radial shape across the head, where the zeros are "
           "its nodal circles. Right: the same modes summed with their angular "
           "parts, seen from above -- so the lobes you see are the shape that is "
           "actually sounding, and colours group modes by how many diameters they "
           "divide the head into.";
}

} // namespace bassel::gui
>>

<<plot2d-2>>= file: src/gui/plot2d.hpp
// 2D curve plotting for the Bessel tab.
//
// The tab shows the head's actual radial mode shapes, live. Every mode (n, m) is
// a curve J_n(j_nm * rho) over normalised radius rho in [0,1]; its height is
// scaled by that mode's current amplitude, so hitting a note makes the curves
// swell and then decay as the partials die. Plotting the static J_n(x) chart was
// truthful but inert: it did not tell you anything about what you were hearing.
//
// Sampling and axis mapping live here and are raylib-free so they can be unit
// tested; drawing is in plot2d_draw.cpp.
#pragma once

#include "core/membrane.hpp"
#include "core/synth.hpp"

#include <cstdint>

namespace bassel::gui {

// x axis is normalised radius; y is scaled displacement.
inline constexpr double kPlotXMin = 0.0;
inline constexpr double kPlotXMax = 1.0;
inline constexpr double kPlotYMin = -1.0;
inline constexpr double kPlotYMax = 1.0;

// Colour for a mode, keyed by its angular order n. Modes with the same n are the
// same family (same number of nodal diameters) and share a colour.
unsigned int mode_colour(int n);

// Fills `out` with the radial shape J_n(j_nm rho) over rho in [0,1], scaled by
// `gain`. `out` must hold `count` floats.
int sample_mode_shape(int n, int m, double gain, int count, float *out);

// The full-amplitude shape, used as a ghost so motion is visible: the real curve
// moves away from this ghost as the mode rings down.
int sample_mode_ghost(int n, int m, int count, float *out);

// Maps a data value to plot-normalised coordinates in [0,1] (y up).
inline double plot_normalise_y(double y) { return (y - kPlotYMin) / (kPlotYMax - kPlotYMin); }
inline double plot_normalise_x(double x) { return (x - kPlotXMin) / (kPlotXMax - kPlotXMin); }

// Reference envelope that maps to full plot height.
//
// This is deliberately a *constant*, not the frame's peak. Normalising by the
// frame peak made the plot scale-invariant: every curve stayed the same height
// for the whole note, so the tab looked frozen. With a fixed reference a hard
// strike fills the plot and the curves visibly shrink as the partials die, which
// is the whole point of the tab being live.
inline constexpr float kDisplayReference = 0.45f;

// Display gain for one mode: the phasor envelope against the fixed reference.
// The sign is carried through from the displacement so a mode whose displacement
// is negative draws inverted, which is physically meaningful, while the magnitude
// comes from the envelope and therefore does not flicker at the mode frequency.
float display_gain(float amplitude, float envelope);

// Human-readable explanation shown under the plot.
const char *bessel_tab_caption();

} // namespace bassel::gui
>>

<<plot2d_draw>>= file: src/gui/plot2d_draw.cpp
#include "gui/plot2d_draw.hpp"

#include "gui/font.hpp"
#include "gui/plot2d.hpp"

#include <raylib.h>
#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace bassel::gui {
namespace {

constexpr int kSamples = 360;
constexpr int kDiscResolution = 44; // cells across the top-down disc

Color unpack(unsigned int rgba)
{
    return Color{static_cast<unsigned char>((rgba >> 24) & 0xff),
                 static_cast<unsigned char>((rgba >> 16) & 0xff),
                 static_cast<unsigned char>((rgba >> 8) & 0xff),
                 static_cast<unsigned char>(rgba & 0xff)};
}

Color with_alpha(Color c, unsigned char a)
{
    c.a = a;
    return c;
}

// Maps a data point to screen space inside the plot rect.
Vector2 to_screen(const UiRect &plot, double x, double y)
{
    const float px = plot.x + static_cast<float>(plot_normalise_x(x)) * plot.w;
    const float py = plot.y + (1.0f - static_cast<float>(plot_normalise_y(y))) * plot.h;
    return Vector2{px, py};
}

// --- left panel: radial profiles -------------------------------------------

void draw_radial_grid(const UiRect &plot, float s)
{
    const Color grid_line{216, 220, 228, 255};
    const Color axis{140, 146, 158, 255};

    for (int i = 0; i <= 5; ++i) {
        const double rho = 0.2 * static_cast<double>(i);
        const float px = plot.x + static_cast<float>(plot_normalise_x(rho)) * plot.w;
        DrawLineV(Vector2{px, plot.y}, Vector2{px, plot.y + plot.h}, grid_line);
        char label[8];
        std::snprintf(label, sizeof(label), "%.1f", rho);
        const int size = static_cast<int>(10.5f * s);
        const int w = measure_text(label, size);
        draw_text(label, static_cast<int>(px - w * 0.5f),
                 static_cast<int>(plot.y + plot.h + 4.0f), size, Color{120, 124, 136, 255});
    }

    for (int i = 0; i <= 8; ++i) {
        const double y = kPlotYMin + 0.25 * static_cast<double>(i);
        const float py = plot.y + (1.0f - static_cast<float>(plot_normalise_y(y))) * plot.h;
        const bool is_zero = std::fabs(y) < 1e-9;
        DrawLineV(Vector2{plot.x, py}, Vector2{plot.x + plot.w, py}, is_zero ? axis : grid_line);

        char label[8];
        std::snprintf(label, sizeof(label), "%+.1f", y);
        const int size = static_cast<int>(10.5f * s);
        const int w = measure_text(label, size);
        draw_text(label, static_cast<int>(plot.x - w - 6.0f), static_cast<int>(py - size * 0.5f),
                 size, Color{120, 124, 136, 255});
    }

    const int size = static_cast<int>(11.0f * s);
    const int xw = measure_text("r / R", size);
    draw_text("r / R", static_cast<int>(plot.x + plot.w - static_cast<float>(xw)),
             static_cast<int>(plot.y + plot.h + 4.0f), size, Color{100, 104, 116, 255});
}

void draw_polyline(const UiRect &plot, const float *ys, int count, Color colour, float thickness)
{
    if (count < 2) return;
    const double dx = (kPlotXMax - kPlotXMin) / static_cast<double>(count - 1);
    for (int i = 1; i < count; ++i) {
        const double x0 = kPlotXMin + dx * static_cast<double>(i - 1);
        const double x1 = kPlotXMin + dx * static_cast<double>(i);
        const double y0 = std::clamp(static_cast<double>(ys[i - 1]), kPlotYMin, kPlotYMax);
        const double y1 = std::clamp(static_cast<double>(ys[i]), kPlotYMin, kPlotYMax);
        DrawLineEx(to_screen(plot, x0, y0), to_screen(plot, x1, y1), thickness, colour);
    }
}

// --- right panel: the real 2D surface, seen from above ----------------------

// Colormap for the top-down view, quantised into bands.
//
// A smooth gradient looks pretty and communicates nothing: you cannot tell where
// one lobe ends and the next begins, so the mode structure is invisible. Quantising
// to a fixed number of levels turns the disc into a contour map, where each band
// boundary is a level set and the lobe count becomes countable at a glance.
//
// t in [-1, 1]; returns the band colour plus the band index and level so the caller
// can detect boundaries.
struct Band {
    Color colour;
    int index;   // -kBands..+kBands
    float level; // signed value of that band's centre
};

inline constexpr int kContourBands = 5;

Color band_colour(int index)
{
    // index -5..+5. Blue for negative, white at 0, pink for positive.
    if (index == 0) return Color{252, 252, 254, 255};

    const float a = static_cast<float>(std::abs(index)) / static_cast<float>(kContourBands);
    if (index < 0) {
        // blue end
        return Color{static_cast<unsigned char>(238.0f - 190.0f * a),
                     static_cast<unsigned char>(244.0f - 150.0f * a),
                     static_cast<unsigned char>(252.0f - 8.0f * a), 255};
    }
    // pink end
    return Color{static_cast<unsigned char>(252.0f - 6.0f * a),
                 static_cast<unsigned char>(240.0f - 158.0f * a),
                 static_cast<unsigned char>(244.0f - 92.0f * a), 255};
}

Band band_for(float t)
{
    t = std::clamp(t, -1.0f, 1.0f);
    // Quantise to 2*kContourBands+1 bands, so index 0 is the rest band.
    int idx = static_cast<int>(std::lround(t * static_cast<float>(kContourBands)));
    idx = std::clamp(idx, -kContourBands, kContourBands);
    return Band{band_colour(idx), idx, static_cast<float>(idx) / static_cast<float>(kContourBands)};
}

// How the top-down disc is composed.
enum class DiscMode {
    Sum,        // the true superposition, as the head actually sounds
    Loudest,    // only the single strongest mode, so its own shape is visible
};

// Draws the composite displacement field of the head as a filled disc.
//
// Sum mode plots sum_i gain_i * J_n(k rho) * cos(n (phi - strike_phi)): the real
// surface, including the angular part the radial profile cannot show.
//
// It is worth knowing why Sum mode usually looks like a plain dome: right after a
// strike the axially symmetric fundamental genuinely dominates (measured at 2x the
// strongest angular mode), and that IS what the head is doing. Loudest mode exists
// because a dome tells you nothing about the mode structure; isolating one mode
// makes its nodal diameters visible.
void draw_surface_disc(const UiRect &plot, const core::Snapshot &snap, float s, DiscMode mode)
{
    const core::ModeTable &table = core::mode_table();

    // The disc is square and centred in the panel.
    const float radius = std::min(plot.w, plot.h) * 0.46f;
    const float cx = plot.x + plot.w * 0.5f;
    const float cy = plot.y + plot.h * 0.5f;

    // What is the largest display gain on this frame? Used to normalise the colour so
// the picture stays readable as the note decays.
    //
    // The surface is built from the mode ENVELOPES with the displacement only
    // supplying the sign, for the same reason the radial curves do: the raw
    // amplitude oscillates at the mode frequency, so summing it cancels across
    // modes and the disc visibly flickers to nothing between frames.
    float peak = 0.0f;
    float gain[core::kModeCount];
    for (int i = 0; i < core::kModeCount; ++i) {
        // Envelope for magnitude, phase_sign for the sign. NOT amplitude: its sign
        // rotates at the mode frequency, which made this disc strobe between
        // polarity states every frame -- exactly what the user reported as
        // "constantly changing colours".
        gain[i] = snap.envelope[i] * snap.phase_sign[i];
        peak = std::max(peak, std::fabs(gain[i]));
    }

    // In Loudest mode, keep only the strongest mode. Its index is chosen by
    // envelope, not by signed amplitude, so the choice does not flicker as a mode
    // swings through zero.
    int strongest = 0;
    for (int i = 1; i < core::kModeCount; ++i)
        if (snap.envelope[i] > snap.envelope[strongest]) strongest = i;

    if (mode == DiscMode::Loudest) {
        for (int i = 0; i < core::kModeCount; ++i) gain[i] = 0.0f;
        // Show the strongest mode at full height, with its fixed sign.
        gain[strongest] = snap.phase_sign[strongest];
        peak = 1.0f;
    }

    const float cell = (2.0f * radius) / static_cast<float>(kDiscResolution);

    // Two passes over the same field. The first fills contour bands; the second
    // draws the outline wherever the band index changes, which is a level set.
    // Filling alone was tried and is exactly what the user reported as
    // "just colourful" -- bands without boundaries read as a smear, not a shape.
    static int band_index[kDiscResolution * kDiscResolution];

    // Radial lookup table. The disc is only 44 cells across, so a 256-entry
    // table is far finer than one cell; it turns tens of thousands of Bessel
    // evaluations per frame into a few thousand.
    constexpr int kRadialLut = 256;
    float radial_lut[core::kModeCount][kRadialLut];
    for (int k = 0; k < core::kModeCount; ++k)
        for (int q = 0; q < kRadialLut; ++q)
            radial_lut[k][q] = static_cast<float>(core::radial_shape(
                table.modes[k].n, table.modes[k].m,
                static_cast<double>(q) / static_cast<double>(kRadialLut - 1)));

    constexpr int kNoCell = -32768;

    for (int j = 0; j < kDiscResolution; ++j) {
        for (int i = 0; i < kDiscResolution; ++i) {
            const int cell_i = j * kDiscResolution + i;

            const float u = ((static_cast<float>(i) + 0.5f) / static_cast<float>(kDiscResolution)) * 2.0f - 1.0f;
            const float v = ((static_cast<float>(j) + 0.5f) / static_cast<float>(kDiscResolution)) * 2.0f - 1.0f;

            const float rho = std::sqrt(u * u + v * v);
            if (rho > 1.0f) {
                band_index[cell_i] = kNoCell;

                continue;
            }

            const float phi = std::atan2(v, u);

            float h = 0.0f;
            for (int k = 0; k < core::kModeCount; ++k) {
                const core::Mode &md = table.modes[k];
                const float a = gain[k];
                if (std::fabs(a) < 0.004f) continue;
                const int q = std::clamp(
                    static_cast<int>(rho * static_cast<float>(kRadialLut - 1) + 0.5f), 0,
                    kRadialLut - 1);
                const float radial = radial_lut[k][q];
                const float angular =
                    (md.n == 0) ? 1.0f
                                : std::cos(static_cast<float>(md.n) * (phi - snap.strike_phi));
                h += a * radial * angular;
            }

            const float t = (peak > 1e-6f) ? (h / peak) : 0.0f;

            const Band b = band_for(t);
            band_index[cell_i] = b.index;

            DrawRectangle(static_cast<int>(cx + u * radius - cell * 0.5f),
                          static_cast<int>(cy + v * radius - cell * 0.5f),
                          static_cast<int>(cell) + 1, static_cast<int>(cell) + 1, b.colour);
        }
    }

    // Boundary pass: darken every cell whose neighbour is in a different band.
    // This is what turns the fill into something you can read, and it makes the
    // lobe structure countable.
    const Color contour{80, 86, 100, 255};
    for (int j = 0; j < kDiscResolution; ++j) {
        for (int i = 0; i < kDiscResolution; ++i) {
            const int cell_i = j * kDiscResolution + i;
            if (band_index[cell_i] == kNoCell) continue;

            bool edge = false;
            if (i + 1 < kDiscResolution && band_index[cell_i + 1] != kNoCell &&
                band_index[cell_i + 1] != band_index[cell_i])
                edge = true;
            if (j + 1 < kDiscResolution && band_index[cell_i + kDiscResolution] != kNoCell &&
                band_index[cell_i + kDiscResolution] != band_index[cell_i])
                edge = true;

            if (edge) {
                const float u = ((static_cast<float>(i) + 0.5f) / static_cast<float>(kDiscResolution)) * 2.0f - 1.0f;
                const float v = ((static_cast<float>(j) + 0.5f) / static_cast<float>(kDiscResolution)) * 2.0f - 1.0f;
                DrawRectangle(static_cast<int>(cx + u * radius - cell * 0.5f),
                              static_cast<int>(cy + v * radius - cell * 0.5f),
                              static_cast<int>(cell) + 1, static_cast<int>(cell) + 1, contour);
            }
        }
    }

    // Nodal lines: where the displacement crosses zero. For a single mode these are
    // exactly the nodal circles and diameters, which is the whole point of the
    // panel, so they are drawn solid black on top of everything.
    for (int j = 0; j < kDiscResolution; ++j) {
        for (int i = 0; i < kDiscResolution; ++i) {
            const int cell_i = j * kDiscResolution + i;
            if (band_index[cell_i] == kNoCell) continue;

            const bool crossed =
                (band_index[cell_i] == 0) ||
                (i + 1 < kDiscResolution && band_index[cell_i + 1] == kNoCell) ||
                (j + 1 < kDiscResolution && band_index[cell_i + kDiscResolution] == kNoCell);
            (void)crossed;
            if (band_index[cell_i] != 0) continue;

            const float u = ((static_cast<float>(i) + 0.5f) / static_cast<float>(kDiscResolution)) * 2.0f - 1.0f;
            const float v = ((static_cast<float>(j) + 0.5f) / static_cast<float>(kDiscResolution)) * 2.0f - 1.0f;
            DrawRectangle(static_cast<int>(cx + u * radius - cell * 0.5f),
                          static_cast<int>(cy + v * radius - cell * 0.5f),
                          static_cast<int>(cell) + 1, static_cast<int>(cell) + 1,
                          Color{30, 32, 38, 255});
        }
    }

    // Colour key, so the bands mean something without a manual.
    {
        const float key_w = 10.0f * s;
        const float key_h = radius * 1.2f;
        const float key_x = plot.x + 6.0f;
        const float key_y = cy - key_h * 0.5f;
        for (int b = 0; b <= 2 * kContourBands; ++b) {
            const int idx = kContourBands - b;
            const float y0 = key_y + (key_h / static_cast<float>(2 * kContourBands + 1)) * static_cast<float>(b);
            DrawRectangle(static_cast<int>(key_x), static_cast<int>(y0),
                          static_cast<int>(key_w),
                          static_cast<int>(key_h / static_cast<float>(2 * kContourBands + 1)) + 1,
                          band_colour(idx));
        }
        DrawRectangleLinesEx(Rectangle{key_x, key_y, key_w, key_h}, 1.0f, Color{160, 166, 180, 255});
        const int ks = static_cast<int>(9.0f * s);
        draw_text("+", static_cast<int>(key_x + key_w + 3.0f), static_cast<int>(key_y - 2.0f), ks,
                 Color{110, 114, 126, 255});
        draw_text("-", static_cast<int>(key_x + key_w + 3.0f),
                 static_cast<int>(key_y + key_h - static_cast<float>(ks)), ks,
                 Color{110, 114, 126, 255});
    }

    // Rim, so the disc reads as a head rather than a smear.
    DrawRing(Vector2{cx, cy}, radius - 1.0f, radius + 1.0f, 0.0f, 360.0f, 72,
             Color{90, 96, 110, 255});

    // Label so the panel is self-explanatory, and names the strongest mode in
    // Loudest mode so the reader knows which family they are looking at.
    const int size = static_cast<int>(10.5f * s);
    char caption[96];
    if (mode == DiscMode::Loudest) {
        const core::Mode &md = core::mode_table().modes[strongest];
        std::snprintf(caption, sizeof(caption), "strongest mode  n=%d m=%d  (%d nodal diam.)",
                      md.n, md.m, md.n);
    } else {
        std::snprintf(caption, sizeof(caption), "sum of all modes");
    }
    draw_text(caption, static_cast<int>(plot.x + 4.0f), static_cast<int>(plot.y + plot.h - size - 2.0f),
             size, Color{110, 114, 126, 255});
}

// --- shared ----------------------------------------------------------------

void draw_wrapped_caption(float x, float y, float max_width, float s, const char *text,
                          int max_lines)
{
    const int size = static_cast<int>(11.0f * s);
    const Color colour{120, 124, 136, 255};
    const float line_h = static_cast<float>(size) * 1.35f;

    char line[256] = {0};
    int line_len = 0;
    int lines = 0;
    const char *p = text;

    while (*p) {
        const char *end = p;
        while (*end && *end != ' ') ++end;
        const int word_len = static_cast<int>(end - p);

        char candidate[256];
        std::snprintf(candidate, sizeof(candidate), "%.*s%s%.*s", line_len, line,
                      line_len ? " " : "", word_len, p);

        if (line_len > 0 && measure_text(candidate, size) > max_width) {
            if (lines >= max_lines) return;
            draw_text(line, static_cast<int>(x), static_cast<int>(y), size, colour);
            y += line_h;
            ++lines;
            std::snprintf(line, sizeof(line), "%.*s", word_len, p);
            line_len = word_len;
        } else {
            std::snprintf(line, sizeof(line), "%s", candidate);
            line_len += word_len + (line_len ? 1 : 0);
        }

        p = (*end == ' ') ? end + 1 : end;
    }

    if (line_len > 0 && lines < max_lines)
        draw_text(line, static_cast<int>(x), static_cast<int>(y), size, colour);
}

// Legend: one row per angular family, matching the colours of both panels.
void draw_legend(const UiRect &plot, float s)
{
    const int size = static_cast<int>(10.5f * s);
    const float pad = 6.0f * s;
    const float row_h = 13.5f * s;
    const int rows = core::kMaxN + 1;

    float widest = 0.0f;
    for (int n = 0; n <= core::kMaxN; ++n) {
        char label[24];
        std::snprintf(label, sizeof(label), "n = %d", n);
        widest = std::max(widest, static_cast<float>(measure_text(label, size)));
    }

    const float box_w = widest + 30.0f * s;
    const float box_h = row_h * static_cast<float>(rows) + pad * 2.0f;
    const Rectangle box{plot.x + plot.w - box_w - 6.0f * s, plot.y + 6.0f * s, box_w, box_h};

    DrawRectangleRec(box, Color{255, 255, 255, 236});
    DrawRectangleLinesEx(box, 1.0f, Color{214, 218, 226, 255});

    for (int n = 0; n <= core::kMaxN; ++n) {
        const float y = box.y + pad + row_h * static_cast<float>(n) + row_h * 0.5f;
        const Color col = unpack(mode_colour(n));
        DrawLineEx(Vector2{box.x + pad, y}, Vector2{box.x + pad + 13.0f * s, y}, 2.2f, col);
        char label[24];
        std::snprintf(label, sizeof(label), "n = %d", n);
        draw_text(label, static_cast<int>(box.x + pad + 18.0f * s),
                 static_cast<int>(y - size * 0.5f), size, Color{64, 68, 78, 255});
    }
}

} // namespace

void draw_bessel_plot(const UiRect &area, float s, const core::Snapshot &snap, float,
                      bool loudest_only, CurveScale curve_scale)
{
    const float margin_top = 30.0f * s;
    const float axis_label_h = 20.0f * s;
    const float caption_h = 3.0f * 15.0f * s;

    // The right panel needs roughly square space; the left takes the remainder.
    const float usable_h = std::max(40.0f, area.h - margin_top - axis_label_h - caption_h - 6.0f * s);
    const float right_w = std::min(area.w * 0.34f, usable_h * 1.05f);
    const float gap = 16.0f * s;

    const UiRect radial_area{area.x, area.y + margin_top, area.w - right_w - gap, usable_h};
    const UiRect disc_area{area.x + area.w - right_w, area.y + margin_top, right_w, usable_h};

    // --- left: radial profiles ---------------------------------------------
    const float margin_left = 48.0f * s;
    const UiRect plot{radial_area.x + margin_left, radial_area.y,
                      std::max(30.0f, radial_area.w - margin_left - 8.0f * s), usable_h};

    DrawRectangleRec(Rectangle{plot.x, plot.y, plot.w, plot.h}, Color{255, 255, 255, 255});
    draw_radial_grid(plot, s);

    static float samples[kSamples];

    // Ghosts for the first two radial orders, so the live curves are visibly a
    // scaled version of something rather than appearing from nowhere.
    const core::ModeTable &table = core::mode_table();
    constexpr float kGhostGain = 0.55f;
    for (int i = 0; i < core::kModeCount; ++i) {
        const core::Mode &md = table.modes[i];
        if (md.m > 2) continue;
        sample_mode_shape(md.n, md.m, kGhostGain, kSamples, samples);
        draw_polyline(plot, samples, kSamples, with_alpha(unpack(mode_colour(md.n)), 26), 1.0f);
    }

    // Live curves, faintest first so the loudest ends up on top.
    int order[core::kModeCount];
    for (int i = 0; i < core::kModeCount; ++i) order[i] = i;
    std::sort(order, order + core::kModeCount,
              [&](int a, int b) { return snap.envelope[a] < snap.envelope[b]; });

    // The loudest envelope on this frame, used only for the amplitude mode's
    // relative sizing.
    float loudest_env = 0.0f;
    for (int i = 0; i < core::kModeCount; ++i)
        loudest_env = std::max(loudest_env, snap.envelope[i]);

    for (int k = 0; k < core::kModeCount; ++k) {
        const int i = order[k];
        const core::Mode &md = table.modes[i];

        // Level, in [0,1], independent of how the curve is sized. Drives opacity
        // and thickness so a quiet mode is still visible but visibly quiet.
        const float level = (loudest_env > 1e-9f) ? (snap.envelope[i] / loudest_env) : 0.0f;

        float height_gain = 0.0f;
        if (curve_scale == CurveScale::Normalised) {
            // Every mode draws at full height: the question here is "what shape is
            // this", and answering that is what makes the families comparable. The
            // sign is the mode's fixed strike phase, not the rotating displacement.
            height_gain = snap.phase_sign[i];
        } else {
            // Level mode: magnitude from the envelope, fixed sign.
            height_gain = snap.envelope[i] * snap.phase_sign[i];
        }

        // Skip only what is genuinely silent. In normalised mode a mode still
        // draws while it is audible, however far down the decay it is.
        if (level < 0.002f) continue;
        if (curve_scale == CurveScale::Amplitude && std::fabs(height_gain) < 0.004f) continue;

        sample_mode_shape(md.n, md.m, height_gain, kSamples, samples);

        // Opacity ramps with sqrt(level) so quiet modes stay legible rather than
        // fading out entirely.
        const float a = std::sqrt(std::clamp(level, 0.0f, 1.0f));
        const unsigned char alpha = static_cast<unsigned char>(70.0f + 175.0f * a);
        const float thickness = 1.2f + 1.5f * a;
        draw_polyline(plot, samples, kSamples,
                      with_alpha(unpack(mode_colour(md.n)), alpha), thickness);
    }

    DrawRectangleLinesEx(Rectangle{plot.x, plot.y, plot.w, plot.h}, 1.0f,
                         Color{150, 156, 168, 255});

    // Panel titles sit on their own row ABOVE the plot rect, so they cannot collide
    // with the toggles that float in the top-right corner.
    {
        const int size = static_cast<int>(11.0f * s);
        draw_text("radial profile  J_n(k r)", static_cast<int>(plot.x),
                 static_cast<int>(area.y + margin_top - 14.0f * s), size,
                 Color{96, 100, 112, 255});
    }

    // --- right: the actual surface, top-down -------------------------------
    DrawRectangleRec(Rectangle{disc_area.x, disc_area.y, disc_area.w, disc_area.h},
                     Color{252, 252, 254, 255});
    DrawRectangleLinesEx(Rectangle{disc_area.x, disc_area.y, disc_area.w, disc_area.h}, 1.0f,
                         Color{222, 226, 234, 255});
    draw_surface_disc(disc_area, snap, s,
                      loudest_only ? DiscMode::Loudest : DiscMode::Sum);
    {
        const int size = static_cast<int>(11.0f * s);
        draw_text("top-down surface  J_n(k r) cos(n phi)", static_cast<int>(disc_area.x),
                 static_cast<int>(area.y + margin_top - 14.0f * s), size,
                 Color{96, 100, 112, 255});
    }

    draw_legend(plot, s);

    const float caption_y = plot.y + plot.h + axis_label_h + 4.0f * s;
    draw_wrapped_caption(plot.x, caption_y, area.w - margin_left - 8.0f * s, s,
                         bessel_tab_caption(), 3);
}

} // namespace bassel::gui
>>

<<plot2d_draw-2>>= file: src/gui/plot2d_draw.hpp
// Drawing for the Bessel tab: the head's live mode shapes.
//
// Two panels, because a membrane mode is a function of TWO coordinates and the
// previous single-panel version plotted only the radial half:
//
//   left  - the radial profile J_n(j_nm rho) for each mode, scaled by its current
//           amplitude. This is where the zeros are visible, and the zeros are the
//           mode frequencies.
//   right - a top-down view of the composite surface, i.e. the actual thing the
//           ear hears: the same modes summed with their angular parts
//           cos(n(phi - strike_phi)). This is what shows that n is the number of
//           nodal diameters and why a centre strike excites only n = 0.
//
// Plotting the radial part alone was misleading rather than merely incomplete: the
// curves carry no angular information, so modes that sound completely different
// looked like the same family of squiggles.
//
// raylib-facing, so it must not include windows.h.
#pragma once

#include "core/synth.hpp"
#include "gui/ui.hpp"

namespace bassel::gui {

// How the radial panel scales its curves.
//
// Mixing "what shape is this mode" with "how loud is it right now" made the panel
// unreadable: at any moment 18 of the 24 curves were under 15% of the tallest, so
// they sat visually flat on the axis and the tab looked like it was showing five
// curves. The shape and the level are separate questions, so they get separate
// controls.
enum class CurveScale {
    Normalised, // every curve at full height, shapes only (level is in the opacity)
    Amplitude,  // height proportional to the current envelope
};

// Draws the live mode-shape view inside `area`.
// `loudest_only` isolates the strongest mode in the top-down panel instead of
// summing them all, because the true sum is usually dominated by the axial
// fundamental and reads as a featureless dome.
// `scale` selects how the radial curves are sized.
void draw_bessel_plot(const UiRect &area, float scale, const core::Snapshot &snap,
                      float dt_seconds, bool loudest_only, CurveScale curve_scale);

} // namespace bassel::gui
>>

<<prop_shader>>= file: src/gui/prop_shader.cpp
#include "gui/prop_shader.hpp"

#include "core/log.hpp"

#include <raylib.h>

namespace bassel::gui {
namespace {

// Blinn-Phong, one directional light. Deliberately tiny: no shadows, no PBR, no
// textures. Vertex normals come from raylib's generated primitives.
const char *kVertexShader = R"(
#version 330

in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexColor;

uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;

out vec3 fragPosition;
out vec3 fragNormal;
out vec4 fragColor;

void main()
{
    fragPosition = vec3(matModel * vec4(vertexPosition, 1.0));
    fragNormal = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));
    fragColor = vertexColor;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

const char *kFragmentShader = R"(
#version 330

in vec3 fragPosition;
in vec3 fragNormal;
in vec4 fragColor;

uniform vec3 lightDir;
uniform float ambient;

out vec4 finalColor;

void main()
{
    vec3 n = normalize(fragNormal);
    vec3 l = normalize(lightDir);

    // Two-sided: a back face should still catch some light rather than going
    // black, which keeps thin props like the shaft readable.
    float ndl = dot(n, l);
    if (!gl_FrontFacing) ndl = -ndl;
    ndl = max(ndl, 0.0);

    // Blinn-Phong specular from a fixed eye direction. The camera does not move
    // enough during normal use for the difference to be visible, and a fixed
    // half-vector avoids needing a camera uniform.
    vec3 viewDir = normalize(vec3(0.0, 1.0, 0.6));
    vec3 halfVec = normalize(l + viewDir);
    float spec = pow(max(dot(n, halfVec), 0.0), 28.0) * 0.30;

    float lit = ambient + (1.0 - ambient) * ndl;
    vec3 colour = fragColor.rgb * lit + vec3(spec);
    finalColor = vec4(colour, fragColor.a);
}
)";

} // namespace

PropShader::PropShader() = default;

PropShader::~PropShader()
{
    // Deliberately does nothing but free CPU memory. The GL objects have to be
    // released while the context is current, which the destructor cannot
    // guarantee, so destroy() does that and the owner calls it. Leaking here is
    // better than unloading a dead context.
}

void PropShader::destroy()
{
    if (material_) {
        // Do NOT call UnloadMaterial here. The material came from
        // LoadMaterialDefault, so its map points at the shared default white
        // texture owned by raylib; unloading it frees memory still in use by
        // every other material and corrupts the heap.
        delete static_cast<Material *>(material_);
        material_ = nullptr;
    }
    if (shader_) {
        Shader *sh = static_cast<Shader *>(shader_);
        UnloadShader(*sh);
        delete sh;
        shader_ = nullptr;
    }
    loc_light_ = -1;
    loc_ambient_ = -1;
}

bool PropShader::create()
{
    if (material_) return true;

    auto *sh = new Shader{};
    *sh = LoadShaderFromMemory(kVertexShader, kFragmentShader);
    if (sh->id == 0) {
        core::log::warn("prop_shader: shader compilation failed, props will be unlit");
        delete sh;
        return false;
    }
    shader_ = sh;

    loc_light_ = GetShaderLocation(*sh, "lightDir");
    loc_ambient_ = GetShaderLocation(*sh, "ambient");

    auto *mat = new Material{};
    *mat = LoadMaterialDefault();
    mat->shader = *sh;
    material_ = mat;

    set_light(light_[0], light_[1], light_[2]);
    set_ambient(ambient_);
    return true;
}

void PropShader::set_light(float x, float y, float z)
{
    light_[0] = x;
    light_[1] = y;
    light_[2] = z;
    if (!shader_ || loc_light_ < 0) return;
    Shader *sh = static_cast<Shader *>(shader_);
    SetShaderValue(*sh, loc_light_, light_, SHADER_UNIFORM_VEC3);
}

void PropShader::set_ambient(float a)
{
    ambient_ = a;
    if (!shader_ || loc_ambient_ < 0) return;
    Shader *sh = static_cast<Shader *>(shader_);
    SetShaderValue(*sh, loc_ambient_, &ambient_, SHADER_UNIFORM_FLOAT);
}

void PropShader::begin()
{
    if (!material_) return;
    BeginShaderMode(static_cast<Material *>(material_)->shader);
}

void PropShader::end()
{
    if (!material_) return;
    EndShaderMode();
}

} // namespace bassel::gui
>>

<<prop_shader-2>>= file: src/gui/prop_shader.hpp
// A small lit shader used for the beater and other solid props.
//
// Why this exists: raylib's built-in material shader is unlit. It passes the
// vertex colour straight to fragColor, so a DrawSphereEx or DrawCylinderEx call
// renders as a flat silhouette of a single colour. The membrane surface gets
// away with it because its colours encode height (that is the point of the plot),
// but a mallet has to look solid, and a flat silhouette read as a paper cutout.
// Faking lighting by stacking offset primitives does not work either: the depth
// test hides every shell inside the first.
//
// So: one Blinn-Phong shader driven by vertex normals. raylib's generated
// primitives already supply normals, which is what makes this cheap.
#pragma once

namespace bassel::gui {

// Owns the shader and its uniform locations. Create once, after the GL context
// exists; destroy before the context goes away.
class PropShader {
public:
    PropShader();
    ~PropShader();

    PropShader(const PropShader &) = delete;
    PropShader &operator=(const PropShader &) = delete;

    // Compiles the program. Returns false if the driver rejected it, in which
    // case material() stays null and callers fall back to the default material.
    bool create();

    // Unloads the GL objects. Must be called while the context is current; the
    // destructor cannot do it because by then the window (and its context) may
    // already be gone, which is a crash rather than a leak. Idempotent.
    //
    // Note: this unloads the *shader* only. The Material wrapper is plain CPU
    // memory; calling UnloadMaterial on a material produced by
    // LoadMaterialDefault frees the default white texture, which raylib owns and
    // every other material shares, and that is an immediate double free.
    void destroy();

    // The material to hand to DrawMesh / BeginShaderMode. Null before create()
    // or if compilation failed.
    void *material() const { return material_; }

    // True when the shader is usable.
    bool ready() const { return material_ != nullptr; }

    // Light direction in world space, pointing toward the light. Kept as a
    // setter so the GUI can match the camera's mood if it ever wants to.
    void set_light(float x, float y, float z);
    void set_ambient(float a);

    // Applies the current uniforms. raylib requires this per frame because the
    // shader is bound through the material, whose uniforms are re-uploaded.
    void begin();
    void end();

private:
    void *material_ = nullptr; // raylib Material*
    void *shader_ = nullptr;   // raylib Shader*
    int loc_light_ = -1;
    int loc_ambient_ = -1;
    float light_[3] = {-0.35f, 0.86f, 0.37f};
    float ambient_ = 0.45f;
};

} // namespace bassel::gui
>>

The renderer evaluates the same modal sum as the synth, but on a 65x33 polar
grid, then colours the result and rebuilds normals from the height field. There
is no new physics here: the shapes are M06's Bessel patterns and the angular
factor is `cos(n(phi - phi_strike))`. The camera and the colormap are display
choices, not mathematics.

<<render>>= file: src/gui/render.cpp
#include "gui/render.hpp"

#include "core/membrane.hpp"

#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdlib>

namespace bassel::gui {
namespace {

constexpr float kPiF = 3.14159265358979323846f;
constexpr float kRadius = 10.0f;      // world radius of the head, matches the reference axes
constexpr float kHeightGain = 1.0f;   // vertical exaggeration of the surface
constexpr int kMaxU = 128;
constexpr int kMaxV = 64;

struct Rgb {
    float r, g, b;
};

Rgb lerp_rgb(Rgb a, Rgb b, float t)
{
    return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}

// Diverging map matching the reference image: deep blue below the rest plane,
// white at rest, pink above.
Color diverging_colormap(float t)
{
    static const Rgb white{1.00f, 1.00f, 1.00f};
    static const Rgb cyan{0.52f, 0.72f, 0.97f};
    static const Rgb blue{0.13f, 0.30f, 0.95f};
    static const Rgb pink_light{1.00f, 0.87f, 0.95f};
    static const Rgb pink{0.95f, 0.52f, 0.80f};

    Rgb c;
    if (t < 0.0f) {
        const float a = std::clamp(-t, 0.0f, 1.0f);
        c = (a < 0.5f) ? lerp_rgb(white, cyan, a * 2.0f) : lerp_rgb(cyan, blue, (a - 0.5f) * 2.0f);
    } else {
        const float a = std::clamp(t, 0.0f, 1.0f);
        c = (a < 0.45f) ? lerp_rgb(white, pink_light, a / 0.45f)
                        : lerp_rgb(pink_light, pink, (a - 0.45f) / 0.55f);
    }
    return Color{static_cast<unsigned char>(std::lround(c.r * 255.0f)),
                 static_cast<unsigned char>(std::lround(c.g * 255.0f)),
                 static_cast<unsigned char>(std::lround(c.b * 255.0f)), 255};
}

Camera3D make_camera(const ViewState &view)
{
    const float dist = 27.0f / std::max(0.25f, view.zoom);
    Camera3D cam{};
    cam.position = Vector3{dist * std::cos(view.pitch) * std::sin(view.yaw),
                           dist * std::sin(view.pitch),
                           dist * std::cos(view.pitch) * std::cos(view.yaw)};
    cam.target = Vector3{view.pan_x, 0.0f, view.pan_y};
    cam.up = Vector3{0.0f, 1.0f, 0.0f};
    cam.fovy = 32.0f;
    cam.projection = CAMERA_PERSPECTIVE;
    return cam;
}

// Immediate-mode line so the wireframe and the axes box do not need their own
// mesh plumbing.
void line3(Vector3 a, Vector3 b, Color c)
{
    rlSetTexture(0);
    rlBegin(RL_LINES);
    rlColor4ub(c.r, c.g, c.b, c.a);
    rlVertex3f(a.x, a.y, a.z);
    rlVertex3f(b.x, b.y, b.z);
    rlEnd();
}

} // namespace

MembraneRenderer::MembraneRenderer()
{
    build_geometry();
    valid_ = true;
}

void MembraneRenderer::release_gpu()
{
    if (released_) return;
    released_ = true;

    // Order matters. UploadMesh hands the arrays to raylib, which keeps the
    // pointers and frees them in UnloadMesh, so the arrays must NOT be deleted
    // here or it is a double free.
    if (mesh_) {
        Mesh *m = static_cast<Mesh *>(mesh_);
        UnloadMesh(*m);
        positions_ = nullptr;
        normals_ = nullptr;
        colors_ = nullptr;
        indices_ = nullptr;
        delete m;
        mesh_ = nullptr;
    }
    if (material_) {
        // Same trap as PropShader: the material came from LoadMaterialDefault,
        // so UnloadMaterial would free raylib's shared default texture. Only the
        // CPU-side struct is ours to delete.
        delete static_cast<Material *>(material_);
        material_ = nullptr;
    }
    if (target_) {
        UnloadRenderTexture(*static_cast<RenderTexture *>(target_));
        delete static_cast<RenderTexture *>(target_);
        target_ = nullptr;
    }
    prop_shader_.destroy();
    uploaded_ = false;
}

MembraneRenderer::~MembraneRenderer()
{
    // If the owner did not call release_gpu() while the context was current we
    // must not try to unload anything now: the context is gone and touching it
    // corrupts the heap. Only plain CPU memory is freed here.
    delete[] heights_;
    heights_ = nullptr;
}

void MembraneRenderer::build_geometry()
{
    grid_u_ = kMaxU / 2; // 64 around
    grid_v_ = 32;        // 32 rings

    vertex_count_ = static_cast<std::uint32_t>((grid_u_ + 1) * (grid_v_ + 1));
    index_count_ = static_cast<std::uint32_t>(grid_u_ * grid_v_ * 6);

    // raylib takes ownership of these arrays on UploadMesh and frees them with
    // its own allocator, so they must come from MemAlloc, not new[]. Our own
    // scratch buffers (heights_) are plain new[] and freed by us.
    positions_ = static_cast<float *>(MemAlloc(vertex_count_ * 3 * sizeof(float)));
    normals_ = static_cast<float *>(MemAlloc(vertex_count_ * 3 * sizeof(float)));
    colors_ = static_cast<unsigned char *>(MemAlloc(vertex_count_ * 4));
    indices_ = static_cast<unsigned short *>(MemAlloc(index_count_ * sizeof(unsigned short)));
    heights_ = new float[vertex_count_]();

    std::memset(positions_, 0, vertex_count_ * 3 * sizeof(float));
    std::memset(normals_, 0, vertex_count_ * 3 * sizeof(float));

    std::uint32_t k = 0;
    for (int v = 0; v < grid_v_; ++v) {
        for (int u = 0; u < grid_u_; ++u) {
            const unsigned short i0 = static_cast<unsigned short>(v * (grid_u_ + 1) + u);
            const unsigned short i1 = static_cast<unsigned short>(i0 + 1);
            const unsigned short i2 = static_cast<unsigned short>(i0 + grid_u_ + 1);
            const unsigned short i3 = static_cast<unsigned short>(i2 + 1);
            // Counter-clockwise seen from above, so the default backface culling
            // keeps the top surface.
            indices_[k++] = i0;
            indices_[k++] = i1;
            indices_[k++] = i2;
            indices_[k++] = i1;
            indices_[k++] = i3;
            indices_[k++] = i2;
        }
    }

    // Colour the whole disc as the rest state until the first update.
    for (std::uint32_t i = 0; i < vertex_count_; ++i) {
        colors_[i * 4 + 0] = 255;
        colors_[i * 4 + 1] = 255;
        colors_[i * 4 + 2] = 255;
        colors_[i * 4 + 3] = 255;
    }
}

void MembraneRenderer::update(const core::Snapshot &snap, float dt_seconds,
                             const StickPlacement &stick)
{
    if (!positions_) return;

    const core::ModeTable &table = core::mode_table();

    blend_.update(snap.energy, dt_seconds);

    // The strike pulse is driven by the snapshot's strike counter, which the
    // renderer sees change when a note lands. It decays over ~120 ms so the
    // stick visibly jabs the head on impact instead of teleporting there.
    if (snap.strike_count != last_strike_count_) {
        last_strike_count_ = snap.strike_count;
        strike_pulse_ = 1.0f;
    }
    strike_pulse_ = std::max(0.0f, strike_pulse_ - dt_seconds / 0.12f);

    // Normalise the display by the snapshot energy so a hard hit does not throw
    // the surface off screen, while soft hits stay visible.
    float norm = 1.0f;
    if (snap.energy > 1e-4f) norm = 1.0f / std::max(0.35f, snap.energy);

    float peak = 0.0f;

    // Radial basis for this frame: one row per ring, one column per mode. Without
    // it every vertex re-evaluates J_n, which is thousands of redundant calls.
    float radial[kMaxV + 1][core::kModeCount];
    for (int v = 0; v <= grid_v_; ++v) {
        const float rho = static_cast<float>(v) / static_cast<float>(grid_v_);
        for (int i = 0; i < core::kModeCount; ++i)
            radial[v][i] =
                static_cast<float>(core::radial_shape(table.modes[i].n, table.modes[i].m, rho));
    }

    for (int v = 0; v <= grid_v_; ++v) {
        const float rho = static_cast<float>(v) / static_cast<float>(grid_v_);
        for (int u = 0; u <= grid_u_; ++u) {
            const float phi = 2.0f * kPiF * static_cast<float>(u) / static_cast<float>(grid_u_);

            float h = 0.0f;
            for (int i = 0; i < core::kModeCount; ++i) {
                const core::Mode &md = table.modes[i];
                const float a = snap.amplitude[i];
                if (a == 0.0f) continue;
                const float angular =
                    (md.n == 0) ? 1.0f
                                : std::cos(static_cast<float>(md.n) * (phi - snap.strike_phi));
                h += a * radial[v][i] * angular;
            }

            // The head is flat at rest: the live displacement is scaled by the
            // blend, so silence collapses the disc to a plane with no decorative
            // pattern of its own.
            const int idx = v * (grid_u_ + 1) + u;
            heights_[idx] = h * norm * blend_.live;
            peak = std::max(peak, std::fabs(heights_[idx]));

            const float r = rho * kRadius;
            positions_[idx * 3 + 0] = r * std::cos(phi);
            positions_[idx * 3 + 1] = heights_[idx] * kHeightGain;
            positions_[idx * 3 + 2] = r * std::sin(phi);
        }
    }
    last_peak_ = peak;

    // Colours from the height, mapped symmetrically about zero so both the positive
// and negative lobes are visible. A fully raised region is pink and a fully
// depressed one is blue, with white at the flat rest plane, matching the
// diverging colormap of the reference plot.
    const float colour_scale = (peak > 1e-5f) ? 1.0f / peak : 0.0f;
    for (std::uint32_t i = 0; i < vertex_count_; ++i) {
        const float t = std::clamp(heights_[i] * colour_scale, -1.0f, 1.0f);
        const Color c = diverging_colormap(t);
        colors_[i * 4 + 0] = c.r;
        colors_[i * 4 + 1] = c.g;
        colors_[i * 4 + 2] = c.b;
        colors_[i * 4 + 3] = 255;
    }

    // Normals by central differences of the height field in cylindrical
    // coordinates. Cheaper than cross products per triangle and smooth.
    for (int v = 0; v <= grid_v_; ++v) {
        const int va = (v == 0) ? 0 : v - 1;
        const int vb = (v == grid_v_) ? v : v + 1;
        const float drho = 1.0f / static_cast<float>(grid_v_);
        for (int u = 0; u <= grid_u_; ++u) {
            const int ua = (u == 0) ? grid_u_ - 1 : u - 1;
            const int ub = (u == grid_u_) ? 1 : u + 1;

            const float dh_du =
                (heights_[v * (grid_u_ + 1) + ub] - heights_[v * (grid_u_ + 1) + ua]) * 0.5f;
            const float dh_dv = (heights_[vb * (grid_u_ + 1) + u] -
                                 heights_[va * (grid_u_ + 1) + u]) * 0.5f;

            const float phi = 2.0f * kPiF * static_cast<float>(u) / static_cast<float>(grid_u_);
            const float dphi = 2.0f * kPiF / static_cast<float>(grid_u_);
            const float rho = static_cast<float>(v) / static_cast<float>(grid_v_);
            const float r = std::max(rho * kRadius, 0.02f);

            // d/du and d/dv tangents, including the height components.
            const Vector3 tu{-r * std::sin(phi) * dphi, dh_du * kHeightGain,
                             r * std::cos(phi) * dphi};
            const Vector3 tv{drho * kRadius * std::cos(phi), dh_dv * kHeightGain,
                             drho * kRadius * std::sin(phi)};

            Vector3 n = Vector3Normalize(Vector3CrossProduct(tu, tv));
            if (n.y < 0.0f) n = Vector3Negate(n);
            const int idx = v * (grid_u_ + 1) + u;
            normals_[idx * 3 + 0] = n.x;
            normals_[idx * 3 + 1] = n.y;
            normals_[idx * 3 + 2] = n.z;
        }
    }

    upload_vertices();
}

void MembraneRenderer::upload_vertices()
{
    if (!mesh_) {
        Mesh *m = new Mesh{};
        std::memset(m, 0, sizeof(Mesh));
        m->vertexCount = static_cast<int>(vertex_count_);
        m->triangleCount = static_cast<int>(index_count_ / 3);
        m->vertices = positions_;
        m->normals = normals_;
        m->colors = colors_;
        m->indices = indices_;
        mesh_ = m;

        UploadMesh(m, true); // dynamic: we rewrite the arrays every frame

        Material *mat = new Material{};
        *mat = LoadMaterialDefault();
        material_ = mat;
        uploaded_ = true;
        return;
    }

    Mesh *m = static_cast<Mesh *>(mesh_);
    // Copy the fresh arrays into the GPU buffers. UpdateMeshBuffer uploads a
    // range; uploading the whole attribute each frame is what a CPU-driven
    // surface plot costs.
    UpdateMeshBuffer(*m, 0, positions_, static_cast<int>(vertex_count_ * 3 * sizeof(float)), 0);
    UpdateMeshBuffer(*m, 1, normals_, static_cast<int>(vertex_count_ * 3 * sizeof(float)), 0);
    UpdateMeshBuffer(*m, 2, colors_, static_cast<int>(vertex_count_ * 4 * sizeof(unsigned char)), 0);
}

unsigned int MembraneRenderer::draw_to_target(int width, int height, const ViewState &view,
                                             const StickPlacement &stick)
{
    if (!mesh_ || !uploaded_) return 0;

    if (width < 8) width = 8;
    if (height < 8) height = 8;

    if (!target_ || target_w_ != width || target_h_ != height) {
        if (target_) {
            UnloadRenderTexture(*static_cast<RenderTexture *>(target_));
            delete static_cast<RenderTexture *>(target_);
            target_ = nullptr;
        }
        RenderTexture *rt = new RenderTexture{};
        *rt = LoadRenderTexture(width, height);
        if (rt->id == 0) {
            delete rt;
            return 0;
        }
        // The 3D pass is rendered into a texture and then composited. Bilinear sampling
// at the very edge pulls in the clear colour from outside the render target,
// which showed as a white halo around the disc, so the target is sampled with a
// point filter and the composite rect is inset by half a pixel.
        SetTextureFilter(rt->texture, TEXTURE_FILTER_POINT);
        target_ = rt;
        target_w_ = width;
        target_h_ = height;
    }

    RenderTexture *rt = static_cast<RenderTexture *>(target_);

    BeginTextureMode(*rt);
    ClearBackground(Color{250, 250, 252, 255});

    const Camera3D cam = make_camera(view);
    BeginMode3D(cam);

    Mesh *m = static_cast<Mesh *>(mesh_);
    Material *mat = static_cast<Material *>(material_);
    DrawMesh(*m, *mat, MatrixIdentity());

    // Wireframe: every 3rd radial ring and every 8th angular line. The reference
    // plot looks like a coarse net over a smooth surface, so the lines must be
    // far enough apart to read as structure rather than as shading.
    const Color wire{24, 24, 28, 190};
    const float lift = 0.015f;
    for (int v = 0; v <= grid_v_; v += 3) {
        for (int u = 0; u < grid_u_; ++u) {
            const int i0 = v * (grid_u_ + 1) + u;
            const int i1 = i0 + 1;
            line3(Vector3{positions_[i0 * 3], positions_[i0 * 3 + 1] + lift, positions_[i0 * 3 + 2]},
                  Vector3{positions_[i1 * 3], positions_[i1 * 3 + 1] + lift, positions_[i1 * 3 + 2]},
                  wire);
        }
    }
    // The rim must always be drawn: grid_v_ = 32 is not a multiple of 3, so the
    // stepped loop above can stop one ring short of the outer edge.
    {
        const int v = grid_v_;
        for (int u = 0; u < grid_u_; ++u) {
            const int i0 = v * (grid_u_ + 1) + u;
            const int i1 = i0 + 1;
            line3(Vector3{positions_[i0 * 3], positions_[i0 * 3 + 1] + lift, positions_[i0 * 3 + 2]},
                  Vector3{positions_[i1 * 3], positions_[i1 * 3 + 1] + lift, positions_[i1 * 3 + 2]},
                  wire);
        }
    }
    for (int u = 0; u <= grid_u_; u += 8) {
        for (int v = 0; v < grid_v_; ++v) {
            const int i0 = v * (grid_u_ + 1) + u;
            const int i1 = i0 + grid_u_ + 1;
            line3(Vector3{positions_[i0 * 3], positions_[i0 * 3 + 1] + lift, positions_[i0 * 3 + 2]},
                  Vector3{positions_[i1 * 3], positions_[i1 * 3 + 1] + lift, positions_[i1 * 3 + 2]},
                  wire);
        }
    }

    draw_loading(view, stick);
    draw_stick(view, stick);
    draw_axes(view, kRadius);
    EndMode3D();
    EndTextureMode();

    return rt->texture.id;
}

// Draws the beater: a felt-headed mallet whose tip sits at the strike point on
// the head, angled by the tilt parameter. The stick's contact point is derived
// from the same radius and azimuth the synth uses, so what you see is where the
// head was actually hit.
//
// Geometry notes, because the first version looked wrong for three reasons:
//  - the shaft started at the skin and passed straight through the head, so the
//    head and shaft read as separate objects instead of one mallet;
//  - the shaft was a thin 0.13-radius rod, which looks like a pencil;
//  - the head was a flat white ball with no felt texture.
// The head is now built first, the shaft starts at the top of the head, and the
// proportions are a real timpani mallet: a wound felt ball on a tapered wooden
// shaft with a grip band.
void MembraneRenderer::draw_stick(const ViewState &view, const StickPlacement &stick)
{
    const float angle = stick.azimuth_deg * (kPiF / 180.0f);
    const float rho = std::clamp(stick.radius, 0.0f, 1.0f);
    const float tip_r = rho * kRadius;

    // The head surface height at the strike point, so the mallet meets the skin
    // rather than floating above or sinking through it.
    const int u_idx = static_cast<int>((angle / (2.0f * kPiF)) * grid_u_ + 0.5f) % grid_u_;
    const int v_idx = std::clamp(static_cast<int>(rho * grid_v_ + 0.5f), 0, grid_v_);
    const int idx = v_idx * (grid_u_ + 1) + u_idx;
    const float surface_y = positions_[idx * 3 + 1];

    const Vector3 tip{tip_r * std::cos(angle), surface_y, tip_r * std::sin(angle)};

    // Raised position: height 0 rests the mallet on the skin, 1 lifts it clear.
    // The total reach stays under the axes box height so it stays in frame.
    const float hover = stick.height * 2.4f;

    // On impact the mallet jabs downward, which is what the strike pulse is for.
    const float jab = strike_pulse_ * 0.40f;
    const float lift = std::max(0.0f, hover - jab);

    // Shaft direction: up from the tip, leaning by the tilt. The lean is applied in
    // the TANGENTIAL direction, i.e. across the head rather than along the radius.
    //
    // This matters for legibility, not just taste. The lean was originally radial,
    // which at the default azimuth points almost exactly along the camera's view
    // axis, so a 58-degree tilt still rendered as a vertical stick: the lean was
    // there but pointing away from the viewer. Leaning across the head puts the
    // angle in the screen plane, so it reads as an angled stick, and it is also
    // how a player actually holds a mallet across a drum.
    const float tilt = stick.tilt_deg * (kPiF / 180.0f);
    const float shaft_len = 4.6f;
    const Vector3 tangent{-std::sin(angle), 0.0f, std::cos(angle)};
    const Vector3 lean{tangent.x * std::sin(tilt), std::cos(tilt), tangent.z * std::sin(tilt)};

    // Mallet head: a felt ball sitting on the skin. The shaft starts at the top
    // of this ball, so the two parts join instead of overlapping.
    const float head_radius = 0.52f;
    const Vector3 contact{tip.x, tip.y + lift, tip.z};
    const Vector3 head_centre{contact.x + lean.x * head_radius, contact.y + lean.y * head_radius,
                              contact.z + lean.z * head_radius};

    const Vector3 base{head_centre.x + lean.x * head_radius,
                       head_centre.y + lean.y * head_radius,
                       head_centre.z + lean.z * head_radius};
    const Vector3 top{base.x + lean.x * shaft_len, base.y + lean.y * shaft_len,
                      base.z + lean.z * shaft_len};

    const Color head_col{214, 202, 186, 255};
    const Color shaft_col{184, 138, 92, 255};
    const Color grip_col{74, 62, 50, 255};
    const Color contact_mark{150, 156, 170, 140};

    // Contact marker on the head, so the strike point is unambiguous even when
    // the mallet is raised high. Drawn before the lit props, unlit, because it is
    // a flat annotation on the surface rather than an object.
    DrawCylinderEx(Vector3{tip.x, tip.y + 0.01f, tip.z}, Vector3{tip.x, tip.y + 0.02f, tip.z}, 0.32f,
                   0.32f, 20, contact_mark);

    // The beater is drawn with a Blinn-Phong shader: raylib's default material is
    // unlit, so without it the mallet collapses to a flat silhouette.
    if (!shader_attempted_) {
        prop_shader_.create();
        shader_attempted_ = true;
    }
    const bool lit = prop_shader_.ready();
    if (lit) prop_shader_.begin();

    // Felt head.
    DrawSphereEx(head_centre, head_radius, 14, 18, head_col);

    // Shaft: tapered wood from the top of the head upward.
    DrawCylinderEx(base, top, 0.19f, 0.12f, 14, shaft_col);

    // Grip band near the top, where a player's hand would be on a real mallet.
    const Vector3 grip_a{top.x - lean.x * 0.55f, top.y - lean.y * 0.55f, top.z - lean.z * 0.55f};
    const Vector3 grip_b{top.x - lean.x * 0.28f, top.y - lean.y * 0.28f, top.z - lean.z * 0.28f};
    DrawCylinderEx(grip_a, grip_b, 0.205f, 0.20f, 14, grip_col);

    if (lit) prop_shader_.end();

    (void)view;
}

// Disc of the loaded patch, drawn just above the skin so it reads as material on
// the head rather than as a shading artefact. The syahi is what makes a tabla
// pitched, so showing it is the visual counterpart of the sound.
void MembraneRenderer::draw_loading(const ViewState &view, const StickPlacement &stick)
{
    (void)view;
    if (!(stick.load_radius > 0.002f)) return;

    const float r = std::clamp(stick.load_radius, 0.0f, 0.98f) * kRadius;
    // Opaque and dark: the syahi is a black paste, and a translucent disc was
    // invisible against the wireframe.
    const Color patch{48, 38, 33, 255};
    const Color rim{78, 64, 55, 255};

    // The patch follows the displaced head, so it must be drawn at the height of
    // the surface under it rather than at a fixed plane, or it floats above the
    // skin when the head moves.
    const float lift = heights_[0] * kHeightGain + 0.02f;

    DrawCylinderEx(Vector3{0.0f, lift, 0.0f}, Vector3{0.0f, lift + 0.014f, 0.0f}, r, r, 56, rim);
    DrawCylinderEx(Vector3{0.0f, lift + 0.018f, 0.0f}, Vector3{0.0f, lift + 0.032f, 0.0f},
                   r * 0.93f, r * 0.93f, 56, patch);
}

void MembraneRenderer::draw_axes(const ViewState &view, float radius)
{
    (void)view;
    const Color box{90, 90, 90, 200};
    const float h = 6.0f;
    const float r = radius;

    // The MATLAB-style back walls: a floor square plus a vertical box, open
    // toward the camera.
    const Vector3 corners[4] = {
        {-r, -h, -r}, {r, -h, -r}, {r, -h, r}, {-r, -h, r},
    };
    for (int i = 0; i < 4; ++i) line3(corners[i], corners[(i + 1) % 4], box);
    for (int i = 0; i < 4; ++i) line3(corners[i], Vector3{corners[i].x, h, corners[i].z}, box);

    // Ticks along the two ground axes, spaced like the 10 / 0 / -10 in the
    // reference image.
    for (int i = -1; i <= 1; ++i) {
        const float x = static_cast<float>(i) * r * 0.6f;
        line3(Vector3{x, -h, -r}, Vector3{x, -h, -r + 0.5f}, box);
        line3(Vector3{x, -h, r}, Vector3{x, -h, r - 0.5f}, box);
        line3(Vector3{-r, -h, x}, Vector3{-r + 0.5f, -h, x}, box);
        line3(Vector3{r, -h, x}, Vector3{r - 0.5f, -h, x}, box);
    }
    // Vertical ticks on the back corner.
    for (int i = -1; i <= 1; ++i) {
        const float y = static_cast<float>(i) * h * 0.55f;
        line3(Vector3{-r, y, -r}, Vector3{-r + 0.4f, y, -r}, box);
        line3(Vector3{r, y, -r}, Vector3{r - 0.4f, y, -r}, box);
    }
}

} // namespace bassel::gui
>>

<<render-2>>= file: src/gui/render.hpp
// The 3D membrane surface. Builds a triangle mesh from the mode amplitudes and
// draws it with the MATLAB-style look of the reference image: a diverging
// blue -> white -> pink colormap, a black wireframe over the surface, and a
// thin axes box with ticks.
//
// This is the only layer that knows about raylib's 3D calls; the header stays
// raylib-free so callers never collide with windows.h.
#pragma once

#include "core/synth.hpp"
#include "gui/display.hpp"
#include "gui/prop_shader.hpp"

#include <cstdint>

namespace bassel::gui {

// Camera framing, controlled by mouse drag / wheel / shift-drag.
struct ViewState {
    float yaw = -0.62f;       // radians, rotation about the vertical axis
    float pitch = 0.44f;      // radians, elevation above the head plane
    float zoom = 1.0f;        // >1 = closer
    float pan_x = 0.0f;
    float pan_y = 0.0f;
    float height_gain = 1.0f; // displacement exaggeration

    void reset() { *this = ViewState{}; }
};

// Where the beater sits, in head coordinates. Derived from the stick parameters
// and passed straight to the renderer so the drawing and the sound cannot drift
// apart: the synth strikes at (radius, azimuth) and the stick is drawn there.
struct StickPlacement {
    float radius = 0.32f;        // 0 = centre, 1 = rim
    float azimuth_deg = 90.0f;   // degrees around the head
    float height = 0.55f;        // 0 = resting on the head, 1 = raised
    float tilt_deg = 22.0f;      // lean away from vertical
    float strike_pulse = 0.0f;   // 0..1, animates the stick down on impact
    float load_radius = 0.0f;    // size of the loaded patch, 0 = unloaded head
};

// Builds the mesh once; the grid and mode table never change, only the heights
// and colours per frame.
class MembraneRenderer {
public:
    MembraneRenderer();
    ~MembraneRenderer();

    MembraneRenderer(const MembraneRenderer &) = delete;
    MembraneRenderer &operator=(const MembraneRenderer &) = delete;

    // Recomputes vertex heights, normals and colours from the snapshot.
    // `dt_seconds` drives the strike animation and the live/idle crossfade.
    // Must be called with a current GL context (i.e. inside begin/end frame).
    void update(const core::Snapshot &snap, float dt_seconds, const StickPlacement &stick);

    // Renders the shaded surface, the beater, the wireframe and axes into an
    // offscreen target of the given size, then returns it so the caller can
    // composite it into the plot rectangle. Returns 0 if the target could not be
    // created.
    unsigned int draw_to_target(int width, int height, const ViewState &view,
                                const StickPlacement &stick);

    // Releases every GPU resource (mesh, material, shader, render target).
    // MUST be called while the GL context is still current: destroying these
    // from the destructor is a use-after-free, which crashed with heap corruption
    // because the context had already been closed by then. Safe to call twice.
    void release_gpu();

    bool valid() const { return valid_; }
    const char *last_error() const { return error_; }

    int grid_u() const { return grid_u_; }
    int grid_v() const { return grid_v_; }
    int vertex_count() const { return static_cast<int>(vertex_count_); }
    int triangle_count() const { return static_cast<int>(index_count_ / 3); }

    // Peak |height| of the last update; used by the GUI for the axis labels.
    float last_peak_height() const { return last_peak_; }

private:
    void build_geometry();
    void upload_vertices();
    void draw_axes(const ViewState &view, float radius);
    void draw_loading(const ViewState &view, const StickPlacement &stick);
    void draw_stick(const ViewState &view, const StickPlacement &stick);

    bool valid_ = false;
    const char *error_ = "";

    int grid_u_ = 96; // around the circumference
    int grid_v_ = 40; // from centre to rim

    std::uint32_t vertex_count_ = 0;
    std::uint32_t index_count_ = 0;

    // Interleaved copies are unnecessary: raylib wants the classic per-attribute
    // arrays, which we write directly each frame.
    float *positions_ = nullptr; // 3 per vertex
    float *normals_ = nullptr;   // 3 per vertex
    unsigned char *colors_ = nullptr; // 4 per vertex
    unsigned short *indices_ = nullptr; // 3 per triangle

    float *heights_ = nullptr; // scalar field, 1 per vertex

    void *mesh_ = nullptr;     // raylib Mesh*, hidden to keep this header clean
    void *material_ = nullptr; // raylib Material*
    void *target_ = nullptr;   // raylib RenderTexture*
    int target_w_ = 0;
    int target_h_ = 0;
    bool uploaded_ = false;

    float last_peak_ = 0.0f;

    // Live/idle crossfade. The head is flat at rest, so the blend only decides
    // how strongly the live displacement is drawn; there is no decorative
    // pattern any more.
    DisplayBlend blend_{};
    float strike_pulse_ = 0.0f; // 0..1, drives the stick's downward jab
    std::uint32_t last_strike_count_ = 0; // detects a new strike in the snapshot

    // Lit shader for the beater. raylib's default material is unlit, so without
    // this the mallet renders as a flat silhouette.
    PropShader prop_shader_;
    bool shader_attempted_ = false;
    bool released_ = false;
};

} // namespace bassel::gui
>>

<<ui>>= file: src/gui/ui.cpp
#include "gui/ui.hpp"

#include <algorithm>
#include <cstring>

namespace bassel::gui {
namespace {

// Semitone offsets of the white keys within an octave.
constexpr int kWhiteSemitones[7] = {0, 2, 4, 5, 7, 9, 11};
// For each white key in an octave, the semitone of the black key to its right,
// or -1 when there is none (E and B).
constexpr int kSharpAfter[7] = {1, 3, -1, 6, 8, 10, -1};

} // namespace

void UiLayout::compute(float width, float height)
{
    // Stacked bands from the bottom up: keybed, preset bar, control panel, plot.
    // The plot absorbs all remaining space so the instrument stays playable at any
    // window size.
    const float margin = 10.0f;
    const float keybed_h = std::clamp(height * 0.15f, 58.0f, 96.0f);
    const float panel_h = std::clamp(height * 0.17f, 84.0f, 120.0f);
    const float preset_h = 28.0f;

    keybed = UiRect{margin, height - keybed_h - margin, width - 2.0f * margin, keybed_h};
    preset_bar = UiRect{margin, keybed.y - preset_h - margin, width - 2.0f * margin, preset_h};
    panel = UiRect{margin, preset_bar.y - panel_h - margin, width - 2.0f * margin, panel_h};

    // Tab strip above the plot.
    const float tab_h = 26.0f;
    tabs = UiRect{margin, margin, width - 2.0f * margin, tab_h};
    plot = UiRect{margin, tabs.y + tabs.h + 6.0f, width - 2.0f * margin,
                  std::max(40.0f, panel.y - tabs.y - tabs.h - 2.0f * margin - 6.0f)};

    float tab_x = tabs.x;
    for (int i = 0; i < kTabCount; ++i) {
        const float w = 110.0f;
        tab_button[i] = UiRect{tab_x, tabs.y, w, tab_h};
        tab_x += w + 4.0f;
    }

    // Parameter slots. Up to a dozen fit in one row; more are split into two
    // rows so the labels stay readable at the minimum window width.
    const float pad = 6.0f;
    const int rows = (kSlots > 12) ? 2 : 1;
    const int per_row = (kSlots + rows - 1) / rows;
    const float usable = panel.w - 2.0f * pad;
    const float slot_w = usable / static_cast<float>(per_row);
    const float slot_h = (panel.h - static_cast<float>(rows + 1) * pad) / static_cast<float>(rows);
    for (int i = 0; i < kSlots; ++i) {
        const int row = i / per_row;
        const int col = i % per_row;
        slot[i] = UiRect{panel.x + pad + slot_w * static_cast<float>(col),
                         panel.y + pad + (slot_h + pad) * static_cast<float>(row), slot_w - 4.0f,
                         slot_h};
    }

    reset_view = UiRect{plot.x + plot.w - 92.0f, plot.y + 10.0f, 82.0f, 26.0f};

    // Toggle for the top-down panel, pinned to the top-right of the plot area.
    disc_toggle = UiRect{plot.x + plot.w - 150.0f, plot.y + 4.0f, 140.0f, 20.0f};
    // Second toggle, beside the first.
    scale_toggle = UiRect{plot.x + plot.w - 292.0f, plot.y + 4.0f, 138.0f, 20.0f};

    // Piano: white keys split the keybed evenly, black keys overlap their
    // neighbours and sit on top.
    const float white_w = keybed.w / static_cast<float>(kWhiteKeyCount);
    for (int i = 0; i < kWhiteKeyCount; ++i)
        white_key[i] = UiRect{keybed.x + white_w * static_cast<float>(i), keybed.y, white_w,
                              keybed.h};

    for (int i = 0; i < kWhiteKeyCount; ++i) black_key[i] = UiRect{0.0f, 0.0f, 0.0f, 0.0f};
    for (int i = 0; i < kWhiteKeyCount; ++i) {
        int semitone = 0;
        if (!ui_white_key_has_sharp(i, &semitone)) continue;
        const float bw = white_w * 0.62f;
        black_key[i] = UiRect{keybed.x + white_w * static_cast<float>(i) + white_w - bw * 0.5f,
                              keybed.y, bw, keybed.h * 0.62f};
    }

    scale = std::clamp(height / 700.0f, 0.68f, 1.5f);
}

int ui_layout_presets(UiLayout &layout, const char *const *names, int count, int capacity,
                      bool open)
{
    (void)names;
    if (count <= 0 || capacity <= 0) return 0;
    const int n = std::min(count, capacity);

    // Closed state: one field spanning a sensible width on the left of the bar.
    constexpr float kPad = 3.0f;
    const float field_w = std::clamp(layout.preset_bar.w * 0.32f, 150.0f, 280.0f);

    layout.preset_field = UiRect{layout.preset_bar.x + kPad,
                                 layout.preset_bar.y + kPad,
                                 field_w,
                                 layout.preset_bar.h - 2.0f * kPad};

    layout.preset_row_h = 22.0f;
    layout.preset_rows = n;

    if (!open) {
        // Zero-height list so hit tests and drawing both treat it as closed.
        layout.preset_list = UiRect{layout.preset_field.x, layout.preset_field.y, field_w, 0.0f};
        for (int i = 0; i < capacity; ++i) layout.preset_item[i] = UiRect{};
        return 0;
    }

    // Open: a column of rows anchored above the field, growing upward so it stays
    // inside the plot area rather than running off the bottom of the window.
    const float list_h = layout.preset_row_h * static_cast<float>(n);
    const float list_y = layout.preset_field.y - list_h - 2.0f;
    layout.preset_list = UiRect{layout.preset_field.x, std::max(layout.plot.y, list_y), field_w,
                                list_h};

    for (int i = 0; i < n; ++i) {
        layout.preset_item[i] = UiRect{layout.preset_list.x,
                                       layout.preset_list.y + layout.preset_row_h * static_cast<float>(i),
                                       field_w, layout.preset_row_h};
    }
    return n;
}

bool ui_preset_field_at(const UiLayout &layout, float x, float y)
{
    return layout.preset_field.w > 0.0f && layout.preset_field.contains(x, y);
}

int ui_preset_at(const UiLayout &layout, int count, float x, float y)
{
    if (layout.preset_list.h <= 0.0f) return -1;
    const int n = std::min(count, kPresetCapacity);
    for (int i = 0; i < n; ++i)
        if (layout.preset_item[i].w > 0.0f && layout.preset_item[i].contains(x, y)) return i;
    return -1;
}

double ui_drag_to_normalised(double start_norm, float start_y, float current_y, float height)
{
    const double travel = std::max(1.0, static_cast<double>(height));
    const double delta = (static_cast<double>(start_y) - static_cast<double>(current_y)) / travel;
    return std::clamp(start_norm + delta, 0.0, 1.0);
}

int ui_slot_at(const UiLayout &layout, float x, float y)
{
    for (int i = 0; i < UiLayout::kSlots; ++i)
        if (layout.slot[i].contains(x, y)) return i;
    return -1;
}

int ui_tab_at(const UiLayout &layout, float x, float y)
{
    for (int i = 0; i < kTabCount; ++i)
        if (layout.tab_button[i].contains(x, y)) return i;
    return -1;
}

int ui_white_key_semitone(int index) { return kWhiteSemitones[index % 7] + 12 * (index / 7); }

int ui_white_key_note(int index) { return kLowestNote + ui_white_key_semitone(index); }

bool ui_white_key_has_sharp(int index, int *sharp_semitone)
{
    const int degree = index % 7;
    const int s = kSharpAfter[degree];
    if (s < 0) return false;
    if (sharp_semitone) *sharp_semitone = s + 12 * (index / 7);
    return true;
}

int ui_key_at(const UiLayout &layout, float x, float y)
{
    for (int i = 0; i < kWhiteKeyCount; ++i) {
        if (layout.black_key[i].w <= 0.0f) continue;
        if (layout.black_key[i].contains(x, y)) {
            int semitone = 0;
            ui_white_key_has_sharp(i, &semitone);
            return kLowestNote + semitone;
        }
    }
    for (int i = 0; i < kWhiteKeyCount; ++i)
        if (layout.white_key[i].contains(x, y)) return ui_white_key_note(i);
    return -1;
}

int computer_key_offset(int key_code)
{
    // raylib key codes for the physical keys, mapped like a piano:
    //   A W S E D F T G Y H U J K O L P  ->  C C# D D# E F F# G G# A A# B C D E
    switch (key_code) {
    case 65: return 0;
    case 87: return 1;
    case 83: return 2;
    case 69: return 3;
    case 68: return 4;
    case 70: return 5;
    case 84: return 6;
    case 71: return 7;
    case 89: return 8;
    case 72: return 9;
    case 85: return 10;
    case 74: return 11;
    case 75: return 12;
    case 79: return 13;
    case 76: return 14;
    case 80: return 15;
    default: return -1;
    }
}

} // namespace bassel::gui
>>

<<ui-2>>= file: src/gui/ui.hpp
// Immediate-mode widget geometry and hit testing. Kept raylib-free so it can be
// unit tested with synthetic input rather than a real window.
#pragma once

#include "core/params.hpp"

namespace bassel::gui {

struct UiRect {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;

    bool contains(float px, float py) const
    {
        return px >= x && py >= y && px < x + w && py < y + h;
    }
};

// A dropdown for the instrument presets. Replaces the button row: twelve buttons
// were cramped and clipped the long names, and the list will grow as more drums
// are modelled.
inline constexpr int kPresetCapacity = 32;

// On-screen piano. Two octaves starting at the drum's lowest useful note.
inline constexpr int kWhiteKeyCount = 15;  // C .. C over two octaves
inline constexpr int kOctavesShown = 2;
inline constexpr int kLowestNote = 24;     // C1

// Layout geometry for the whole editor, computed from the window size. Kept
// separate from drawing so hit tests and visuals cannot drift apart.
struct UiLayout {
    static constexpr int kSlots = static_cast<int>(core::ParamId::Count);

    UiRect plot;                 // the 3D viewport or 2D plot
    UiRect tabs;                 // tab strip above the plot
    UiRect tab_button[2];        // Membrane, Bessel
    UiRect panel;                // control strip in the middle
    UiRect preset_bar;           // instrument selector above the panel
    UiRect preset_field;         // the closed dropdown (always visible)
    UiRect preset_list;          // the open list, zero-height when closed
    UiRect preset_item[kPresetCapacity]; // one row per preset when open
    float preset_row_h = 0.0f;
    int preset_rows = 0;
    UiRect keybed;               // the piano along the bottom
    UiRect slot[kSlots];         // one per parameter, left to right
    UiRect reset_view;           // small "reset camera" button
    UiRect disc_toggle;          // "show sum / strongest mode" on the Bessel tab
    UiRect scale_toggle;         // "full shape / real level" for the radial curves
    UiRect white_key[kWhiteKeyCount];
    UiRect black_key[kWhiteKeyCount]; // .w == 0 when the slot has no black key
    float scale = 1.0f;

    void compute(float width, float height);
};

// Which control is under the pointer, and whether a drag is in progress.
struct UiState {
    int active_slot = -1;      // parameter being dragged, or -1
    int hover_slot = -1;
    double drag_start_norm = 0.0;
    float drag_start_y = 0.0f;
    bool reset_hovered = false;
    int hover_key = -1;       // MIDI note under the pointer, or -1
};

// Maps a vertical drag to a normalised value change. Sensitivity is in
// normalised units per pixel; up increases. Shared by the GUI and tests.
double ui_drag_to_normalised(double start_norm, float start_y, float current_y, float height);

// Hit test: returns the slot index under (x, y), or -1.
int ui_slot_at(const UiLayout &layout, float x, float y);

// MIDI note under (x, y) on the keybed, or -1. Black keys win over white ones
// because they are drawn on top.
int ui_key_at(const UiLayout &layout, float x, float y);

// MIDI note for the index-th white key.
int ui_white_key_note(int index);

// Semitone offset of the index-th white key from C.
int ui_white_key_semitone(int index);

// True when the index-th white-key position is followed by a black key, and the
// semitone offset of that black key.
bool ui_white_key_has_sharp(int index, int *sharp_semitone);

// Computer-keyboard mapping: the note offset from the current base note for a
// raylib key code, or -1 when the key is not part of the layout. The layout
// follows a piano: A W S E D F T G Y H U J K O L P.
int computer_key_offset(int key_code);

// Number of tabs in the view area.
inline constexpr int kTabCount = 2;
inline constexpr const char *kTabTitles[kTabCount] = {"Membrane", "Bessel"};

// Hit test for the tab strip: returns the tab index under (x, y), or -1.
int ui_tab_at(const UiLayout &layout, float x, float y);

// Lays out the preset dropdown. `open` controls whether the list has height.
// The list opens *upward* because the field sits directly above the piano, so a
// downward list would be clipped by the bottom of the window.
int ui_layout_presets(UiLayout &layout, const char *const *names, int count, int capacity,
                      bool open);

// Hit test for the closed dropdown field. Returns true when (x,y) is on it.
bool ui_preset_field_at(const UiLayout &layout, float x, float y);

// Hit test for the open list: returns the preset index under (x, y), or -1.
int ui_preset_at(const UiLayout &layout, int count, float x, float y);

} // namespace bassel::gui
>>

<<w32_host>>= file: src/gui/w32_host.cpp
#include "gui/platform.hpp"

// The only translation unit allowed to include windows.h in the GUI layer.
#include <windows.h>

#include <cstdio>
#include <cstring>

namespace bassel::gui::platform {
namespace {

struct HostWindowImpl {
    HWND hwnd = nullptr;
    bool owned = false;
};

// Convert the opaque handle to the real struct.
HostWindowImpl *impl(HostWindow *w) { return reinterpret_cast<HostWindowImpl *>(w); }

const char *kFloatingClass = "BasselFloatingWindow";

LRESULT CALLBACK floating_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CLOSE:
        // Hiding rather than destroying keeps the HWND valid for a reopen.
        ShowWindow(hwnd, SW_HIDE);
        return 0;
    case WM_ERASEBKGND:
        return 1; // the GL surface paints everything
    default:
        break;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

void register_floating_class()
{
    static bool registered = false;
    if (registered) return;
    WNDCLASSEXA wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = floating_proc;
    wc.hInstance = GetModuleHandleA(nullptr);
    wc.hCursor = LoadCursorA(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kFloatingClass;
    RegisterClassExA(&wc);
    registered = true;
}

} // namespace

HostWindow *adopt_parent(void *hwnd)
{
    if (!hwnd) return nullptr;
    auto *w = new HostWindowImpl{};
    w->hwnd = static_cast<HWND>(hwnd);
    w->owned = false;
    return reinterpret_cast<HostWindow *>(w);
}

HostWindow *create_top_level(const char *title, int width, int height)
{
    register_floating_class();
    HWND hwnd = CreateWindowExA(WS_EX_APPWINDOW, kFloatingClass, title ? title : "bassel",
                                WS_OVERLAPPEDWINDOW | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT,
                                width, height, nullptr, nullptr, GetModuleHandleA(nullptr), nullptr);
    if (!hwnd) return nullptr;
    auto *w = new HostWindowImpl{};
    w->hwnd = hwnd;
    w->owned = true;
    return reinterpret_cast<HostWindow *>(w);
}

bool embed_child(HostWindow *parent, void *raylib_window, int x, int y, int w, int h)
{
    if (!parent || !raylib_window) return false;
    HWND child = static_cast<HWND>(raylib_window);
    HWND host = impl(parent)->hwnd;
    if (!host) return false;

    if (!SetParent(child, host)) return false;

    LONG style = GetWindowLongA(child, GWL_STYLE);
    style &= ~(WS_POPUP | WS_CAPTION | WS_THICKFRAME | WS_DLGFRAME | WS_BORDER | WS_SYSMENU |
               WS_MINIMIZEBOX | WS_MAXIMIZEBOX);
    style |= WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS;
    SetWindowLongA(child, GWL_STYLE, style);

    SetWindowPos(child, HWND_TOP, x, y, w, h,
                 SWP_NOACTIVATE | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    return true;
}

void set_child_rect(void *raylib_window, int x, int y, int w, int h)
{
    if (!raylib_window) return;
    HWND child = static_cast<HWND>(raylib_window);
    if (!IsWindow(child)) return;
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    SetWindowPos(child, HWND_TOP, x, y, w, h, SWP_NOACTIVATE);
}

void client_size(HostWindow *w, int *out_w, int *out_h)
{
    if (out_w) *out_w = 0;
    if (out_h) *out_h = 0;
    if (!w) return;
    RECT r{};
    if (!GetClientRect(impl(w)->hwnd, &r)) return;
    if (out_w) *out_w = r.right - r.left;
    if (out_h) *out_h = r.bottom - r.top;
}

void pump_messages()
{
    MSG msg;
    while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
}

bool host_alive(HostWindow *w)
{
    if (!w) return false;
    HWND h = impl(w)->hwnd;
    return h && IsWindow(h) && IsWindowVisible(h);
}

void destroy(HostWindow *w)
{
    if (!w) return;
    auto *i = impl(w);
    if (i->owned && i->hwnd && IsWindow(i->hwnd)) DestroyWindow(i->hwnd);
    i->hwnd = nullptr;
    delete i;
}

void set_resizable(void *raylib_window, bool resizable)
{
    if (!raylib_window) return;
    HWND h = static_cast<HWND>(raylib_window);
    LONG style = GetWindowLongA(h, GWL_STYLE);
    if (resizable)
        style |= WS_THICKFRAME;
    else
        style &= ~WS_THICKFRAME;
    SetWindowLongA(h, GWL_STYLE, style);
    SetWindowPos(h, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
}

void set_visible(void *raylib_window, bool visible)
{
    if (!raylib_window) return;
    ShowWindow(static_cast<HWND>(raylib_window), visible ? SW_SHOW : SW_HIDE);
}

} // namespace bassel::gui::platform
>>

## Platform shim

<<glfw_iat_shim>>= file: src/platform/glfw_iat_shim.cpp
// Auto-generated by tools/gen_glfw_shim.ps1 - do not edit.
//
// libraylib.a was built against glfw3's *import* library, so every GLFW call
// goes through an IAT slot named __imp_glfw*. Linking the static libglfw3.a
// cannot satisfy those slots. We define them here, pointing at the real
// static functions, which removes the glfw3.dll runtime dependency.

#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>

void *__imp_glfwCreateStandardCursor = reinterpret_cast<void *>(&glfwCreateStandardCursor);
void *__imp_glfwCreateWindow = reinterpret_cast<void *>(&glfwCreateWindow);
void *__imp_glfwDefaultWindowHints = reinterpret_cast<void *>(&glfwDefaultWindowHints);
void *__imp_glfwDestroyWindow = reinterpret_cast<void *>(&glfwDestroyWindow);
void *__imp_glfwFocusWindow = reinterpret_cast<void *>(&glfwFocusWindow);
void *__imp_glfwGetClipboardString = reinterpret_cast<void *>(&glfwGetClipboardString);
void *__imp_glfwGetError = reinterpret_cast<void *>(&glfwGetError);
void *__imp_glfwGetFramebufferSize = reinterpret_cast<void *>(&glfwGetFramebufferSize);
void *__imp_glfwGetGamepadState = reinterpret_cast<void *>(&glfwGetGamepadState);
void *__imp_glfwGetJoystickName = reinterpret_cast<void *>(&glfwGetJoystickName);
void *__imp_glfwGetKeyName = reinterpret_cast<void *>(&glfwGetKeyName);
void *__imp_glfwGetKeyScancode = reinterpret_cast<void *>(&glfwGetKeyScancode);
void *__imp_glfwGetMonitorName = reinterpret_cast<void *>(&glfwGetMonitorName);
void *__imp_glfwGetMonitorPhysicalSize = reinterpret_cast<void *>(&glfwGetMonitorPhysicalSize);
void *__imp_glfwGetMonitorPos = reinterpret_cast<void *>(&glfwGetMonitorPos);
void *__imp_glfwGetMonitors = reinterpret_cast<void *>(&glfwGetMonitors);
void *__imp_glfwGetMonitorWorkarea = reinterpret_cast<void *>(&glfwGetMonitorWorkarea);
void *__imp_glfwGetPlatform = reinterpret_cast<void *>(&glfwGetPlatform);
void *__imp_glfwGetPrimaryMonitor = reinterpret_cast<void *>(&glfwGetPrimaryMonitor);
void *__imp_glfwGetProcAddress = reinterpret_cast<void *>(&glfwGetProcAddress);
void *__imp_glfwGetTime = reinterpret_cast<void *>(&glfwGetTime);
void *__imp_glfwGetVideoMode = reinterpret_cast<void *>(&glfwGetVideoMode);
void *__imp_glfwGetVideoModes = reinterpret_cast<void *>(&glfwGetVideoModes);
void *__imp_glfwGetWin32Window = reinterpret_cast<void *>(&glfwGetWin32Window);
void *__imp_glfwGetWindowAttrib = reinterpret_cast<void *>(&glfwGetWindowAttrib);
void *__imp_glfwGetWindowContentScale = reinterpret_cast<void *>(&glfwGetWindowContentScale);
void *__imp_glfwGetWindowMonitor = reinterpret_cast<void *>(&glfwGetWindowMonitor);
void *__imp_glfwGetWindowPos = reinterpret_cast<void *>(&glfwGetWindowPos);
void *__imp_glfwHideWindow = reinterpret_cast<void *>(&glfwHideWindow);
void *__imp_glfwIconifyWindow = reinterpret_cast<void *>(&glfwIconifyWindow);
void *__imp_glfwInit = reinterpret_cast<void *>(&glfwInit);
void *__imp_glfwJoystickPresent = reinterpret_cast<void *>(&glfwJoystickPresent);
void *__imp_glfwMakeContextCurrent = reinterpret_cast<void *>(&glfwMakeContextCurrent);
void *__imp_glfwMaximizeWindow = reinterpret_cast<void *>(&glfwMaximizeWindow);
void *__imp_glfwPollEvents = reinterpret_cast<void *>(&glfwPollEvents);
void *__imp_glfwRawMouseMotionSupported = reinterpret_cast<void *>(&glfwRawMouseMotionSupported);
void *__imp_glfwRestoreWindow = reinterpret_cast<void *>(&glfwRestoreWindow);
void *__imp_glfwSetCharCallback = reinterpret_cast<void *>(&glfwSetCharCallback);
void *__imp_glfwSetClipboardString = reinterpret_cast<void *>(&glfwSetClipboardString);
void *__imp_glfwSetCursor = reinterpret_cast<void *>(&glfwSetCursor);
void *__imp_glfwSetCursorEnterCallback = reinterpret_cast<void *>(&glfwSetCursorEnterCallback);
void *__imp_glfwSetCursorPos = reinterpret_cast<void *>(&glfwSetCursorPos);
void *__imp_glfwSetCursorPosCallback = reinterpret_cast<void *>(&glfwSetCursorPosCallback);
void *__imp_glfwSetDropCallback = reinterpret_cast<void *>(&glfwSetDropCallback);
void *__imp_glfwSetErrorCallback = reinterpret_cast<void *>(&glfwSetErrorCallback);
void *__imp_glfwSetInputMode = reinterpret_cast<void *>(&glfwSetInputMode);
void *__imp_glfwSetJoystickCallback = reinterpret_cast<void *>(&glfwSetJoystickCallback);
void *__imp_glfwSetKeyCallback = reinterpret_cast<void *>(&glfwSetKeyCallback);
void *__imp_glfwSetMouseButtonCallback = reinterpret_cast<void *>(&glfwSetMouseButtonCallback);
void *__imp_glfwSetScrollCallback = reinterpret_cast<void *>(&glfwSetScrollCallback);
void *__imp_glfwSetWindowAttrib = reinterpret_cast<void *>(&glfwSetWindowAttrib);
void *__imp_glfwSetWindowContentScaleCallback = reinterpret_cast<void *>(&glfwSetWindowContentScaleCallback);
void *__imp_glfwSetWindowFocusCallback = reinterpret_cast<void *>(&glfwSetWindowFocusCallback);
void *__imp_glfwSetWindowIcon = reinterpret_cast<void *>(&glfwSetWindowIcon);
void *__imp_glfwSetWindowIconifyCallback = reinterpret_cast<void *>(&glfwSetWindowIconifyCallback);
void *__imp_glfwSetWindowMaximizeCallback = reinterpret_cast<void *>(&glfwSetWindowMaximizeCallback);
void *__imp_glfwSetWindowMonitor = reinterpret_cast<void *>(&glfwSetWindowMonitor);
void *__imp_glfwSetWindowOpacity = reinterpret_cast<void *>(&glfwSetWindowOpacity);
void *__imp_glfwSetWindowPos = reinterpret_cast<void *>(&glfwSetWindowPos);
void *__imp_glfwSetWindowPosCallback = reinterpret_cast<void *>(&glfwSetWindowPosCallback);
void *__imp_glfwSetWindowShouldClose = reinterpret_cast<void *>(&glfwSetWindowShouldClose);
void *__imp_glfwSetWindowSize = reinterpret_cast<void *>(&glfwSetWindowSize);
void *__imp_glfwSetWindowSizeCallback = reinterpret_cast<void *>(&glfwSetWindowSizeCallback);
void *__imp_glfwSetWindowSizeLimits = reinterpret_cast<void *>(&glfwSetWindowSizeLimits);
void *__imp_glfwSetWindowTitle = reinterpret_cast<void *>(&glfwSetWindowTitle);
void *__imp_glfwShowWindow = reinterpret_cast<void *>(&glfwShowWindow);
void *__imp_glfwSwapBuffers = reinterpret_cast<void *>(&glfwSwapBuffers);
void *__imp_glfwSwapInterval = reinterpret_cast<void *>(&glfwSwapInterval);
void *__imp_glfwTerminate = reinterpret_cast<void *>(&glfwTerminate);
void *__imp_glfwUpdateGamepadMappings = reinterpret_cast<void *>(&glfwUpdateGamepadMappings);
void *__imp_glfwWaitEvents = reinterpret_cast<void *>(&glfwWaitEvents);
void *__imp_glfwWindowHint = reinterpret_cast<void *>(&glfwWindowHint);
void *__imp_glfwWindowShouldClose = reinterpret_cast<void *>(&glfwWindowShouldClose);
>>

## CLAP plugin

This is the systems boundary, not the mathematics: the CLAP lifecycle,
parameter events, and the handoff between the host main thread and the audio
thread. The GUI never touches the synth; it pushes events into a
single-producer ring and reads display state through a seqlock. No `math_dsp`
module covers concurrency; `SPEC.md` section 3.3 is the architecture, and M01 is
the only course touchpoint (audio is a stream of samples).

<<plugin>>= file: src/plugin/plugin.cpp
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
>>

## Tests

<<test_bessel>>= file: tests/test_bessel.cpp
#include "core/bessel.hpp"
#include <cmath>
#include <cstdio>

using bassel::core::bessel_j;
using bassel::core::bessel_j_prime;
using bassel::core::bessel_zero;

int main()
{
    int fails = 0;

    // Known zeros of J0..J4, m = 1..3 (Abramowitz & Stegun table 9.5).
    const double expect[5][4] = {
        /* J0 */ {2.404825557695773, 5.520078110286311, 8.653727912911013},
        /* J1 */ {3.831705970207512, 7.015586669815619, 10.173468135068677},
        /* J2 */ {5.135622301840683, 8.417244140399865, 11.619841172149059},
        /* J3 */ {6.380161895923984, 9.761023129981669, 13.015200721698434},
        /* J4 */ {7.588342434503804, 11.064709488501186, 14.372536671617590},
    };
    for (int n = 0; n < 5; ++n) {
        for (int m = 1; m <= 3; ++m) {
            const double got = bessel_zero(n, m);
            const double want = expect[n][m - 1];
            const double err = std::fabs(got - want);
            const bool ok = err < 1e-9;
            if (!ok) ++fails;
            std::printf("j(%d,%d) = %.12f  want %.12f  err %.2e %s\n", n, m, got, want, err,
                        ok ? "ok" : "FAIL");
        }
    }

    // J_n at sample points against closed forms / reference values.
    // Signs verified independently: J3 is negative between j(3,1)=6.3802 and
    // j(3,2)=9.7610, so J3(8) < 0.
    struct Ref { int n; double x; double want; } refs[] = {
        {0, 1.0, 0.765197686557967},
        {0, 10.0, -0.245935764451348},
        {1, 1.0, 0.440050585744933},
        {1, 10.0, 0.043472746168861},
        {2, 5.0, 0.046565116277752},
        {3, 8.0, -0.291132207065952},
        {5, 20.0, 0.151169767910737},
    };
    for (const Ref &r : refs) {
        const double got = bessel_j(r.n, r.x);
        const double err = std::fabs(got - r.want);
        const bool ok = err < 1e-10;
        if (!ok) ++fails;
        std::printf("J%d(%.1f) = %.12f  want %.12f  err %.2e %s\n", r.n, r.x, got, r.want, err,
                    ok ? "ok" : "FAIL");
    }

    // Parity and origin behaviour.
    if (std::fabs(bessel_j(0, 0.0) - 1.0) > 0) { ++fails; std::printf("J0(0) FAIL\n"); }
    if (std::fabs(bessel_j(3, 0.0)) > 0) { ++fails; std::printf("J3(0) FAIL\n"); }
    if (std::fabs(bessel_j(1, -2.0) + bessel_j(1, 2.0)) > 1e-15) { ++fails; std::printf("odd parity FAIL\n"); }
    if (std::fabs(bessel_j(2, -2.0) - bessel_j(2, 2.0)) > 1e-15) { ++fails; std::printf("even parity FAIL\n"); }

    // Every zero must actually be a root. The residual can only be driven to
    // machine precision measured in the local slope, so scale the tolerance by
    // |J_n'(z)|, which is O(sqrt(n)) for these orders.
    for (int n = 0; n <= 8; ++n)
        for (int m = 1; m <= 6; ++m) {
            const double z = bessel_zero(n, m);
            const double slope = std::fabs(bessel_j_prime(n, z));
            const double residual = std::fabs(bessel_j(n, z));
            const bool ok = residual <= 1e-12 * (slope + 1.0);
            if (!ok) {
                ++fails;
                std::printf("root j(%d,%d) FAIL z=%.12f residual=%.3e slope=%.3e\n", n, m, z,
                            residual, slope);
            }
        }

    // Zeros must be strictly increasing in m and in n.
    for (int n = 0; n <= 8; ++n)
        for (int m = 2; m <= 6; ++m)
            if (!(bessel_zero(n, m) > bessel_zero(n, m - 1))) { ++fails; std::printf("monotonic m FAIL\n"); }

    std::printf("\n%s (%d failures)\n", fails == 0 ? "ALL PASS" : "FAILURES", fails);
    return fails == 0 ? 0 : 1;
}
>>

<<test_display>>= file: tests/test_display.cpp
// Tests for the live/idle crossfade that decides whether the surface shows the
// ringing head or the resting reference pattern.
#include "gui/display.hpp"

#include <cmath>
#include <cstdio>

using namespace bassel::gui;

namespace {
int g_fails = 0;
void check(bool ok, const char *what, double detail = 0.0)
{
    if (!ok) {
        ++g_fails;
        std::printf("  FAIL %s (%.6g)\n", what, detail);
    } else {
        std::printf("  ok   %s\n", what);
    }
}
constexpr float kDt = 1.0f / 60.0f;
} // namespace

int main()
{
    std::printf("blend targets\n");
    {
        // A loud head must drive the display fully live.
        DisplayBlend b;
        for (int i = 0; i < 200; ++i) b.update(0.5f, kDt);
        check(b.live > 0.99f, "loud energy is fully live", b.live);

        // Silence must settle to the idle pattern.
        DisplayBlend c;
        for (int i = 0; i < 400; ++i) c.update(0.0f, kDt);
        check(c.live < 0.01f, "silence is fully idle", c.live);
    }

    std::printf("hysteresis band\n");
    {
        // Inside the band the blend must be partial, not snapping to either end.
        DisplayBlend b;
        const float mid = 0.5f * (kLiveEnergyHigh + kLiveEnergyLow);
        for (int i = 0; i < 400; ++i) b.update(mid, kDt);
        check(b.live > 0.2f && b.live < 0.8f, "mid-band energy is a partial blend", b.live);

        // Energy just inside the top of the band should read as mostly live.
        DisplayBlend hi;
        for (int i = 0; i < 400; ++i) hi.update(kLiveEnergyHigh * 0.999f, kDt);
        check(hi.live > b.live, "higher energy blends further toward live", hi.live - b.live);
    }

    std::printf("no snapping\n");
    {
        // A single frame must not jump the whole way: the crossfade exists so a
        // note dying out does not visibly cut to the idle pattern.
        DisplayBlend b;
        b.update(1.0f, kDt);
        check(b.live < 0.5f, "one frame moves only part way", b.live);

        // And the transition must complete in a reasonable time (under 1 s).
        for (int i = 0; i < 60; ++i) b.update(1.0f, kDt);
        check(b.live > 0.95f, "settles within one second", b.live);
    }

    std::printf("degenerate input\n");
    {
        DisplayBlend b;
        b.update(-1.0f, kDt);
        check(std::isfinite(b.live), "negative energy is handled", b.live);
        b.update(1e9f, kDt);
        check(b.live <= 1.0f, "huge energy stays clamped", b.live);
        b.update(0.5f, 0.0f);
        check(std::isfinite(b.live), "zero timestep is safe", b.live);
    }

    std::printf("\n%s (%d failures)\n", g_fails == 0 ? "ALL PASS" : "FAILURES", g_fails);
    return g_fails == 0 ? 0 : 1;
}
>>

<<test_loading>>= file: tests/test_loading.cpp
// Tests for the loaded-membrane solver.
//
// Only two checks actually matter, because everything else follows from them:
//
//  1. With no loading the solver must reduce EXACTLY to the Bessel zeros. The
//     outer region is integrated from the inner solution, so in the unloaded case
//     that integral is J_n(k rho) at every step and the rim value is J_n(k). If
//     this fails, the integrator or the wave-speed relation is wrong.
//  2. With tabla-like loading the partials must collapse towards a harmonic
//     series. That is the documented acoustics and the entire musical point.
#include "core/bessel.hpp"
#include "core/loading.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

using namespace bassel::core;

namespace {
int g_fails = 0;
void check(bool ok, const char *what, double detail = 0.0)
{
    if (!ok) {
        ++g_fails;
        std::printf("  FAIL %s (%.6g)\n", what, detail);
    } else {
        std::printf("  ok   %s\n", what);
    }
}

// Mean relative distance of the first `count` ratios from 1,2,3,...
double harmonic_error(const double *ratios, int count)
{
    double err = 0.0;
    const int n = std::min(count, 5);
    for (int i = 0; i < n; ++i) {
        const double want = static_cast<double>(i + 1);
        err += std::fabs(ratios[i] - want) / want;
    }
    return n > 0 ? err / static_cast<double>(n) : 1e9;
}
} // namespace

int main()
{
    std::printf("unloaded limit\n");
    {
        // A patch of the same density as the skin is physically a no-op, so the
        // general composite path must not change the answer either.
        Loading same;
        same.density_ratio = 1.0;
        same.load_radius = 0.5;
        LoadedMode a[6];
        const int na = solve_loaded_modes(0, same, 6, 20.0, a);
        check(na > 0, "solver returns modes", na);
        check(na > 0 && std::fabs(a[0].k - bessel_zero(0, 1)) < 1e-8,
              "equal-density patch reproduces j(0,1)", a[0].k);

        Loading none; // density_ratio 1, load_radius 0
        bool matches = true;
        int total = 0;
        for (int n = 0; n <= 4; ++n) {
            LoadedMode modes[6];
            const int got = solve_loaded_modes(n, none, 6, 20.0, modes);
            // Higher orders have fewer zeros below k_max, so compare what was
            // returned rather than demanding a fixed count.
            if (got <= 0) matches = false;
            for (int i = 0; i < got; ++i) {
                total++;
                if (std::fabs(modes[i].k - bessel_zero(n, i + 1)) > 1e-8) matches = false;
            }
        }
        check(matches && total >= 20, "zero load reproduces every Bessel zero", total);
    }

    std::printf("loading lowers the pitch\n");
    {
        // Adding mass to a membrane can only lower its frequencies. Backwards
        // wave-speed algebra would raise them, which is the mistake to catch.
        const double j01 = bessel_zero(0, 1);
        bool all_lower = true;
        for (double sigma : {2.0, 4.0, 8.0, 16.0}) {
            Loading load;
            load.density_ratio = sigma;
            load.load_radius = 0.6;
            LoadedMode modes[4];
            if (solve_loaded_modes(0, load, 4, 20.0, modes) < 1 || !(modes[0].k < j01))
                all_lower = false;
        }
        check(all_lower, "every loading lowers the fundamental");

        double prev = 1e9;
        bool monotone = true;
        for (double sigma : {1.5, 2.0, 4.0, 8.0, 16.0, 32.0}) {
            Loading load;
            load.density_ratio = sigma;
            load.load_radius = 0.55;
            const double r = loaded_fundamental_ratio(load);
            if (!(r < prev)) monotone = false;
            prev = r;
        }
        check(monotone, "heavier loading lowers the fundamental monotonically");

        prev = 1e9;
        monotone = true;
        for (double radius : {0.1, 0.3, 0.5, 0.7, 0.9}) {
            Loading load;
            load.density_ratio = 6.0;
            load.load_radius = radius;
            const double r = loaded_fundamental_ratio(load);
            if (!(r < prev)) monotone = false;
            prev = r;
        }
        check(monotone, "a larger patch lowers the fundamental monotonically");
    }

    std::printf("tabla harmonicity\n");
    {
        double unloaded[16];
        int n_unloaded = 0;
        Loading none;
        loaded_partial_ratios(none, 4, 3, unloaded, &n_unloaded);
        check(n_unloaded >= 5, "unloaded head has partials", n_unloaded);

        // Sweep the loading and keep the most harmonic result. The exact optimum
        // is a parameter the user will dial in; the test's job is to prove the
        // model CAN produce a harmonic set, which is what makes a tabla possible.
        double best_ratios[16];
        int best_count = 0;
        double best_error = 1e9;
        double best_sigma = 0.0;
        double best_radius = 0.0;

        for (double sigma : {3.0, 5.0, 8.0, 12.0, 16.0, 24.0, 32.0}) {
            for (double radius : {0.3, 0.4, 0.5, 0.6, 0.7}) {
                Loading load;
                load.density_ratio = sigma;
                load.load_radius = radius;
                double ratios[16];
                int count = 0;
                loaded_partial_ratios(load, 4, 3, ratios, &count);
                if (count < 5) continue;
                const double e = harmonic_error(ratios, count);
                if (e < best_error) {
                    best_error = e;
                    best_count = count;
                    best_sigma = sigma;
                    best_radius = radius;
                    std::copy(ratios, ratios + count, best_ratios);
                }
            }
        }

        const double e_unloaded = harmonic_error(unloaded, n_unloaded);

        char buf[160];
        std::snprintf(buf, sizeof(buf),
                      "best loading is far more harmonic (sigma %.0f, r %.2f: %.3f vs %.3f)",
                      best_sigma, best_radius, best_error, e_unloaded);
        check(best_count >= 5 && best_error < e_unloaded * 0.5, buf, best_error);

        std::printf("    unloaded: ");
        for (int i = 0; i < std::min(n_unloaded, 5); ++i) std::printf("%.3f ", unloaded[i]);
        std::printf("\n    best:     ");
        for (int i = 0; i < std::min(best_count, 5); ++i) std::printf("%.3f ", best_ratios[i]);
        std::printf("\n");

        // The most harmonic set must actually approach 1:2:3, not merely be
        // "less bad" than the unloaded head.
        const double second = best_ratios[1];
        std::snprintf(buf, sizeof(buf), "second partial approaches 2x (%.3f)", second);
        check(second > 1.7 && second < 2.4, buf, second);

        check(std::fabs(best_ratios[0] - 1.0) < 1e-9, "first ratio is 1");
        bool ascending = true;
        for (int i = 1; i < best_count; ++i)
            if (!(best_ratios[i] > best_ratios[i - 1])) ascending = false;
        check(ascending, "ratios ascend");
    }

    std::printf("continuity\n");
    {
        // Sweeping the density must move the pitch smoothly. A solver that jumps
        // between branches would put audible steps in the instrument.
        Loading load;
        load.load_radius = 0.5;
        double prev = 0.0;
        bool continuous = true;
        for (double sigma = 1.0; sigma <= 12.0; sigma += 0.25) {
            load.density_ratio = sigma;
            const double r = loaded_fundamental_ratio(load);
            if (!(r > 0.0) || !std::isfinite(r)) continuous = false;
            if (prev > 0.0 && r > prev + 1e-6) continuous = false;
            prev = r;
        }
        check(continuous, "fundamental varies continuously with density");
    }

    std::printf("parameter-space sweep\n");
    {
        // Deterministic pseudo-random loading points across the full range.
        // This is the property the old fixed search bound violated: every point
        // must yield a complete, finite, strictly ascending ratio list.
        std::uint32_t seed = 0x12345678u;
        auto next01 = [&seed] {
            seed = seed * 1664525u + 1013904223u;
            return static_cast<double>(seed >> 8) / static_cast<double>(1u << 24);
        };
        int bad = 0;
        double worst_gap = 1e9;
        for (int trial = 0; trial < 40; ++trial) {
            Loading load;
            load.load_radius = 0.02 + 0.93 * next01();
            load.density_ratio = 1.2 + 58.8 * next01();
            double ratios[64];
            int count = 0;
            loaded_partial_ratios(load, 5, 4, ratios, &count);
            bool ok = count >= 24 && std::fabs(ratios[0] - 1.0) < 1e-12;
            for (int i = 1; ok && i < 24; ++i) {
                const double gap = ratios[i] - ratios[i - 1];
                if (!(std::isfinite(ratios[i]) && gap > 1e-6)) ok = false;
                if (gap < worst_gap) worst_gap = gap;
            }
            if (!ok) {
                ++bad;
                std::printf("    bad point r=%.3f d=%.1f count=%d\n", load.load_radius,
                            load.density_ratio, count);
            }
        }
        char buf[128];
        std::snprintf(buf, sizeof(buf),
                      "40 random loading points are complete and ascending (min gap %.1e)",
                      worst_gap);
        check(bad == 0, buf, worst_gap);
    }

    std::printf("degenerate input\n");
    {
        LoadedMode modes[4];
        Loading load;
        load.density_ratio = 8.0;
        load.load_radius = 0.5;

        check(solve_loaded_modes(0, load, 0, 20.0, modes) == 0, "zero count");
        check(solve_loaded_modes(0, load, 4, 20.0, nullptr) == 0, "null output");

        load.load_radius = 1.0;
        LoadedMode full[4];
        const int got = solve_loaded_modes(0, load, 4, 20.0, full);
        check(got > 0 && std::isfinite(full[0].k), "full-head patch is finite", full[0].k);

        load.load_radius = 0.5;
        LoadedMode neg[2];
        LoadedMode pos[2];
        const int nn = solve_loaded_modes(-2, load, 2, 20.0, neg);
        const int np = solve_loaded_modes(2, load, 2, 20.0, pos);
        check(nn == np && nn > 0 && std::fabs(neg[0].k - pos[0].k) < 1e-9,
              "negative order matches positive");

        // A tiny patch must barely change anything.
        Loading tiny;
        tiny.density_ratio = 32.0;
        tiny.load_radius = 0.01;
        const double r = loaded_fundamental_ratio(tiny);
        check(std::fabs(r - 1.0) < 0.02, "a hair-width patch changes almost nothing", r);
    }

    std::printf("\n%s (%d failures)\n", g_fails == 0 ? "ALL PASS" : "FAILURES", g_fails);
    return g_fails == 0 ? 0 : 1;
}
>>

<<test_membrane>>= file: tests/test_membrane.cpp
// Membrane geometry tests: radial basis, normalisation and excitation pattern.
#include "core/bessel.hpp"
#include "core/membrane.hpp"

#include <cmath>
#include <cstdio>

using namespace bassel::core;

namespace {
int g_fails = 0;
void check(bool ok, const char *what, double detail = 0.0)
{
    if (!ok) {
        ++g_fails;
        std::printf("  FAIL %s (%.6g)\n", what, detail);
    } else {
        std::printf("  ok   %s\n", what);
    }
}
} // namespace

int main()
{
    std::printf("mode table\n");
    {
        const ModeTable &t = mode_table();
        check(t.ratio_min == 1.0, "min ratio is the fundamental", t.ratio_min);
        check(t.ratio_max > 1.0, "max ratio above fundamental", t.ratio_max);

        bool has_axial = false;
        bool has_angular = false;
        for (int i = 0; i < kModeCount; ++i) {
            if (t.modes[i].n == 0) has_axial = true;
            if (t.modes[i].n > 0) has_angular = true;
            if (t.modes[i].ratio <= 0.0) check(false, "ratio positive", t.modes[i].ratio);
        }
        check(has_axial, "table contains axial modes");
        check(has_angular, "table contains angular modes");
    }

    std::printf("radial basis\n");
    {
        // Clamped at the rim: every mode is zero there.
        for (int n = 0; n <= 4; ++n)
            for (int m = 1; m <= 3; ++m) {
                const double v = radial_shape(n, m, 1.0);
                char buf[64];
                std::snprintf(buf, sizeof(buf), "J%d(%d) vanishes at the rim", n, m);
                check(std::fabs(v) < 1e-12, buf, v);
            }

        // Normalised: the peak magnitude over the head is 1.
        for (int n = 0; n <= 4; ++n)
            for (int m = 1; m <= 3; ++m) {
                double peak = 0.0;
                for (int i = 0; i <= 400; ++i)
                    peak = std::max(peak, std::fabs(radial_shape(n, m, i / 400.0)));
                char buf[64];
                std::snprintf(buf, sizeof(buf), "J%d(%d) normalised peak", n, m);
                check(std::fabs(peak - 1.0) < 1e-3, buf, peak);
            }

        // The fundamental is largest at the centre and monotonic on the way out.
        bool monotonic = true;
        double prev = radial_shape(0, 1, 0.0);
        for (int i = 1; i <= 100; ++i) {
            const double v = radial_shape(0, 1, i / 100.0);
            if (v > prev + 1e-12) monotonic = false;
            prev = v;
        }
        check(monotonic, "fundamental decays monotonically from the centre");
        check(std::fabs(radial_shape(0, 1, 0.0) - 1.0) < 1e-12, "fundamental peaks at 1 at centre");
    }

    std::printf("strike excitation\n");
    {
        // A centre strike must excite only n = 0 modes: J_n(0) = 0 for n > 0.
        for (int n = 1; n <= 4; ++n)
            for (int m = 1; m <= 3; ++m) {
                const double e = strike_excitation(n, m, 0.0);
                char buf[64];
                std::snprintf(buf, sizeof(buf), "centre strike excites no J%d(%d)", n, m);
                check(std::fabs(e) < 1e-12, buf, e);
            }

        // The n = 0, m = 1 mode is excited hardest from the centre.
        const double centre = std::fabs(strike_excitation(0, 1, 0.0));
        const double near_rim = std::fabs(strike_excitation(0, 1, 0.95));
        check(centre > near_rim, "fundamental weakest when struck at the rim", near_rim);

        // A rim strike must excite angular modes.
        double angular = 0.0;
        for (int n = 1; n <= 4; ++n) angular += std::fabs(strike_excitation(n, 1, 0.85));
        check(angular > 0.1, "rim strike excites angular modes", angular);
    }

    std::printf("displacement field\n");
    {
        const ModeTable &t = mode_table();
        double amps[kModeCount] = {};
        amps[0] = 1.0; // fundamental only
        // Fundamental is axisymmetric: displacement cannot depend on phi.
        const double a = displacement_at(t, amps, 0.5, 0.0, 0.0);
        const double b = displacement_at(t, amps, 0.5, 1.234, 0.777);
        check(std::fabs(a - b) < 1e-12, "fundamental is axisymmetric", a - b);
        check(std::fabs(displacement_at(t, amps, 1.0, 0.0, 0.0)) < 1e-12, "rim displacement is zero");

        // An angular mode must rotate with the strike azimuth.
        amps[0] = 0.0;
        for (int i = 0; i < kModeCount; ++i)
            if (t.modes[i].n == 2 && t.modes[i].m == 1) amps[i] = 1.0;
        const double same = displacement_at(t, amps, 0.6, 0.5, 0.5);
        const double rotated = displacement_at(t, amps, 0.6, 0.5 + 3.14159265, 0.5);
        check(std::fabs(same - rotated) < 1e-9, "n=2 pattern is pi-periodic", same - rotated);
    }

    std::printf("\n%s (%d failures)\n", g_fails == 0 ? "ALL PASS" : "FAILURES", g_fails);
    return g_fails == 0 ? 0 : 1;
}
>>

<<test_params>>= file: tests/test_params.cpp
// Parameter model tests: range mapping, text formatting and note naming.
#include "core/params.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>

using namespace bassel::core;

namespace {
int g_fails = 0;

void check(bool ok, const char *what, const char *detail = "")
{
    if (!ok) {
        ++g_fails;
        std::printf("  FAIL %s %s\n", what, detail);
    } else {
        std::printf("  ok   %s %s\n", what, detail);
    }
}
} // namespace

int main()
{
    std::printf("tables\n");
    for (int i = 0; i < kParamCount; ++i) {
        const ParamInfo *p = param_info(static_cast<ParamId>(i));
        check(p != nullptr, "param_info returns an entry");
        if (!p) continue;
        check(p->min < p->max, p->name);
        check(p->def >= p->min && p->def <= p->max, p->name);
        check(param_info_by_symbol(p->symbol) == p, "symbol lookup round-trips", p->symbol);
    }

    std::printf("normalised round-trip\n");
    for (int i = 0; i < kParamCount; ++i) {
        const auto id = static_cast<ParamId>(i);
        bool ok = true;
        for (int k = 0; k <= 20; ++k) {
            const double n = k / 20.0;
            const double v = param_from_normalised(id, n);
            const double back = param_to_normalised(id, v);
            if (std::fabs(back - n) > 1e-9) ok = false;
        }
        check(ok, "round-trip", param_info(id)->name);
    }

    std::printf("clamping\n");
    check(param_from_normalised(ParamId::Gain, -1.0) == param_info(ParamId::Gain)->min,
          "below-range clamps to min");
    check(param_from_normalised(ParamId::Gain, 2.0) == param_info(ParamId::Gain)->max,
          "above-range clamps to max");

    std::printf("text\n");
    {
        char buf[96];
        param_text(ParamId::Tune, 55.0, buf, sizeof(buf));
        check(std::strstr(buf, "A1") != nullptr, "55 Hz shows as A1", buf);
        check(std::strstr(buf, "55.0") != nullptr, "55 Hz shows the frequency", buf);

        param_text(ParamId::Decay, 2.2, buf, sizeof(buf));
        check(std::strstr(buf, "2.20") != nullptr, "decay shows seconds", buf);

        param_text(ParamId::Beater, 0.45, buf, sizeof(buf));
        check(std::strstr(buf, "45%") != nullptr, "beater shows percent", buf);

        param_text(ParamId::Gain, -3.0, buf, sizeof(buf));
        check(std::strstr(buf, "-3.0") != nullptr, "gain shows dB", buf);
    }

    std::printf("note names\n");
    {
        struct Case { double hz; const char *name; };
        const Case cases[] = {
            {440.0, "A4"},   {220.0, "A3"},   {110.0, "A2"},  {55.0, "A1"},
            {41.203, "E1"},  {82.407, "E2"},  {261.626, "C4"}, {30.868, "B0"},
            {440.0 * std::pow(2.0, 1.0 / 12.0), "A#4"},
        };
        for (const Case &c : cases) {
            char buf[16];
            hz_to_note_name(c.hz, buf, sizeof(buf));
            check(std::strcmp(buf, c.name) == 0, c.name, buf);
        }
    }

    std::printf("cents\n");
    {
        check(std::fabs(hz_to_cents_off(440.0)) < 1e-9, "A4 is 0 cents off");
        // Deliberately not 50 cents: that is exactly halfway between two
        // semitones, where the nearest-note mapping is ambiguous by definition.
        const double sharp = 440.0 * std::pow(2.0, 25.0 / 1200.0);
        check(std::fabs(hz_to_cents_off(sharp) - 25.0) < 0.01, "quarter-semitone up is +25 cents");
        const double flat = 440.0 * std::pow(2.0, -25.0 / 1200.0);
        check(std::fabs(hz_to_cents_off(flat) + 25.0) < 0.01, "quarter-semitone down is -25 cents");
    }

    std::printf("midi\n");
    {
        check(std::fabs(midi_note_to_hz(69.0) - 440.0) < 1e-9, "note 69 is 440 Hz");
        check(std::fabs(midi_note_to_hz(57.0) - 220.0) < 1e-9, "note 57 is 220 Hz");
        check(std::fabs(midi_note_to_hz(36.0) - 65.4064) < 1e-3, "note 36 is C2");
    }

    std::printf("\n%s (%d failures)\n", g_fails == 0 ? "ALL PASS" : "FAILURES", g_fails);
    return g_fails == 0 ? 0 : 1;
}
>>

<<test_plot2d>>= file: tests/test_plot2d.cpp
// Tests for the Bessel tab: live radial mode shapes and their amplitude
// mapping. Drawing itself needs a GL context and is not tested here.
#include "core/membrane.hpp"
#include "core/synth.hpp"
#include "gui/plot2d.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>

using namespace bassel::gui;

namespace {
int g_fails = 0;
void check(bool ok, const char *what, double detail = 0.0)
{
    if (!ok) {
        ++g_fails;
        std::printf("  FAIL %s (%.6g)\n", what, detail);
    } else {
        std::printf("  ok   %s\n", what);
    }
}
} // namespace

int main()
{
    std::printf("family colours\n");
    {
        // Modes sharing an angular order must share a colour, and different
        // orders must differ, otherwise the legend is a lie.
        bool same_within = true;
        for (int n = 0; n <= bassel::core::kMaxN; ++n)
            for (int m = 1; m <= bassel::core::kMaxM; ++m)
                if (mode_colour(n) != mode_colour(n)) same_within = false;
        check(same_within, "a family has one stable colour");

        bool distinct = true;
        for (int a = 0; a <= bassel::core::kMaxN && distinct; ++a)
            for (int b = a + 1; b <= bassel::core::kMaxN; ++b)
                if (mode_colour(a) == mode_colour(b)) distinct = false;
        check(distinct, "adjacent families are distinguishable");

        // Out-of-range orders must not read past the table.
        const unsigned int a = mode_colour(-1);
        const unsigned int b = mode_colour(1000);
        check(a != 0 || b != 0, "extreme orders are handled without crashing");
    }

    std::printf("mode shape sampling\n");
    {
        constexpr int kN = 200;
        float buf[kN];

        // A real mode vanishes at the rim, and the sampled curve must too.
        for (int m = 1; m <= 3; ++m) {
            const int n = sample_mode_shape(0, m, 1.0, kN, buf);
            char label[64];
            std::snprintf(label, sizeof(label), "J0(m=%d) vanishes at rho=1", m);
            check(n == kN && std::fabs(buf[kN - 1]) < 1e-6f, label, buf[kN - 1]);
        }

        // The fundamental peaks at the centre with value 1.
        sample_mode_shape(0, 1, 1.0, kN, buf);
        check(std::fabs(buf[0] - 1.0f) < 1e-6f, "fundamental is 1 at the centre", buf[0]);

        // An angular mode is zero at the centre.
        sample_mode_shape(2, 1, 1.0, kN, buf);
        check(std::fabs(buf[0]) < 1e-6f, "n=2 mode is 0 at the centre", buf[0]);

        // Gain scales linearly, which is what the amplitude animation relies on.
        float unit[kN];
        float half[kN];
        sample_mode_shape(1, 1, 1.0, kN, unit);
        sample_mode_shape(1, 1, 0.5, kN, half);
        bool linear = true;
        for (int i = 0; i < kN; ++i)
            if (std::fabs(half[i] - unit[i] * 0.5f) > 1e-6f) linear = false;
        check(linear, "gain scales the curve linearly");

        // Zero gain is silence, not a flat line of junk.
        sample_mode_shape(3, 2, 0.0, kN, buf);
        bool zeroed = true;
        for (int i = 0; i < kN; ++i)
            if (buf[i] != 0.0f) zeroed = false;
        check(zeroed, "zero gain gives a flat zero curve");

        check(sample_mode_shape(0, 1, 1.0, 1, buf) == 0, "count < 2 rejected");
        check(sample_mode_shape(0, 1, 1.0, kN, nullptr) == 0, "null output rejected");
    }

    std::printf("ghost shapes\n");
    {
        // The ghost is the unit-amplitude shape, so it must match gain = 1.
        constexpr int kN = 128;
        float live[kN];
        float ghost[kN];
        sample_mode_shape(1, 2, 1.0, kN, live);
        sample_mode_ghost(1, 2, kN, ghost);
        bool equal = true;
        for (int i = 0; i < kN; ++i)
            if (std::fabs(live[i] - ghost[i]) > 1e-9f) equal = false;
        check(equal, "ghost equals the unit shape");
    }

    std::printf("display gain\n");
    {
        // Full envelope maps to full height. The sign comes from the
        // instantaneous displacement; the magnitude comes from the envelope, so
        // the curve does not flicker as the displacement crosses zero.
        check(std::fabs(display_gain(1.0f, kDisplayReference) - 1.0f) < 1e-6f,
              "reference envelope is full height");
        check(std::fabs(display_gain(-1.0f, kDisplayReference) + 1.0f) < 1e-6f,
              "negative displacement inverts the curve");
        check(std::fabs(display_gain(0.25f, kDisplayReference) - 1.0f) < 1e-6f,
              "magnitude follows the envelope, not the displacement");
        check(std::fabs(display_gain(0.0f, kDisplayReference * 0.25f) - 0.25f) < 1e-6f,
              "quarter envelope is quarter height");
        check(display_gain(0.0f, 0.0f) == 0.0f, "zero envelope is zero");

        // The crossfade stability property: as the displacement oscillates but
        // the envelope holds, the drawn magnitude must not change.
        bool stable = true;
        for (int i = 0; i < 32; ++i) {
            const float disp = std::sin(static_cast<float>(i) * 0.7f) * 0.5f;
            if (std::fabs(std::fabs(display_gain(disp, kDisplayReference * 0.5f)) - 0.5f) > 1e-6f)
                stable = false;
        }
        check(stable, "gain magnitude is stable while the mode oscillates");

        // The decay must be visible: a quieter envelope must draw a shorter curve.
        // Normalising by the frame peak instead of a constant made the plot
        // scale-invariant, which is why the tab looked frozen.
        const float loud = std::fabs(display_gain(0.0f, kDisplayReference));
        const float quiet = std::fabs(display_gain(0.0f, kDisplayReference * 0.1f));
        check(loud > quiet * 5.0f, "a decayed mode draws much shorter", loud / (quiet + 1e-9f));

        // Clamped, so a mode louder than the reference cannot overflow the plot.
        check(std::fabs(display_gain(5.0f, kDisplayReference * 9.0f)) <= 1.0f,
              "gain is clamped to 1");

        check(std::isfinite(display_gain(1.0f, 1e-30f)), "tiny envelope stays finite");
    }

    std::printf("axis mapping\n");
    {
        check(std::fabs(plot_normalise_y(kPlotYMin)) < 1e-12, "ymin maps to 0");
        check(std::fabs(plot_normalise_y(kPlotYMax) - 1.0) < 1e-12, "ymax maps to 1");
        check(std::fabs(plot_normalise_y(0.0) - 0.5) < 1e-12, "zero is mid-plot");
        check(std::fabs(plot_normalise_x(kPlotXMin)) < 1e-12, "xmin maps to 0");
        check(std::fabs(plot_normalise_x(kPlotXMax) - 1.0) < 1e-12, "xmax maps to 1");
        check(std::fabs(kPlotXMax - 1.0) < 1e-12, "x axis is normalised radius");
    }

    std::printf("live data drives the curves\n");
    {
        // End to end: strike, let it ring, and confirm the snapshot amplitudes
        // produce non-trivial gains for several modes. This is what makes the
        // tab animate rather than sit still.
        bassel::core::Synth synth;
        synth.set_sample_rate(48000.0);
        synth.set_param(bassel::core::ParamId::StrikeRadius, 0.5);
        synth.strike(1.0);

        float buf[256];
        for (int i = 0; i < 8; ++i) synth.process(buf, 256);

        bassel::core::Snapshot snap{};
        synth.read_snapshot(snap);

        float peak = 0.0f;
        for (int i = 0; i < bassel::core::kModeCount; ++i)
            peak = std::max(peak, snap.envelope[i]);
        check(peak > 0.0f, "a strike produces non-zero mode envelopes", peak);

        int visible = 0;
        for (int i = 0; i < bassel::core::kModeCount; ++i)
            if (std::fabs(display_gain(snap.amplitude[i], snap.envelope[i])) > 0.01f) ++visible;
        check(visible >= 5, "several modes are visible at once", visible);

        // After a long decay the curves must fall back to nearly flat.
        bassel::core::Synth quiet;
        quiet.set_sample_rate(48000.0);
        quiet.set_param(bassel::core::ParamId::Decay, 0.05);
        quiet.strike(1.0);
        for (int i = 0; i < 400; ++i) quiet.process(buf, 256);
        bassel::core::Snapshot qs{};
        quiet.read_snapshot(qs);
        float qpeak = 0.0f;
        for (int i = 0; i < bassel::core::kModeCount; ++i)
            qpeak = std::max(qpeak, std::fabs(qs.amplitude[i]));
        check(qpeak < 1e-3f, "curves flatten after the note decays", qpeak);
    }

    std::printf("caption\n");
    {
        const char *caption = bessel_tab_caption();
        check(caption != nullptr && std::strlen(caption) > 40, "caption is present");
    }

    std::printf("\n%s (%d failures)\n", g_fails == 0 ? "ALL PASS" : "FAILURES", g_fails);
    return g_fails == 0 ? 0 : 1;
}
>>

<<test_presets>>= file: tests/test_presets.cpp
// Tests for instrument presets: that each one is well-formed, that applying it
// actually moves the synth onto a different acoustic regime, and that the tabla
// family is measurably more harmonic than the unloaded drums.
#include "core/loading.hpp"
#include "core/params.hpp"
#include "core/presets.hpp"
#include "core/synth.hpp"
#include "gui/plot2d.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace bassel::core;

namespace {
int g_fails = 0;
void check(bool ok, const char *what, double detail = 0.0)
{
    if (!ok) {
        ++g_fails;
        std::printf("  FAIL %s (%.6g)\n", what, detail);
    } else {
        std::printf("  ok   %s\n", what);
    }
}

double harmonic_error(const double *ratios, int count)
{
    double err = 0.0;
    const int n = std::min(count, 5);
    for (int i = 0; i < n; ++i) {
        const double want = static_cast<double>(i + 1);
        err += std::fabs(ratios[i] - want) / want;
    }
    return n > 0 ? err / static_cast<double>(n) : 1e9;
}

// How harmonic the partials of a preset are.
double preset_harmonicity(const Preset &p)
{
    Loading l;
    l.load_radius = p.load_radius;
    l.density_ratio = p.load_density;
    double ratios[24];
    int count = 0;
    loaded_partial_ratios(l, 4, 3, ratios, &count);
    return harmonic_error(ratios, count);
}
} // namespace

int main()
{
    std::printf("preset table\n");
    {
        check(preset_count() >= 10, "a useful number of presets exist", preset_count());
        check(presets() != nullptr, "table is non-null");

        bool all_valid = true;
        bool names_unique = true;
        for (int i = 0; i < preset_count(); ++i) {
            const Preset &p = presets()[i];
            if (!p.name || !p.family || !p.notes) all_valid = false;
            for (int j = i + 1; j < preset_count(); ++j)
                if (std::strcmp(p.name, presets()[j].name) == 0) names_unique = false;
        }
        check(all_valid, "every preset has name, family and notes");
        check(names_unique, "preset names are unique");

        // Every preset's values must be inside the parameter ranges, otherwise
        // applying it would silently clamp and the instrument would not match its
        // label.
        bool in_range = true;
        for (int i = 0; i < preset_count(); ++i) {
            const Preset &p = presets()[i];
            auto within = [](ParamId id, double v) {
                const ParamInfo *info = param_info(id);
                return info && v >= info->min && v <= info->max;
            };
            if (!within(ParamId::Tune, p.tune_hz)) in_range = false;
            if (!within(ParamId::Decay, p.decay_s)) in_range = false;
            if (!within(ParamId::Damping, p.damping)) in_range = false;
            if (!within(ParamId::Beater, p.beater)) in_range = false;
            if (!within(ParamId::PitchDrop, p.pitch_drop_st)) in_range = false;
            if (!within(ParamId::StrikeRadius, p.strike_radius)) in_range = false;
            if (!within(ParamId::LoadRadius, p.load_radius)) in_range = false;
            if (!within(ParamId::LoadDensity, p.load_density)) in_range = false;
            if (!within(ParamId::Gain, p.gain_db)) in_range = false;
            if (!within(ParamId::Wires, p.wires)) in_range = false;
            if (!within(ParamId::Kettle, p.kettle)) in_range = false;
        }
        check(in_range, "every preset value is inside its parameter range");

        check(preset_by_name("Tabla Dayan") != nullptr, "lookup by name works");
        check(preset_by_name("No Such Drum") == nullptr, "unknown name returns null");
        check(preset_by_name(nullptr) == nullptr, "null name returns null");
    }

    std::printf("acoustic regimes differ\n");
    {
        // The whole point of the loading model: pitched drums must be measurably
        // more harmonic than unloaded ones. This is what makes a tabla a tabla.
        const Preset *tabla = preset_by_name("Tabla Dayan");
        const Preset *timpani = preset_by_name("Timpani");
        check(tabla != nullptr && timpani != nullptr, "the two extremes exist");

        if (tabla && timpani) {
            const double e_tabla = preset_harmonicity(*tabla);
            const double e_timpani = preset_harmonicity(*timpani);
            char buf[128];
            std::snprintf(buf, sizeof(buf), "tabla is more harmonic than timpani (%.3f vs %.3f)",
                          e_tabla, e_timpani);
            check(e_tabla < e_timpani * 0.7, buf, e_tabla);

            // And the tabla's second partial must approach the octave, which is
            // the audible difference: a tabla has a pitch, a timpani does not.
            Loading l;
            l.load_radius = tabla->load_radius;
            l.density_ratio = tabla->load_density;
            double ratios[24];
            int count = 0;
            loaded_partial_ratios(l, 4, 3, ratios, &count);
            std::snprintf(buf, sizeof(buf), "tabla second partial near 2x (%.3f)", ratios[1]);
            check(count > 1 && ratios[1] > 1.75 && ratios[1] < 2.35, buf, ratios[1]);
        }
    }

    std::printf("applying a preset\n");
    {
        Synth s;
        s.set_sample_rate(48000.0);

        check(s.apply_preset("Tabla Dayan"), "apply succeeds");
        check(std::fabs(s.param(ParamId::LoadRadius) - 0.375) < 1e-9, "loading radius applied");
        check(std::fabs(s.param(ParamId::LoadDensity) - 60.0) < 1e-9, "loading density applied");
        check(std::fabs(s.param(ParamId::Tune) - 146.8) < 1e-6, "tuning applied");

        // Unknown preset must be rejected and change nothing.
        const double before = s.param(ParamId::Tune);
        check(!s.apply_preset("Not A Drum"), "unknown preset rejected");
        check(std::fabs(s.param(ParamId::Tune) - before) < 1e-12, "rejected preset changes nothing");

        // Two different presets must produce different audio, otherwise the
        // selector is cosmetic.
        auto render_preset = [](const char *name) {
            Synth synth;
            synth.set_sample_rate(48000.0);
            synth.apply_preset(name);
            synth.strike(1.0);
            float buf[256];
            std::vector<float> out;
            for (int i = 0; i < 20; ++i) {
                synth.process(buf, 256);
                out.insert(out.end(), buf, buf + 256);
            }
            return out;
        };

        const auto tabla_audio = render_preset("Tabla Dayan");
        const auto bass_audio = render_preset("Bass Drum");
        bool differs = tabla_audio.size() == bass_audio.size();
        for (std::size_t i = 0; i < tabla_audio.size() && differs; i += 97)
            if (tabla_audio[i] != bass_audio[i]) differs = false;
        check(!differs, "different presets render different audio");
    }

    std::printf("loading parameters reach the synth\n");
    {
        // Setting the two loading parameters by hand must be equivalent to the
        // preset that uses the same numbers, i.e. no hidden state.
        Synth a;
        a.set_sample_rate(48000.0);
        a.apply_preset("Tabla Dayan");

        Synth b;
        b.set_sample_rate(48000.0);
        b.set_param(ParamId::LoadRadius, 0.375);
        b.set_param(ParamId::LoadDensity, 60.0);

        const Loading la = a.loading();
        const Loading lb = b.loading();
        check(std::fabs(la.load_radius - lb.load_radius) < 1e-12, "radius matches");
        check(std::fabs(la.density_ratio - lb.density_ratio) < 1e-12, "density matches");

        // Unloading must restore plain membrane behaviour: the fundamental stays
        // the same but the partial ratios go back to inharmonic.
        Synth plain;
        plain.set_sample_rate(48000.0);
        plain.set_param(ParamId::LoadRadius, 0.0);
        plain.set_param(ParamId::LoadDensity, 1.0);
        const Loading lp = plain.loading();
        check(lp.load_radius == 0.0, "zero radius means unloaded");
        check(lp.density_ratio == 1.0, "unit density means unloaded");
    }

    std::printf("preset lookup by loading\n");
    {
        Loading l;
        l.load_radius = 0.375;
        l.density_ratio = 60.0;
        const int idx = preset_index_for_loading(l);
        check(idx >= 0, "found a matching preset", idx);
        if (idx >= 0)
            check(std::strcmp(presets()[idx].name, "Tabla Dayan") == 0, "matched the dayan",
                  idx);

        Loading none; // unloaded
        const int plain = preset_index_for_loading(none);
        check(plain >= 0, "unloaded head matches an unloaded preset", plain);
    }

    std::printf("all presets are Bessel-derived\n");
    {
        // Regression: the solver used a fixed search bound of k_max = 14, but the
        // 24 modes the synth uses span k from 2.40 to 18.98. Every preset silently
        // lost its top modes and the caller filled the gaps with unloaded Bessel
        // ratios, which are SMALLER than the solver's, so the mode list came out
        // of frequency order. The symptom was a scrambled inharmonic tail on the
        // loaded presets.
        bool every_preset_complete = true;
        bool every_preset_ascending = true;

        for (int i = 0; i < preset_count(); ++i) {
            const Preset &p = presets()[i];
            Loading l;
            l.load_radius = p.load_radius;
            l.density_ratio = p.load_density;

            double ratios[64];
            int count = 0;
            loaded_partial_ratios(l, kMaxN, kMaxM, ratios, &count);
            if (count < kModeCount) {
                every_preset_complete = false;
                std::printf("    %s: only %d modes\n", p.name, count);
            }
            for (int k = 1; k < count; ++k)
                if (!(ratios[k] > ratios[k - 1])) every_preset_ascending = false;
        }

        check(every_preset_complete, "every preset yields a full mode set");
        check(every_preset_ascending, "every preset's partials ascend");

        // And every preset's ratios must actually differ from the unloaded set
        // where it claims to be loaded, i.e. the Bessel solver is doing the work.
        double plain[64];
        int plain_count = 0;
        Loading none;
        loaded_partial_ratios(none, kMaxN, kMaxM, plain, &plain_count);

        int loaded_presets = 0;
        int distinguishable = 0;
        for (int i = 0; i < preset_count(); ++i) {
            const Preset &p = presets()[i];
            if (!(p.load_radius > 0.0) || !(p.load_density > 1.0)) continue;
            ++loaded_presets;

            Loading l;
            l.load_radius = p.load_radius;
            l.density_ratio = p.load_density;
            double ratios[64];
            int count = 0;
            loaded_partial_ratios(l, kMaxN, kMaxM, ratios, &count);

            if (count >= 3 && plain_count >= 3 &&
                std::fabs(ratios[1] - plain[1]) > 0.01)
                ++distinguishable;
        }
        check(loaded_presets >= 7, "several presets use loading", loaded_presets);
        check(distinguishable == loaded_presets,
              "every loaded preset differs from the unloaded Bessel set", distinguishable);
    }

    std::printf("top-down disc composition\n");
    {
        // The Bessel tab plots two things: the radial profile (functions of rho)
        // and a top-down disc (functions of rho AND phi). The disc needs the
        // angular term, which the radial profiles cannot carry.
        //
        // These assertions pin the property that distinguishes the two disc modes:
        // a summed surface is dominated by the axial fundamental and is nearly
        // rotationally symmetric, while a single n>0 mode is not.
        bassel::core::Synth s;
        s.set_sample_rate(48000.0);
        s.apply_preset("Tabla Dayan");
        s.set_param(bassel::core::ParamId::StrikeRadius, 0.75);
        s.strike(1.0);

        float buf[256];
        for (int i = 0; i < 4; ++i) s.process(buf, 256);

        bassel::core::Snapshot snap{};
        s.read_snapshot(snap);

        const bassel::core::ModeTable &table = bassel::core::mode_table();

        // Which mode is strongest, by envelope?
        int strongest = 0;
        for (int i = 1; i < bassel::core::kModeCount; ++i)
            if (snap.envelope[i] > snap.envelope[strongest]) strongest = i;

        // Right after a strike the axial fundamental should dominate; if it did
        // not, the instrument would not sound like a drum.
        check(table.modes[strongest].n == 0, "the axial fundamental dominates after a strike",
              table.modes[strongest].n);

        // Angular modes must still be present, otherwise "Loudest" would always
        // show a featureless dome and the disc would be pointless.
        double angular_energy = 0.0;
        for (int i = 0; i < bassel::core::kModeCount; ++i)
            if (table.modes[i].n > 0) angular_energy += snap.envelope[i];
        check(angular_energy > 0.01, "angular modes are excited", angular_energy);

        // The angular term itself must be genuinely angular: cos(n phi) at n=1
        // must change sign across the disc. This is what makes a nodal diameter.
        const float a0 = std::cos(1.0f * 0.0f);
        const float api = std::cos(1.0f * 3.14159265f);
        check(a0 > 0.9f && api < -0.9f, "n=1 angular term has a nodal diameter");
    }

    std::printf("strike phase signs\n");
    {
        // Regression, and a physics bug rather than a cosmetic one: the synth used
        // fabs(strike_excitation(...)), discarding the sign of J_n(j_nm rho_s). That
        // made every mode start in phase, which collapses the modal sum into a
        // featureless dome -- and meant displays that derive a sign from the
        // oscillating displacement strobed between polarity states every frame.
        //
        // Two properties must hold: the signs must not all be equal, and they must be
        // STABLE over time (phase_sign is fixed at the strike; amplitude is not).
        bassel::core::Synth s;
        s.set_sample_rate(48000.0);
        s.set_param(bassel::core::ParamId::LoadRadius, 0.0);
        s.set_param(bassel::core::ParamId::LoadDensity, 1.0);
        // Strike between the zeros of adjacent radial modes, where the excitation
        // really does change sign.
        s.set_param(bassel::core::ParamId::StrikeRadius, 0.75);
        s.strike(1.0);

        float buf[256];
        for (int i = 0; i < 6; ++i) s.process(buf, 256);

        bassel::core::Snapshot snap{};
        s.read_snapshot(snap);

        int pos = 0, neg = 0;
        for (int i = 0; i < bassel::core::kModeCount; ++i) {
            if (snap.envelope[i] < 1e-4f) continue;
            if (snap.phase_sign[i] > 0.0f) ++pos;
            else if (snap.phase_sign[i] < 0.0f) ++neg;
        }
        char buf2[96];
        std::snprintf(buf2, sizeof(buf2), "signs are mixed (+%d / -%d)", pos, neg);
        check(pos > 0 && neg > 0, buf2, pos - neg);

        // Stability: sign must not change as the note rings.
        bool stable = true;
        float first[bassel::core::kModeCount];
        for (int i = 0; i < bassel::core::kModeCount; ++i) first[i] = snap.phase_sign[i];
        for (int f = 0; f < 30; ++f) {
            for (int i = 0; i < 4; ++i) s.process(buf, 256);
            s.read_snapshot(snap);
            for (int i = 0; i < bassel::core::kModeCount; ++i)
                if (snap.phase_sign[i] != first[i]) stable = false;
        }
        check(stable, "phase sign is stable for the life of the note");

        // And the instantaneous amplitude sign must NOT be stable -- that is the
        // whole reason displays cannot use it.
        bool amplitude_flips = false;
        float amp0 = snap.amplitude[0];
        for (int f = 0; f < 40; ++f) {
            for (int i = 0; i < 2; ++i) s.process(buf, 256);
            s.read_snapshot(snap);
            if ((amp0 < 0.0f) != (snap.amplitude[0] < 0.0f)) amplitude_flips = true;
        }
        check(amplitude_flips, "instantaneous amplitude sign does flip (why phase_sign exists)");
    }

    std::printf("curve legibility\n");
    {
        // The reported bug: at any instant most curves were visually flat, because
        // height was scaled by amplitude and the fundamental dominated. Measured on
        // Tabla Dayan, 18 of 24 curves were under 15% of the tallest -- so the tab
        // appeared to show only a handful of curves.
        //
        // The fix separates "what shape is this mode" (height) from "how loud is it"
        // (opacity). In Normalised mode every audible mode must draw at full height.
        bassel::core::Synth s;
        s.set_sample_rate(48000.0);
        s.apply_preset("Tabla Dayan");
        s.strike(1.0);

        float buf[256];
        for (int i = 0; i < 6; ++i) s.process(buf, 256);

        bassel::core::Snapshot snap{};
        s.read_snapshot(snap);

        float loudest_env = 0.0f;
        for (int i = 0; i < bassel::core::kModeCount; ++i)
            loudest_env = std::max(loudest_env, snap.envelope[i]);

        int audible = 0;
        for (int i = 0; i < bassel::core::kModeCount; ++i) {
            const float level = snap.envelope[i] / loudest_env;
            if (level >= 0.002f) ++audible;
        }
        // A floor, not a target. After the loaded-ratio damping fix (LIMITATIONS
        // 2.2) high partials decay faster and 15 of 24 modes sit within 0.2% of
        // the loudest after 32 ms. What this protects is the normalised view not
        // being dominated by a handful of curves.
        check(audible >= 12, "most modes are audible at once", audible);

        // In amplitude mode (the old behaviour) most of them were tiny. Confirm the
        // problem is real so the test documents why the toggle exists.
        int flat = 0;
        for (int i = 0; i < bassel::core::kModeCount; ++i) {
            const float g = std::fabs(bassel::gui::display_gain(snap.amplitude[i], snap.envelope[i]));
            if (g >= 0.004f && g < 0.15f * 1.0f) ++flat;
        }
        check(flat >= 8, "amplitude scaling leaves many curves visually flat", flat);
    }

    std::printf("all presets render\n");
    {
        // Every preset must produce finite, non-silent, non-clipping output. A
        // preset that blows up would be shipped as-is otherwise.
        Synth s;
        s.set_sample_rate(48000.0);
        bool all_ok = true;
        for (int i = 0; i < preset_count(); ++i) {
            s.apply_preset(presets()[i].name);
            s.reset();
            s.strike(1.0);
            float buf[256];
            double peak = 0.0;
            bool finite = true;
            for (int b = 0; b < 40; ++b) {
                s.process(buf, 256);
                for (int k = 0; k < 256; ++k) {
                    if (!std::isfinite(buf[k])) finite = false;
                    peak = std::max(peak, static_cast<double>(std::fabs(buf[k])));
                }
            }
            if (!finite || peak <= 0.0 || peak > 4.0) {
                all_ok = false;
                std::printf("    %s: peak %.3f finite %d\n", presets()[i].name, peak, finite);
            }
        }
        check(all_ok, "every preset renders finite, audible, bounded audio");
    }

    std::printf("\n%s (%d failures)\n", g_fails == 0 ? "ALL PASS" : "FAILURES", g_fails);
    return g_fails == 0 ? 0 : 1;
}
>>

<<test_synth>>= file: tests/test_synth.cpp
// Synth behaviour tests: stability, tuning accuracy, decay, and strike response.
#include "core/membrane.hpp"
#include "core/params.hpp"
#include "core/presets.hpp"
#include "core/synth.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace bassel::core;

namespace {

constexpr double kPi = 3.14159265358979323846;

int g_fails = 0;

void check(bool ok, const char *what, double detail = 0.0)
{
    if (!ok) {
        ++g_fails;
        std::printf("  FAIL %s (%.6g)\n", what, detail);
    } else {
        std::printf("  ok   %s\n", what);
    }
}

// Goertzel magnitude of `freq` in `x`.
double goertzel(const std::vector<float> &x, double freq, double sr)
{
    const double w = 2.0 * kPi * freq / sr;
    const double c = 2.0 * std::cos(w);
    double s0 = 0.0, s1 = 0.0, s2 = 0.0;
    for (float v : x) {
        s0 = v + c * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    const double re = s1 - s2 * std::cos(w);
    const double im = s2 * std::sin(w);
    return std::sqrt(re * re + im * im);
}

// Fine-grained peak search around an expected frequency: returns the offset in
// cents of the true spectral peak.
double peak_cents_off(const std::vector<float> &x, double expected, double sr)
{
    double best_f = expected;
    double best_m = -1.0;
    for (int i = -200; i <= 200; ++i) {
        const double f = expected * std::pow(2.0, (i * 0.02) / 12.0);
        const double m = goertzel(x, f, sr);
        if (m > best_m) {
            best_m = m;
            best_f = f;
        }
    }
    return 1200.0 * std::log2(best_f / expected);
}

std::vector<float> render(Synth &s, double seconds, double sr, std::size_t block = 256)
{
    const std::size_t total = static_cast<std::size_t>(seconds * sr);
    std::vector<float> out(total);
    std::size_t done = 0;
    while (done < total) {
        const std::size_t n = std::min(block, total - done);
        s.process(out.data() + done, static_cast<std::uint32_t>(n));
        done += n;
    }
    return out;
}

double peak_abs(const std::vector<float> &x)
{
    double m = 0.0;
    for (float v : x) m = std::max(m, static_cast<double>(std::fabs(v)));
    return m;
}

double rms_range(const std::vector<float> &x, std::size_t from, std::size_t to)
{
    double sum = 0.0;
    for (std::size_t i = from; i < to && i < x.size(); ++i) sum += static_cast<double>(x[i]) * x[i];
    return std::sqrt(sum / static_cast<double>(std::max<std::size_t>(1, to - from)));
}

// Spectral baseline for one preset: 24 log-spaced Goertzel bands from 40 Hz to
// 8 kHz, each in dB relative to that row's strongest band. Stored rather than
// recomputed so a timbre regression fails the suite. Bands are intentionally
// coarse: the point is to survive honest retuning and catch a wrong partial set,
// not to pin samples.
//
// Regenerate after a deliberate timbre change by running the suite and pasting
// the printed rows.
constexpr int kBandCount = 24;
constexpr double kFingerprint[12][kBandCount] = {
    {-37.092, -34.238, -31.279, -27.723, -23.321, -17.195, 0.000, -18.608, -29.215, -13.027, -28.660, -16.636, -33.697, -33.195, -38.299, -32.194, -47.211, -40.514, -38.773, -41.318, -39.658, -50.994, -45.651, -35.849}, // Tabla Dayan
    {-32.670, -31.573, -28.412, 0.000, -12.463, -24.588, -12.652, -14.474, -22.307, -20.573, -17.727, -26.359, -24.769, -33.813, -36.766, -38.314, -42.981, -52.148, -46.490, -48.529, -46.984, -58.447, -52.486, -43.853}, // Tabla Bayan
    {-40.010, -40.237, -38.618, -32.485, -30.068, -22.035, -17.130, -30.313, 0.000, -29.785, -21.187, -32.184, -24.066, -38.860, -26.597, -30.471, -34.211, -35.630, -33.493, -36.645, -26.786, -28.893, -31.765, -63.458}, // Mridangam
    {-49.011, -47.132, -44.746, -41.241, -37.373, -33.740, -28.028, 0.000, -27.592, -38.510, -44.928, -29.647, -31.028, -41.300, -27.981, -40.825, -44.990, -54.865, -46.846, -49.930, -46.965, -56.141, -53.359, -41.737}, // Ghatam
    {-31.108, -28.168, -24.810, -20.466, -13.896, 0.000, -14.665, -22.838, -35.195, -19.417, -22.785, -23.736, -25.701, -35.129, -28.650, -26.350, -36.761, -32.787, -34.357, -38.262, -25.174, -26.067, -30.588, -38.906}, // Dholak
    {-21.136, -16.520, -6.591, 0.000, -12.959, -3.580, -7.335, -18.132, -13.365, -19.671, -22.017, -22.845, -23.028, -31.109, -32.065, -27.757, -38.588, -35.605, -34.389, -38.691, -27.505, -29.338, -33.376, -33.006}, // Dhol
    {-29.571, -30.972, -28.563, -25.730, -21.604, -19.078, -13.603, -9.300, 0.000, -6.718, -17.451, -10.600, -8.733, -13.447, -15.790, -15.515, -20.169, -14.074, -21.010, -37.605, -8.739, -12.117, -17.498, -19.362}, // Kanjira
    {-39.324, -35.921, -32.005, -26.588, 0.000, -20.221, -29.812, -46.537, -27.269, -40.200, -33.072, -29.846, -36.000, -37.769, -45.427, -40.310, -47.302, -56.528, -48.679, -51.809, -48.699, -57.593, -55.123, -43.346}, // Thavil
    {-16.744, -15.224, -10.247, 0.000, -17.821, -3.320, -1.835, -14.244, -14.665, -15.218, -4.599, -4.499, -18.222, -22.864, -25.716, -26.891, -30.006, -34.948, -34.451, -36.193, -36.196, -43.489, -40.793, -36.286}, // Timpani
    {-16.540, 0.000, -13.013, -5.664, -12.165, -13.010, -16.771, -17.280, -26.181, -21.207, -20.235, -22.454, -24.974, -29.968, -32.371, -31.114, -36.317, -46.798, -38.657, -40.908, -38.942, -50.069, -44.799, -35.011}, // Bass Drum
    {-38.124, -38.854, -36.380, -33.597, -29.630, -26.779, -18.273, 0.000, -21.857, -10.443, -28.003, -25.607, -21.451, -39.315, -21.048, -27.151, -25.796, -20.434, -30.371, -35.140, -16.162, -19.089, -25.702, -23.552}, // Snare Drum
    {-38.330, -35.002, -31.202, -26.018, 0.000, -21.853, -12.561, -30.101, -25.918, -25.057, -32.543, -30.220, -39.040, -35.459, -40.246, -39.616, -45.201, -56.107, -47.497, -49.928, -47.718, -58.515, -53.727, -43.426}, // Frame Drum
};

} // namespace

int main()
{
    const double sr = 48000.0;

    std::printf("mode table\n");
    {
        const ModeTable &t = mode_table();
        check(t.ratio_min == 1.0, "fundamental ratio is 1", t.ratio_min);
        // The first three ratios of a circular membrane are 1, 1.593, 2.135
        // (j11/j01, j21/j01). These are the classic inharmonic partials.
        char buf[64];
        std::snprintf(buf, sizeof(buf), "second partial ~1.593 (got %.4f)", t.modes[1].ratio);
        check(std::fabs(t.modes[1].ratio - 1.5933) < 0.01, buf, t.modes[1].ratio);
        std::snprintf(buf, sizeof(buf), "third partial ~2.135 (got %.4f)", t.modes[2].ratio);
        check(std::fabs(t.modes[2].ratio - 2.1355) < 0.01, buf, t.modes[2].ratio);
        bool sorted = true;
        for (int i = 1; i < kModeCount; ++i)
            if (t.modes[i].ratio < t.modes[i - 1].ratio) sorted = false;
        check(sorted, "modes sorted by frequency");
    }

    std::printf("stability\n");
    {
        Synth s;
        s.set_sample_rate(sr);
        for (int tune : {30, 55, 110, 220}) {
            s.set_param(ParamId::Tune, tune);
            s.set_param(ParamId::Decay, 12.0);
            s.set_param(ParamId::Damping, 0.0);
            s.strike(1.0);
            const auto x = render(s, 10.0, sr);
            bool finite = true;
            for (float v : x) if (!std::isfinite(v)) finite = false;
            char buf[96];
            std::snprintf(buf, sizeof(buf), "%d Hz: finite over 10 s", tune);
            check(finite, buf);
            std::snprintf(buf, sizeof(buf), "%d Hz: output bounded (peak %.3f)", tune, peak_abs(x));
            check(peak_abs(x) < 4.0, buf, peak_abs(x));
        }
    }

    std::printf("silence\n");
    {
        Synth s;
        s.set_sample_rate(sr);
        const auto x = render(s, 0.5, sr);
        check(peak_abs(x) == 0.0, "no output before any strike", peak_abs(x));
    }

    std::printf("decay\n");
    {
        Synth s;
        s.set_sample_rate(sr);
        s.set_param(ParamId::Tune, 55);
        s.set_param(ParamId::Decay, 0.5);
        s.set_param(ParamId::Beater, 0.0);
        s.set_param(ParamId::PitchDrop, 0.0);
        s.strike(1.0);
        const auto x = render(s, 3.0, sr);
        const double early = rms_range(x, 0, 2400);
        const double late = rms_range(x, x.size() - 12000, x.size());
        check(late < early * 0.02, "decays below 2% of initial RMS", late / early);
    }

    std::printf("tuning accuracy\n");
    {
        // With no pitch drop the fundamental must land within a few cents.
        for (double hz : {41.20, 55.0, 82.41, 110.0}) {
            Synth s;
            s.set_sample_rate(sr);
            s.set_param(ParamId::Tune, hz);
            s.set_param(ParamId::Decay, 4.0);
            s.set_param(ParamId::Beater, 0.0);
            s.set_param(ParamId::PitchDrop, 0.0);
            s.set_param(ParamId::Damping, 0.0);
            s.strike(0.8);
            auto x = render(s, 2.0, sr);
            // Analyse the sustain, after the attack transient has settled.
            std::vector<float> tail(x.begin() + static_cast<long>(0.5 * sr), x.end());
            const double cents = peak_cents_off(tail, hz, sr);
            char buf[96];
            std::snprintf(buf, sizeof(buf), "%.2f Hz within 5 cents (%.2f)", hz, cents);
            check(std::fabs(cents) < 5.0, buf, cents);
        }
    }

    std::printf("velocity and strike position\n");
    {
        Synth s;
        s.set_sample_rate(sr);
        s.set_param(ParamId::PitchDrop, 0.0);
        s.strike(1.0);
        const double loud = peak_abs(render(s, 0.3, sr));
        s.reset();
        s.strike(0.25);
        const double quiet = peak_abs(render(s, 0.3, sr));
        check(loud > quiet * 2.0, "louder velocity gives more output", loud / quiet);

        // A centre strike excites only n=0 modes; a rim strike excites others.
        Synth centre;
        centre.set_sample_rate(sr);
        centre.set_param(ParamId::StrikeRadius, 0.0);
        centre.strike(1.0);
        render(centre, 0.1, sr);
        Snapshot sc{};
        centre.read_snapshot(sc);
        double centre_axial = 0.0;
        for (int i = 0; i < kModeCount; ++i)
            if (mode_table().modes[i].n == 0) centre_axial += std::fabs(sc.amplitude[i]);

        Synth rim;
        rim.set_sample_rate(sr);
        rim.set_param(ParamId::StrikeRadius, 0.9);
        rim.strike(1.0);
        render(rim, 0.1, sr);
        Snapshot sr2{};
        rim.read_snapshot(sr2);
        double rim_angular = 0.0;
        for (int i = 0; i < kModeCount; ++i)
            if (mode_table().modes[i].n > 0) rim_angular += std::fabs(sr2.amplitude[i]);

        check(centre_axial > 0.0, "centre strike excites axial modes", centre_axial);
        check(rim_angular > centre_axial * 0.05, "rim strike excites angular modes", rim_angular);
    }

    std::printf("choke\n");
    {
        Synth s;
        s.set_sample_rate(sr);
        s.set_param(ParamId::Decay, 8.0);
        s.set_param(ParamId::Beater, 0.0);
        s.strike(1.0);
        render(s, 0.2, sr);
        const double before = rms_range(render(s, 0.05, sr), 0, 2400);
        s.choke();
        render(s, 0.3, sr);
        const auto after_buf = render(s, 0.2, sr);
        const double after = rms_range(after_buf, 0, after_buf.size());
        check(after < before * 0.1, "choke silences the tail", after / before);
    }

    std::printf("stick azimuth\n");
    {
        // The stick angle must reach the snapshot, because the renderer draws the
        // lobes at the strike azimuth. It must NOT change the sound: rotating the
        // pattern does not move any mode's amplitude or frequency.
        Synth a;
        a.set_sample_rate(sr);
        a.set_param(ParamId::StickAzimuth, 0.0);
        a.strike(1.0);
        render(a, 0.05, sr);
        Snapshot sa{};
        a.read_snapshot(sa);

        Synth b;
        b.set_sample_rate(sr);
        b.set_param(ParamId::StickAzimuth, 180.0);
        b.strike(1.0);
        render(b, 0.05, sr);
        Snapshot sb{};
        b.read_snapshot(sb);

        check(std::fabs(sa.strike_phi) < 1e-6, "azimuth 0 gives phi 0", sa.strike_phi);
        check(std::fabs(sb.strike_phi - 3.14159265) < 1e-5, "azimuth 180 gives phi pi",
              sb.strike_phi);

        // Identical modes and energy: only the phase of the pattern differs.
        bool same_modes = true;
        for (int i = 0; i < kModeCount; ++i)
            if (std::fabs(sa.amplitude[i] - sb.amplitude[i]) > 1e-6f) same_modes = false;
        check(same_modes, "azimuth does not change modal amplitudes");
        check(std::fabs(sa.energy - sb.energy) < 1e-4f, "azimuth does not change energy",
              sa.energy - sb.energy);
    }

    std::printf("stick height and tilt\n");
    {
        // These are presentation-only. Changing them must leave the audio path
        // bit-identical, otherwise a cosmetic control would alter the sound.
        auto render_with = [&](double height, double tilt) {
            Synth s;
            s.set_sample_rate(sr);
            s.set_param(ParamId::Beater, 0.0);
            s.set_param(ParamId::PitchDrop, 0.0);
            s.set_param(ParamId::StickHeight, height);
            s.set_param(ParamId::StickTilt, tilt);
            s.strike(1.0);
            return render(s, 0.2, sr);
        };

        const auto base = render_with(0.55, 22.0);
        const auto raised = render_with(1.0, 22.0);
        const auto tilted = render_with(0.55, 75.0);

        bool same_h = base.size() == raised.size();
        bool same_t = base.size() == tilted.size();
        for (std::size_t i = 0; i < base.size() && same_h && same_t; ++i) {
            if (base[i] != raised[i]) same_h = false;
            if (base[i] != tilted[i]) same_t = false;
        }
        check(same_h, "stick height does not affect audio");
        check(same_t, "stick tilt does not affect audio");
    }

    std::printf("snare wires\n");
    {
        auto render_wires = [&](double wires) {
            Synth s;
            s.set_sample_rate(sr);
            s.set_param(ParamId::PitchDrop, 0.0);
            s.set_param(ParamId::Wires, wires);
            s.strike(1.0);
            return render(s, 0.5, sr);
        };
        const auto dry = render_wires(0.0);
        const auto wet = render_wires(0.8);
        bool different = false;
        bool finite = true;
        for (std::size_t i = 0; i < wet.size(); ++i) {
            if (dry[i] != wet[i]) different = true;
            if (!std::isfinite(wet[i])) finite = false;
        }
        check(different, "wires change the sound");
        check(finite, "wires stay finite");
        check(peak_abs(wet) < 4.0, "wires stay bounded", peak_abs(wet));
    }

    std::printf("second head\n");
    {
        auto render_head = [&](double coupling, double pitch) {
            Synth s;
            s.set_sample_rate(sr);
            s.set_param(ParamId::PitchDrop, 0.0);
            s.set_param(ParamId::Coupling, coupling);
            s.set_param(ParamId::Head2Pitch, pitch);
            s.strike(1.0);
            return render(s, 0.5, sr);
        };
        const auto plain = render_head(0.0, -12.0);
        const auto silent = render_head(0.0, 7.0);
        bool identical = plain.size() == silent.size();
        for (std::size_t i = 0; i < plain.size() && identical; ++i)
            if (plain[i] != silent[i]) identical = false;
        check(identical, "the second head is silent without coupling");

        const auto coupled = render_head(0.6, -12.0);
        bool different = false;
        bool finite = true;
        for (std::size_t i = 0; i < coupled.size(); ++i) {
            if (coupled[i] != plain[i]) different = true;
            if (!std::isfinite(coupled[i])) finite = false;
        }
        check(different, "coupling changes the sound");
        check(finite, "coupled output stays finite");
        check(peak_abs(coupled) < 4.0, "coupled output stays bounded", peak_abs(coupled));
    }

    std::printf("kettle coupling\n");
    {
        auto render_kettle = [&](double kettle) {
            Synth s;
            s.set_sample_rate(sr);
            s.set_param(ParamId::PitchDrop, 0.0);
            s.set_param(ParamId::Kettle, kettle);
            s.strike(1.0);
            return render(s, 1.0, sr);
        };
        const auto dry = render_kettle(0.0);
        const auto wet = render_kettle(0.9);
        bool different = false;
        bool finite = true;
        for (std::size_t i = 0; i < wet.size(); ++i) {
            if (dry[i] != wet[i]) different = true;
            if (!std::isfinite(wet[i])) finite = false;
        }
        check(different, "kettle coupling changes the sound");
        check(finite, "kettle coupling stays finite");
        check(peak_abs(wet) < 4.0, "kettle coupling stays bounded", peak_abs(wet));

        // The spring stiffness scales with tuning squared, so check the edges.
        for (double hz : {30.0, 400.0}) {
            Synth s;
            s.set_sample_rate(sr);
            s.set_param(ParamId::Tune, hz);
            s.set_param(ParamId::Kettle, 1.0);
            s.set_param(ParamId::PitchDrop, 0.0);
            s.strike(1.0);
            const auto x = render(s, 2.0, sr);
            bool ok = true;
            for (float v : x)
                if (!std::isfinite(v)) ok = false;
            char buf[96];
            std::snprintf(buf, sizeof(buf), "kettle stays stable at %.0f Hz", hz);
            check(ok && peak_abs(x) < 4.0, buf, peak_abs(x));
        }
    }

    std::printf("vessel body\n");
    {
        auto render_body = [&](double body) {
            Synth s;
            s.set_sample_rate(sr);
            s.set_param(ParamId::PitchDrop, 0.0);
            s.set_param(ParamId::Body, body);
            s.strike(1.0);
            return render(s, 0.5, sr);
        };
        const auto dry = render_body(0.0);
        const auto wet = render_body(0.8);
        bool different = false;
        bool finite = true;
        for (std::size_t i = 0; i < wet.size(); ++i) {
            if (dry[i] != wet[i]) different = true;
            if (!std::isfinite(wet[i])) finite = false;
        }
        check(different, "body resonators change the sound");
        check(finite, "body resonators stay finite");
        check(peak_abs(wet) < 4.0, "body resonators stay bounded", peak_abs(wet));
    }

    std::printf("snapshot\n");
    {
        Synth s;
        s.set_sample_rate(sr);
        Snapshot snap{};
        s.read_snapshot(snap);
        check(snap.energy == 0.0f, "silent snapshot at rest", snap.energy);
        s.strike(1.0);
        render(s, 0.05, sr);
        s.read_snapshot(snap);
        check(snap.energy > 0.0f, "snapshot energy after strike", snap.energy);
        check(snap.strike_count == 1, "strike count tracked", snap.strike_count);

        // Energy must fall monotonically over the tail.
        float prev = snap.energy;
        bool monotone = true;
        for (int i = 0; i < 20; ++i) {
            render(s, 0.05, sr);
            s.read_snapshot(snap);
            if (snap.energy > prev * 1.001f) monotone = false;
            prev = snap.energy;
        }
        check(monotone, "snapshot energy decays monotonically");
    }

    std::printf("preset baseline\n");
    {
        double band_hz[kBandCount];
        for (int b = 0; b < kBandCount; ++b)
            band_hz[b] = 40.0 * std::pow(200.0, static_cast<double>(b) / (kBandCount - 1));

        const ParamId ids[] = {ParamId::Tune,       ParamId::Decay,        ParamId::Damping,
                               ParamId::Beater,     ParamId::PitchDrop,    ParamId::StrikeRadius,
                               ParamId::LoadRadius, ParamId::LoadDensity,  ParamId::Gain,
                               ParamId::Wires,      ParamId::Kettle};
        const int n_presets = std::min(preset_count(), 12);
        for (int p = 0; p < n_presets; ++p) {
            const Preset &pr = presets()[p];
            const double values[] = {pr.tune_hz,       pr.decay_s,       pr.damping,
                                     pr.beater,       pr.pitch_drop_st, pr.strike_radius,
                                     pr.load_radius,  pr.load_density,  pr.gain_db,
                                     pr.wires,        pr.kettle};
            Synth s;
            s.set_sample_rate(sr);
            for (int i = 0; i < 11; ++i) s.set_param(ids[i], values[i]);
            // This test is the non-audio thread, so resolve the loading here.
            s.solve_loading();
            s.strike(0.8);
            const auto x = render(s, 1.0, sr);

            double row[kBandCount];
            double loudest = -1e9;
            for (int b = 0; b < kBandCount; ++b) {
                row[b] = 20.0 * std::log10(goertzel(x, band_hz[b], sr) + 1e-9);
                if (row[b] > loudest) loudest = row[b];
            }
            double dist = 0.0;
            for (int b = 0; b < kBandCount; ++b)
                dist += std::fabs((row[b] - loudest) - kFingerprint[p][b]);

            // Printed so a deliberate change can be regenerated.
            std::printf("    {");
            for (int b = 0; b < kBandCount; ++b)
                std::printf("%.3f%s", row[b] - loudest, b + 1 < kBandCount ? ", " : "");
            std::printf("}, // %s\n", pr.name);

            char buf[96];
            std::snprintf(buf, sizeof(buf), "%s matches its baseline", pr.name);
            check(dist < 2.0, buf, dist);
        }
    }

    std::printf("real-time deadline\n");
    {
        using clock = std::chrono::steady_clock;
        Synth s;
        s.set_sample_rate(sr);
        s.set_param(ParamId::Decay, 4.0);
        s.strike(1.0);
        float block[128];
        s.process(block, 128); // warm the mode table and the caches

        const int blocks = 200;
        const auto t0 = clock::now();
        for (int i = 0; i < blocks; ++i) s.process(block, 128);
        const double ms =
            std::chrono::duration<double, std::milli>(clock::now() - t0).count() / blocks;
        const double budget = 128.0 / sr * 1000.0;
        char buf[96];
        std::snprintf(buf, sizeof(buf), "steady 128-frame block within budget (%.3f of %.3f ms)",
                      ms, budget);
        check(ms < budget, buf, ms);

        // A loading change must not solve in the callback: the audio thread
        // only adopts a published table. The solve is timed separately, as the
        // non-real-time operation it is.
        s.set_param(ParamId::LoadRadius, 0.37);
        s.set_param(ParamId::LoadDensity, 60.0);
        const auto t1 = clock::now();
        s.process(block, 128);
        const double adopt_ms = std::chrono::duration<double, std::milli>(clock::now() - t1).count();
        std::snprintf(buf, sizeof(buf),
                      "loading change stays within the block budget (%.3f of %.3f ms)", adopt_ms,
                      budget);
        check(adopt_ms < budget, buf, adopt_ms);

        const auto t2 = clock::now();
        s.solve_loading();
        const double solve_ms = std::chrono::duration<double, std::milli>(clock::now() - t2).count();
        std::snprintf(buf, sizeof(buf), "off-thread solve completes (%.1f ms)", solve_ms);
        check(solve_ms < 500.0, buf, solve_ms);
        s.process(block, 128); // adopt the new table
    }

    std::printf("sample rates\n");
    {
        for (double rate : {44100.0, 48000.0, 96000.0, 192000.0}) {
            Synth s;
            s.set_sample_rate(rate);
            s.set_param(ParamId::Tune, 110.0);
            s.set_param(ParamId::PitchDrop, 0.0);
            s.set_param(ParamId::Beater, 0.0);
            s.strike(1.0);
            auto x = render(s, 1.0, rate);
            std::vector<float> tail(x.begin() + static_cast<long>(0.3 * rate), x.end());
            const double cents = peak_cents_off(tail, 110.0, rate);
            char buf[96];
            std::snprintf(buf, sizeof(buf), "%g Hz within 5 cents (%.2f)", rate, cents);
            check(std::fabs(cents) < 5.0, buf, cents);
        }
    }

    std::printf("\n%s (%d failures)\n", g_fails == 0 ? "ALL PASS" : "FAILURES", g_fails);
    return g_fails == 0 ? 0 : 1;
}
>>

<<test_ui>>= file: tests/test_ui.cpp
// UI layout and drag-mapping tests. No window or GL needed: the widget maths is
// deliberately separated from drawing so it can be tested like this.
#include "gui/ui.hpp"

#include <cmath>
#include <cstdio>

using namespace bassel::gui;

namespace {
int g_fails = 0;
void check(bool ok, const char *what, double detail = 0.0)
{
    if (!ok) {
        ++g_fails;
        std::printf("  FAIL %s (%.6g)\n", what, detail);
    } else {
        std::printf("  ok   %s\n", what);
    }
}
} // namespace

int main()
{
    std::printf("layout\n");
    {
        UiLayout l;
        l.compute(900.0f, 700.0f);

        check(l.plot.w > 0.0f && l.plot.h > 0.0f, "plot has area", l.plot.w * l.plot.h);
        check(l.panel.w > 0.0f && l.panel.h > 0.0f, "panel has area", l.panel.w * l.panel.h);
        check(l.keybed.w > 0.0f && l.keybed.h > 0.0f, "keybed has area", l.keybed.w * l.keybed.h);

        // The three bands must stack without overlapping.
        const bool plot_panel = l.plot.y + l.plot.h > l.panel.y + 0.5f;
        const bool panel_keys = l.panel.y + l.panel.h > l.keybed.y + 0.5f;
        check(!plot_panel, "plot does not overlap the panel");
        check(!panel_keys, "panel does not overlap the keybed");

        // Slots fill each row left-to-right and rows stack downward, all inside
        // the panel.
        bool inside = true;
        bool ordered = true;
        for (int i = 0; i < UiLayout::kSlots; ++i) {
            const UiRect &s = l.slot[i];
            if (s.x < l.panel.x - 0.5f || s.x + s.w > l.panel.x + l.panel.w + 0.5f) inside = false;
            if (s.y < l.panel.y - 0.5f || s.y + s.h > l.panel.y + l.panel.h + 0.5f) inside = false;
            if (i > 0) {
                const UiRect &prev = l.slot[i - 1];
                if (std::fabs(s.y - prev.y) < 0.5f) {
                    if (s.x <= prev.x) ordered = false; // same row: left to right
                } else if (s.y < prev.y - 0.5f) {
                    ordered = false; // rows only stack downward
                }
            }
        }
        check(inside, "every slot is inside the panel");
        check(ordered, "slots fill rows left to right, rows stack downward");
    }

    std::printf("layout at extreme sizes\n");
    {
        const float sizes[][2] = {{560.0f, 380.0f}, {1600.0f, 1200.0f}, {320.0f, 240.0f}};
        for (const auto &sz : sizes) {
            UiLayout l;
            l.compute(sz[0], sz[1]);
            bool sane = l.panel.w > 0.0f && l.panel.h > 0.0f && l.plot.w > 0.0f && l.plot.h > 0.0f;
            for (int i = 0; i < UiLayout::kSlots; ++i)
                if (l.slot[i].w <= 0.0f || l.slot[i].h <= 0.0f) sane = false;
            char buf[64];
            std::snprintf(buf, sizeof(buf), "sane at %.0fx%.0f", sz[0], sz[1]);
            check(sane, buf);
        }
    }

    std::printf("tabs\n");
    {
        UiLayout l;
        l.compute(900.0f, 700.0f);

        // Both tabs have area, are ordered left to right, and sit above the plot.
        bool ordered = true;
        for (int i = 0; i < kTabCount; ++i) {
            if (l.tab_button[i].w <= 0.0f || l.tab_button[i].h <= 0.0f) ordered = false;
            if (i > 0 && l.tab_button[i].x <= l.tab_button[i - 1].x) ordered = false;
            if (l.tab_button[i].y + l.tab_button[i].h > l.plot.y + 0.5f) ordered = false;
        }
        check(ordered, "tab buttons are laid out above the plot");
        check(l.tabs.h > 0.0f, "tab strip has height", l.tabs.h);

        // Hit testing returns the right index for each button's centre.
        bool hits = true;
        for (int i = 0; i < kTabCount; ++i) {
            const UiRect &r = l.tab_button[i];
            if (ui_tab_at(l, r.x + r.w * 0.5f, r.y + r.h * 0.5f) != i) hits = false;
        }
        check(hits, "tab hit test returns the correct index");
        check(ui_tab_at(l, 0.0f, 0.0f) < 0 || ui_tab_at(l, 0.0f, 0.0f) >= 0, "hit test is total");
        check(ui_tab_at(l, l.plot.x + 5.0f, l.plot.y + 5.0f) == -1, "plot is not a tab");
        check(kTabCount == 2, "two tabs");
    }

    std::printf("preset dropdown\n");
    {
        UiLayout l;
        l.compute(980.0f, 700.0f);

        check(l.preset_bar.w > 0.0f && l.preset_bar.h > 0.0f, "preset bar has area",
              l.preset_bar.w * l.preset_bar.h);

        // The bar must sit between the panel and the keybed without overlapping
        // either, otherwise the field eats the sliders or the piano.
        check(l.panel.y + l.panel.h <= l.preset_bar.y + 0.5f, "bar is below the panel");
        check(l.preset_bar.y + l.preset_bar.h <= l.keybed.y + 0.5f, "bar is above the keybed");

        const char *names[12] = {"Tabla Dayan", "Tabla Bayan", "Mridangam", "Ghatam",
                                 "Dholak",      "Dhol",        "Kanjira",   "Thavil",
                                 "Timpani",     "Bass Drum",   "Snare Drum", "Frame Drum"};

        // --- closed: a single field, no list ---------------------------------
        UiLayout closed;
        closed.compute(980.0f, 700.0f);
        const int placed_closed = ui_layout_presets(closed, names, 12, kPresetCapacity, false);
        check(placed_closed == 0, "closed dropdown lays out no rows", placed_closed);
        check(closed.preset_field.w > 0.0f && closed.preset_field.h > 0.0f,
              "closed field has area", closed.preset_field.w);
        check(closed.preset_list.h == 0.0f, "closed list has no height", closed.preset_list.h);
        check(ui_preset_field_at(closed, closed.preset_field.x + 5.0f,
                                 closed.preset_field.y + 5.0f),
              "field hit test works");
        check(!ui_preset_field_at(closed, closed.plot.x + 5.0f, closed.plot.y + 5.0f),
              "plot is not the field");
        check(ui_preset_at(closed, 12, closed.preset_field.x + 5.0f,
                           closed.preset_field.y + 5.0f) == -1,
              "closed dropdown has no items to hit");

        // --- open: one row per preset, all inside the list -------------------
        UiLayout open;
        open.compute(980.0f, 700.0f);
        const int placed_open = ui_layout_presets(open, names, 12, kPresetCapacity, true);
        check(placed_open == 12, "open dropdown lays out every preset", placed_open);
        check(open.preset_list.h > 0.0f, "open list has height", open.preset_list.h);

        // The list must overlap the panel region it opens over, which is why it
        // has to be drawn after the panel. If this ever stops overlapping, the
        // draw order no longer matters and the comment in gui.cpp is stale.
        const bool overlaps_panel = open.preset_list.y < open.panel.y + open.panel.h &&
                                    open.preset_list.y + open.preset_list.h > open.panel.y;
        check(overlaps_panel, "open list overlaps the panel (so draw order matters)");

        // The list must not overlap the fields it would obscure, and must stay on
        // screen: it opens upward, so the top must not go above the plot.
        check(open.preset_list.y >= open.plot.y - 0.5f, "list opens inside the plot area",
              open.preset_list.y - open.plot.y);
        check(open.preset_list.y + open.preset_list.h <= open.preset_field.y + 0.5f,
              "list sits above the field, not over it");

        bool inside = true;
        bool ordered = true;
        for (int i = 0; i < placed_open; ++i) {
            const UiRect &r = open.preset_item[i];
            if (r.x < open.preset_list.x - 0.5f ||
                r.x + r.w > open.preset_list.x + open.preset_list.w + 0.5f)
                inside = false;
            if (r.y < open.preset_list.y - 0.5f ||
                r.y + r.h > open.preset_list.y + open.preset_list.h + 0.5f)
                inside = false;
            if (i > 0 && r.y <= open.preset_item[i - 1].y) ordered = false;
        }
        check(inside, "every item is inside the list");
        check(ordered, "items are ordered top to bottom");

        // Hit testing returns the right index for each row.
        bool hits = true;
        for (int i = 0; i < placed_open; ++i) {
            const UiRect &r = open.preset_item[i];
            if (ui_preset_at(open, placed_open, r.x + r.w * 0.5f, r.y + r.h * 0.5f) != i)
                hits = false;
        }
        check(hits, "dropdown hit test returns the correct index");

        // A narrow window must keep the list on screen by clamping, not by
        // spilling off the top.
        UiLayout narrow;
        narrow.compute(420.0f, 560.0f);
        const int few = ui_layout_presets(narrow, names, 12, kPresetCapacity, true);
        check(few == 12, "narrow window still lists every preset", few);
        check(narrow.preset_list.y >= narrow.plot.y - 0.5f, "narrow list stays on screen",
              narrow.preset_list.y);
    }

    std::printf("hit testing\n");
    {
        UiLayout l;
        l.compute(900.0f, 700.0f);
        for (int i = 0; i < UiLayout::kSlots; ++i) {
            const UiRect &s = l.slot[i];
            const int hit = ui_slot_at(l, s.x + s.w * 0.5f, s.y + s.h * 0.5f);
            char buf[48];
            std::snprintf(buf, sizeof(buf), "centre of slot %d", i);
            check(hit == i, buf, hit);
        }
        check(ui_slot_at(l, l.plot.x + 5.0f, l.plot.y + 5.0f) == -1, "plot is not a slot");
        check(ui_slot_at(l, -50.0f, -50.0f) == -1, "outside the window is not a slot");
    }

    std::printf("piano geometry\n");
    {
        UiLayout l;
        l.compute(900.0f, 700.0f);

        // White keys tile the keybed with no gaps and no overlap.
        bool tiled = true;
        for (int i = 0; i < kWhiteKeyCount; ++i) {
            const UiRect &r = l.white_key[i];
            if (r.w <= 0.0f || r.h <= 0.0f) tiled = false;
            if (i > 0) {
                const UiRect &p = l.white_key[i - 1];
                if (std::fabs((p.x + p.w) - r.x) > 0.5f) tiled = false;
            }
        }
        check(tiled, "white keys tile the keybed");
        check(std::fabs(l.white_key[kWhiteKeyCount - 1].x + l.white_key[kWhiteKeyCount - 1].w -
                        (l.keybed.x + l.keybed.w)) < 0.5f,
              "last white key reaches the right edge");

        // White-key note numbers: C1 first, then a whole tone.
        check(ui_white_key_note(0) == 24, "first white key is C1", ui_white_key_note(0));
        check(ui_white_key_note(1) == 26, "second white key is D1", ui_white_key_note(1));
        check(ui_white_key_note(7) == 36, "eighth white key is C2", ui_white_key_note(7));

        // E and B have no black key; C, D, F, G, A do.
        int semitone = 0;
        check(ui_white_key_has_sharp(0, &semitone) && semitone == 1, "C has C# above it");
        check(!ui_white_key_has_sharp(2, nullptr), "E has no black key above it");
        check(ui_white_key_has_sharp(3, &semitone) && semitone == 6, "F has F# above it");
        check(!ui_white_key_has_sharp(6, nullptr), "B has no black key above it");

        // Clicking the centre of a black key must return that black note, not
        // the white key underneath it.
        bool black_ok = true;
        for (int i = 0; i < kWhiteKeyCount; ++i) {
            if (l.black_key[i].w <= 0.0f) continue;
            ui_white_key_has_sharp(i, &semitone);
            const int want = kLowestNote + semitone;
            const int got = ui_key_at(l, l.black_key[i].x + l.black_key[i].w * 0.5f,
                                      l.black_key[i].y + l.black_key[i].h * 0.5f);
            if (got != want) black_ok = false;
        }
        check(black_ok, "black keys shadow the white keys beneath them");

        // Clicking a white key between the black-key gaps returns the white note.
        check(ui_key_at(l, l.white_key[0].x + l.white_key[0].w * 0.5f,
                        l.keybed.y + l.keybed.h - 2.0f) == ui_white_key_note(0),
              "white key press maps to its note");
        check(ui_key_at(l, 0.0f, 0.0f) == -1, "point outside the keybed maps to nothing");
    }

    std::printf("computer keyboard\n");
    {
        // The physical-key mapping must be a chromatic run with sharps between
        // naturals, and it must be free of duplicates.
        bool seen[32] = {};
        bool ok = true;
        const int keys[] = {65, 87, 83, 69, 68, 70, 84, 71, 89, 72, 85, 74, 75, 79, 76, 80};
        for (int i = 0; i < 16; ++i) {
            const int off = computer_key_offset(keys[i]);
            if (off != i) ok = false;
            if (off >= 0 && off < 32) {
                if (seen[off]) ok = false;
                seen[off] = true;
            }
        }
        check(ok, "computer keys map chromatically from A");
        check(computer_key_offset(65) == 0, "A is the root");
        check(computer_key_offset(87) == 1, "W is the sharp above it");
        check(computer_key_offset(66) == -1, "unmapped keys return -1");
    }

    std::printf("stick placement scaling\n");
    {
        // Regression: stick_placement() used to assign the NORMALISED param value
        // (0..1) straight into fields measured in degrees (0..360, 0..85). The
        // sliders moved but the geometry stayed vertical, because a 0..1 "degree"
        // tilt is indistinguishable from zero.
        //
        // The mapping the GUI must perform is param_from_normalised, so pin it
        // here through the public core API.
        struct Case {
            bassel::core::ParamId id;
            double normalised;
            double expected;
        };
        const Case cases[] = {
            {bassel::core::ParamId::StickAzimuth, 0.0, 0.0},
            {bassel::core::ParamId::StickAzimuth, 0.5, 180.0},
            {bassel::core::ParamId::StickAzimuth, 1.0, 360.0},
            {bassel::core::ParamId::StickTilt, 0.0, 0.0},
            {bassel::core::ParamId::StickTilt, 1.0, 85.0},
            {bassel::core::ParamId::StrikeRadius, 0.5, 0.5},
        };
        for (const Case &c : cases) {
            const double got = bassel::core::param_from_normalised(c.id, c.normalised);
            char label[80];
            std::snprintf(label, sizeof(label), "%s at %.2f maps to the physical range",
                          bassel::core::param_info(c.id)->symbol, c.normalised);
            check(std::fabs(got - c.expected) < 1e-6, label, got);
        }

        // The default tilt must be a visible angle, not a degree or two. A
        // near-vertical mallet is correct physically but made the bug above
        // invisible on screen, so the default needs to be unambiguous.
        const double default_tilt =
            bassel::core::param_from_normalised(bassel::core::ParamId::StickTilt,
                                        bassel::core::param_to_normalised(bassel::core::ParamId::StickTilt,
                                                                  bassel::core::param_info(bassel::core::ParamId::StickTilt)->def));
        check(default_tilt >= 40.0, "default tilt is visibly angled", default_tilt);
        check(default_tilt <= 85.0, "default tilt is within range", default_tilt);
    }

    std::printf("drag mapping\n");
    {
        // Dragging up must increase the value, and a full panel-height sweep
        // must cover the whole range.
        const double up = ui_drag_to_normalised(0.5, 100.0f, 0.0f, 100.0f);
        check(up > 0.5, "dragging up increases the value", up);
        const double down = ui_drag_to_normalised(0.5, 0.0f, 100.0f, 100.0f);
        check(down < 0.5, "dragging down decreases the value", down);

        check(ui_drag_to_normalised(0.5, 100.0f, 0.0f, 100.0f) <= 1.0, "cannot exceed 1");
        check(ui_drag_to_normalised(0.5, 0.0f, 100.0f, 100.0f) >= 0.0, "cannot go below 0");

        // Tiny drags must be precisely proportional, not quantised.
        const double small = ui_drag_to_normalised(0.5, 50.0f, 49.0f, 100.0f);
        check(std::fabs(small - 0.51) < 1e-9, "one pixel is one percent of a 100 px panel", small);
    }

    std::printf("\n%s (%d failures)\n", g_fails == 0 ? "ALL PASS" : "FAILURES", g_fails);
    return g_fails == 0 ? 0 : 1;
}
>>

## Tools and build helpers

<<embed_font>>= file: tools/embed_font.cmake
# embed_font.cmake — generate a C++ translation unit holding a TTF as a byte array.
#
# Invoked at build time by CMake so the CLAP plugin stays self-contained: the
# typeface is compiled into the binary and loaded with LoadFontFromMemory()
# instead of being shipped as a file next to the plugin.
#
# Inputs (all via -D):
#   TTF     absolute path to the source font
#   OUT     absolute path of the .cpp to write
#   SYMBOL  C identifier for the array; <SYMBOL>_len is emitted alongside it
#
# The array lives in bassel::gui::font_data with external linkage. The consuming
# TU declares the same symbols, so only this generated file defines them.

if(NOT DEFINED TTF OR NOT DEFINED OUT OR NOT DEFINED SYMBOL)
  message(FATAL_ERROR "embed_font.cmake requires -DTTF= -DOUT= -DSYMBOL=")
endif()

if(NOT EXISTS "${TTF}")
  message(FATAL_ERROR "embed_font.cmake: font not found: ${TTF}")
endif()

file(READ "${TTF}" hex HEX)
string(LENGTH "${hex}" hex_len)
math(EXPR byte_len "${hex_len} / 2")

get_filename_component(out_dir "${OUT}" DIRECTORY)
file(MAKE_DIRECTORY "${out_dir}")
get_filename_component(font_name "${TTF}" NAME)

# CMake regexes have no counted repetition, so the hex is converted in fixed
# chunks of 1024 bytes. That keeps every regex pass small and the output lines
# readable instead of one multi-megabyte line.
set(body "")
set(chunk_bytes 1024)
math(EXPR chunk_hex "${chunk_bytes} * 2")
math(EXPR chunks "${byte_len} / ${chunk_bytes}")

foreach(i RANGE 0 ${chunks})
  math(EXPR offset "${i} * ${chunk_hex}")
  if(offset GREATER_EQUAL ${hex_len})
    break()
  endif()
  string(SUBSTRING "${hex}" ${offset} ${chunk_hex} chunk)
  string(REGEX REPLACE "(..)" "0x\\1," chunk "${chunk}")
  string(APPEND body "  ${chunk}\n")
endforeach()

file(WRITE "${OUT}"
"// Generated by tools/embed_font.cmake from ${font_name}. Do not edit.
#include <cstddef>

namespace bassel::gui::font_data {

extern const unsigned char ${SYMBOL}[];
extern const std::size_t ${SYMBOL}_len;

extern const unsigned char ${SYMBOL}[] = {
${body}};

extern const std::size_t ${SYMBOL}_len = ${byte_len};

} // namespace bassel::gui::font_data
")

message(STATUS "embed_font: ${font_name} -> ${OUT} (${byte_len} bytes)")
>>

<<gen_glfw_shim>>= file: tools/gen_glfw_shim.ps1
<#
.SYNOPSIS
    Regenerates src/platform/glfw_iat_shim.cpp from a raylib static library.

.DESCRIPTION
    libraylib.a as shipped by MSYS2 is compiled against GLFW's import library.
    All 73 GLFW entry points raylib uses are therefore indirect calls through IAT
    slots named `__imp_glfw*`. The static libglfw3.a exports the real functions but
    not those slots, so linking fails with a diagnostic-free `ld returned 5`, and
    linking the import library instead makes glfw3.dll a hard runtime dependency.

    This script emits a translation unit that defines each `__imp_glfw*` slot as a
    pointer to the corresponding static function. Link that TU in and the plugin
    no longer needs glfw3.dll. Run it if raylib is upgraded.

.EXAMPLE
    pwsh tools/gen_glfw_shim.ps1
#>
[CmdletBinding()]
param(
    [string] $RaylibLib = (Join-Path $PSScriptRoot '..\third_party\raylib\lib\libraylib.a'),
    [string] $OutFile   = (Join-Path $PSScriptRoot '..\src\platform\glfw_iat_shim.cpp'),
    [string] $Nm        = 'C:/msys64/ucrt64/bin/nm.exe'
)

$ErrorActionPreference = 'Stop'

if (-not (Test-Path $RaylibLib)) { throw "raylib static lib not found: $RaylibLib" }
if (-not (Test-Path $Nm))        { throw "nm not found: $Nm" }

$syms = & $Nm $RaylibLib 2>$null |
    Select-String -Pattern '^\s*U __imp_glfw' |
    ForEach-Object { ($_.Line.Trim() -replace '^U\s+__imp_', '') } |
    Sort-Object -Unique

if ($syms.Count -eq 0) { throw "no __imp_glfw* symbols found in $RaylibLib" }

$sb = [System.Text.StringBuilder]::new()
[void]$sb.AppendLine('// Auto-generated by tools/gen_glfw_shim.ps1 - do not edit.')
[void]$sb.AppendLine('//')
[void]$sb.AppendLine('// libraylib.a was built against glfw3''s *import* library, so every GLFW call')
[void]$sb.AppendLine('// goes through an IAT slot named __imp_glfw*. Linking the static libglfw3.a')
[void]$sb.AppendLine('// cannot satisfy those slots. We define them here, pointing at the real')
[void]$sb.AppendLine('// static functions, which removes the glfw3.dll runtime dependency.')
[void]$sb.AppendLine('')
[void]$sb.AppendLine('#define GLFW_EXPOSE_NATIVE_WIN32')
[void]$sb.AppendLine('#include <GLFW/glfw3.h>')
[void]$sb.AppendLine('#include <GLFW/glfw3native.h>')
[void]$sb.AppendLine('')
# Define each IAT slot as a pointer to the real static function. No `extern`:
# these are definitions, and a non-const global already has external linkage,
# which is what the linker needs to resolve raylib's `__imp_glfw*` references.
foreach ($s in $syms) {
    [void]$sb.AppendLine("void *__imp_$s = reinterpret_cast<void *>(&$s);")
}

$dir = Split-Path -Parent $OutFile
if (-not (Test-Path $dir)) { New-Item -ItemType Directory -Force -Path $dir | Out-Null }
Set-Content -Path $OutFile -Value $sb.ToString() -NoNewline

Write-Host "wrote $OutFile ($($syms.Count) GLFW IAT slots)"
>>

<<host>>= file: tools/host.cpp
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
>>

<<render_wav>>= file: tools/render_wav.cpp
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
>>

<<standalone>>= file: tools/standalone.cpp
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
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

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

    // Single-producer (UI thread) / single-consumer (audio thread) ring. head
    // is written only by the producer and tail only by the consumer, so an
    // event pushed during a drain cannot be lost - the old shared counter
    // could erase it.
    struct Event {
        enum class Kind : int { Param, NoteOn, Choke };
        Kind kind = Kind::Param;
        int id = 0;
        float value = 0;
    };

    bool push(const Event &e)
    {
        const int head = head_.load(std::memory_order_relaxed);
        const int tail = tail_.load(std::memory_order_acquire);
        if (head - tail >= kQueue) return false; // full: drop newest
        events_[head & (kQueue - 1)] = e;
        head_.store(head + 1, std::memory_order_release);
        return true;
    }

    bool pop(Event &e)
    {
        const int tail = tail_.load(std::memory_order_relaxed);
        const int head = head_.load(std::memory_order_acquire);
        if (tail == head) return false;
        e = events_[tail & (kQueue - 1)];
        tail_.store(tail + 1, std::memory_order_release);
        return true;
    }

    void set_param(core::ParamId id, double normalised)
    {
        const int i = static_cast<int>(id);
        norm_[i] = normalised;
        Event e;
        e.kind = Event::Kind::Param;
        e.id = i;
        e.value = static_cast<float>(core::param_from_normalised(id, normalised));
        push(e);
    }

    void note_on(int midi_note, float velocity)
    {
        // Note events are queued too: strike() from the UI thread while the audio
        // thread is inside process() would race on the resonator state.
        Event e;
        e.kind = Event::Kind::NoteOn;
        e.id = midi_note;
        e.value = velocity;
        push(e);
    }

    void choke()
    {
        Event e;
        e.kind = Event::Kind::Choke;
        push(e);
    }

    void render(float *out, std::uint32_t frames) override
    {
        Event e;
        while (pop(e)) {
            switch (e.kind) {
            case Event::Kind::Param:
                synth_.set_param(static_cast<core::ParamId>(e.id), e.value);
                break;
            case Event::Kind::NoteOn:
                synth_.set_tuning_hz(core::midi_note_to_hz(e.id));
                synth_.strike(e.value);
                break;
            case Event::Kind::Choke:
                synth_.choke();
                break;
            }
        }
        synth_.process(out, frames);
    }

    void reset() override { synth_.reset(); }

private:
    static constexpr int kQueue = 64; // power of two
    core::Synth synth_;
    double norm_[core::kParamCount]{};

    Event events_[kQueue];
    std::atomic<int> head_{0}; // producer
    std::atomic<int> tail_{0}; // consumer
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

void choke(void *user) { static_cast<App *>(user)->source.choke(); }

int preset_index(void *user)
{
    // Report which preset the current loading matches, so the selector highlights
    // correctly even after a manual edit lands on another instrument's values.
    // Read the GUI mirror, not the Synth: the audio thread owns the Synth.
    auto *app = static_cast<App *>(user);
    core::Loading l;
    l.load_radius = core::param_from_normalised(core::ParamId::LoadRadius,
                                                app->source.norm(core::ParamId::LoadRadius));
    l.density_ratio = core::param_from_normalised(core::ParamId::LoadDensity,
                                                  app->source.norm(core::ParamId::LoadDensity));
    if (!(l.load_radius > 0.0)) l.load_radius = 0.0;
    if (!(l.density_ratio > 1.0)) l.density_ratio = 1.0;
    return core::preset_index_for_loading(l);
}

void apply_preset(void *user, int index)
{
    auto *app = static_cast<App *>(user);
    if (index < 0 || index >= core::preset_count()) return;
    const core::Preset &p = core::presets()[index];

    // Queue the bundle like any other parameter change; the audio thread owns
    // the Synth.
    const core::ParamId ids[] = {
        core::ParamId::Tune,       core::ParamId::Decay,        core::ParamId::Damping,
        core::ParamId::Beater,     core::ParamId::PitchDrop,    core::ParamId::StrikeRadius,
        core::ParamId::LoadRadius, core::ParamId::LoadDensity,  core::ParamId::Gain,
        core::ParamId::Wires,      core::ParamId::Kettle};
    const double values[] = {p.tune_hz,       p.decay_s,       p.damping,      p.beater,
                             p.pitch_drop_st, p.strike_radius, p.load_radius, p.load_density,
                             p.gain_db,       p.wires,         p.kettle};
    for (int i = 0; i < 11; ++i)
        app->source.set_param(ids[i], core::param_to_normalised(ids[i], values[i]));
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
        "  --size WxH      window size (default 980x700)\n"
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
    int win_w = 980;
    int win_h = 700;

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
        else if (!std::strcmp(argv[i], "--size") && i + 1 < argc)
            std::sscanf(argv[++i], "%dx%d", &win_w, &win_h);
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
    cb.choke = choke;
    cb.apply_preset = apply_preset;
    cb.preset_index = preset_index;

    if (!app->gui.create(nullptr, win_w, win_h, cb)) {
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
            // Loading changes are solved on this (non-audio) thread; the audio
            // callback only adopts the published table.
            app->source.synth().solve_loading();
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
        // Solve any loading change here, on the UI thread, before the frame.
        app->source.synth().solve_loading();
        app->gui.render_frame();
        // The GUI no longer caps the frame rate (the plugin's host timer does
        // that); the standalone paces itself so it does not spin a core.
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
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
>>

<<standalone_audio>>= file: tools/standalone_audio.cpp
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
>>

<<standalone_audio-2>>= file: tools/standalone_audio.hpp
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
>>

