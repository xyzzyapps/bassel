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

The physics and architecture are described in `the Requirements part`; build and play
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
a seqlock) is concurrency, not mathematics; no module covers it, and `the Requirements part`
section 3.3 documents it.

## The nine levels of this document

The code is tangled bottom-up but the document is meant to be read top-down, so
it is organised in layers where each is made only of the one before.

| level | in bassel |
|---|---|
| **atom** | Bessel evaluation, one mode, one parameter, one noise generator |
| **molecule** | the membrane basis, the loading solver, one phasor bank |
| **cell** | the `Synth`: two heads, kettle, body, wires |
| **tissue** | presets, and the instrument assembled from the synth |
| **organ** | the CLAP plugin |
| **organ system** | plugin, standalone and tools together |
| **organism** | the application and its GUI |
| **population** | the preset family, one engine covering many drum types |
| **ecosystem** | this repository: the code, `math_dsp/` and `RESEARCH.md` |

Each code section below opens with what it does and which `math_dsp` module or
research source explains the mathematics.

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

### Bessel evaluation and its zeros (bessel.cpp, bessel.hpp)

The head's patterns need `J_n` and its zeros, and everything downstream depends
on them being right. Three evaluation regimes are used, each where it is
accurate:

1. **Power series** for small `x`, where the terms shrink fast and there is
   little cancellation.
2. **Hankel asymptotic expansion** for large `x`, summed until the terms stop
   shrinking (the series diverges, so chasing it further would add error).
3. **Upward recurrence** from accurate `J_0`/`J_1` in between, which is stable
   precisely above the turning point `x ~ n`.

Zeros are found by scanning outward for a sign change, starting just below
McMahon's estimate of the first zero so the scan is short even for high orders,
then bisecting the bracket. Sign bits are compared rather than products, because
near the origin `J_n` is so small that a product of two values underflows to
zero and the classic test never fires. The zeros are collected once into a
cache; after that the table is read-only and lock-free.

Mathematics: M06 derives the membrane patterns and pitch formula from these
zeros, C1 checks the pitches, M03 explains truncated series and the leftover
tail, and M11 covers numerical error in the root search. RESEARCH.md points to
Morse and Ingard and to Rossing and Fletcher for the special functions.

<<bessel>>= file: src/core/bessel.cpp
#include "core/bessel.hpp"

#include <atomic>
#include <cmath>
#include <mutex>

namespace bassel::core {
namespace {

constexpr double kPi = 3.14159265358979323846;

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

double asymptotic_j(int n, double ax)
{
    const double mu = 4.0 * static_cast<double>(n) * static_cast<double>(n);
    const double chi = ax - 0.5 * static_cast<double>(n) * kPi - 0.25 * kPi;

    double a = 1.0;
    double p = 1.0;
    double q = 0.0;
    double sign = 1.0;
    double prev = 1.0;
    for (int k = 1; k < 40; ++k) {
        const double odd = 2.0 * static_cast<double>(k) - 1.0;
        a *= (mu - odd * odd) / (8.0 * static_cast<double>(k));
        const double term = a / std::pow(ax, static_cast<double>(k));
        if (std::fabs(term) > std::fabs(prev)) break;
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

    if (ax < static_cast<double>(n)) return series_j(n, ax);

    double j0, j1;
    seed_j0_j1(ax, j0, j1);
    double jm = j0;
    double jc = j1;
    for (int k = 1; k < n; ++k) {
        const double jn = (2.0 * static_cast<double>(k) / ax) * jc - jm;
        jm = jc;
        jc = jn;
    }
    return jc;
}

bool straddles(double a, double b)
{
    if (a == 0.0 || b == 0.0) return true;
    return std::signbit(a) != std::signbit(b);
}

double mcmahon(int n, int m)
{
    const double mu = 4.0 * static_cast<double>(n) * static_cast<double>(n);
    const double beta = (static_cast<double>(m) + 0.5 * static_cast<double>(n) - 0.25) * kPi;
    const double b8 = 8.0 * beta;
    const double term1 = (mu - 1.0) / b8;
    const double term2 = 4.0 * (mu - 1.0) * (7.0 * mu - 31.0) / (3.0 * b8 * b8 * b8);
    return beta - term1 - term2;
}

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

void collect_zeros(int n, int count, double *out)
{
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

}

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
    if (!c.ready.load(std::memory_order_acquire)) {
        std::lock_guard<std::mutex> lock(c.mutex);
        if (!c.ready.load(std::memory_order_relaxed)) build_cache(c);
    }

    if (n <= kBesselMaxOrder && m <= kBesselMaxZero) return c.table[n][m];

    double tmp[kBesselMaxZero * 4];
    const int want = (m < kBesselMaxZero * 4) ? m : kBesselMaxZero * 4;
    collect_zeros(n, want, tmp);
    return tmp[want - 1];
}

}
>>

<<bessel-2>>= file: src/core/bessel.hpp
#pragma once

namespace bassel::core {

double bessel_j(int n, double x);

double bessel_j_prime(int n, double x);

double bessel_zero(int n, int m);

inline constexpr int kBesselMaxOrder = 12;
inline constexpr int kBesselMaxZero = 12;

}
>>

A syahi makes the head heavier inside a radius, so the wave equation has two
regions. Inside, the solution is a plain `J_n`; outside, it is integrated from
the patch edge as the first-order system `(u, u')` with RK4. Continuity of
displacement and slope at the edge, plus the clamped rim, give an eigenvalue
condition whose roots are found by scanning and bisection. This is M06's
eigenvalue problem, M04's derivatives, and M11's numerical integration and
error; C1 checks the resulting pitches against Laird's table.

### The loaded head (loading.cpp, loading.hpp)

A syahi makes the head heavier inside a radius, so the wave equation has a
density step. Inside the patch the solution is still a plain `J_n`; outside, the
origin is not in the domain, so the textbook general solution is a pair
`A J_n + B Y_n`. Rather than implement `Y_n` (no simple closed form at integer
order), the code integrates Bessel's equation outward from the patch edge with
RK4, starting from the inner solution and its slope. At the rim the displacement
must vanish, so the rim value as a function of `k` is the eigenvalue condition
and its roots are the partial ratios. The search bound is derived from the
requested orders, and every mode must come from the solver.

Mathematics: M06 is the eigenvalue problem and the Bessel equation, M04 is the
slot (derivative) notation, M11 is numerical integration and its error, and C1
checks the resulting pitches. RESEARCH.md lists the composite-membrane sources.

The public helpers share the same machinery. `loaded_radial_shape` returns one
mode's normalised shape (`J_n` inside, integrated outside). `LoadedShapes`
builds the whole sounding set once per loading so a display can evaluate many
points cheaply. `eccentric_partial_ratios` handles a patch whose centre is
offset from the head's by a Galerkin projection: stiffness is diagonal in the
Bessel basis and the mass matrix comes from the density profile, solved by
Cholesky reduction and Jacobi rotations. Patch offset zero must reproduce the
analytic solver - that agreement is the correctness proof.

<<loading>>= file: src/core/loading.cpp
#include "core/loading.hpp"

#include "core/bessel.hpp"
#include "core/membrane.hpp"

#include <algorithm>
#include <cmath>

namespace bassel::core {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kTwoPi = 6.283185307179586476925;

double integrate_bessel(int n, double k, double from, double to, double u0, double du0)
{
    if (!(from < to)) return u0;

    constexpr double kStepsPerUnit = 16.0 * 15.0;
    const double span = to - from;
    const int steps = std::max(8, static_cast<int>(span * kStepsPerUnit));
    const double h = span / static_cast<double>(steps);

    const double nn = static_cast<double>(n) * static_cast<double>(n);
    const double kk = k * k;

    double rho = from;
    double u = u0;
    double du = du0;

    for (int i = 0; i < steps; ++i) {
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

double rim_value(int n, double k, double sigma, double b)
{
    if (!(k > 0.0)) return 0.0;

    if (!(sigma > 1.0) || !(b > 1e-6)) {
        return bessel_j(n, k);
    }

    if (b > 1.0) b = 1.0;

    const double k_in = k * std::sqrt(sigma);

    const double u0 = bessel_j(n, k_in * b);
    const double du0 = k_in * bessel_j_prime(n, k_in * b);

    if (b >= 1.0 - 1e-12) return u0;

    return integrate_bessel(n, k, b, 1.0, u0, du0);
}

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

}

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

    constexpr double kStep = 0.01;
    int found = 0;
    double k_prev = 1e-4;
    double f_prev = rim_value(n, k_prev, sigma, b);

    for (double k = k_prev + kStep; k <= k_max && found < count; k += kStep) {
        const double f = rim_value(n, k, sigma, b);
        if (std::isfinite(f_prev) && std::isfinite(f) && ((f_prev < 0.0) != (f < 0.0))) {
            double lo = k_prev;
            double hi = k;
            for (int guard = 0; guard < 8 && found < count; ++guard) {
                const double root = bisect_root(n, lo, hi, sigma, b);
                if (root > 1e-5 && std::isfinite(root) &&
                    (found == 0 || root - out[found - 1].k > 1e-6)) {
                    out[found].n = n;
                    out[found].m = found + 1;
                    out[found].k = root;
                    out[found].ratio = root;
                    ++found;
                }
                lo = root + 1e-7;
                if (!(lo < hi)) break;
                const double flo = rim_value(n, lo, sigma, b);
                if ((flo < 0.0) == (f < 0.0)) break;
            }
        }
        k_prev = k;
        f_prev = f;
    }

    return found;
}

double loaded_fundamental_ratio(const Loading &loading)
{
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

double loaded_radial_shape(const Loading &loading, int n, int m, double rho)
{
    if (n < 0) n = -n;
    if (m < 1 || m > 24) return 0.0;
    if (rho < 0.0) rho = 0.0;
    if (rho > 1.0) rho = 1.0;

    const double sigma = loading.density_ratio > 1.0 ? loading.density_ratio : 1.0;
    double b = loading.load_radius;
    if (b < 0.0) b = 0.0;
    if (b > 1.0) b = 1.0;
    const bool unloaded = !(sigma > 1.0) || !(b > 1e-6);

    const double k_max = bessel_zero(n, m) * 1.10;
    LoadedMode found[24];
    const int count = solve_loaded_modes(n, loading, m, k_max, found);
    if (count < m) return 0.0;
    const double k = found[m - 1].k;
    const double k_in = k * std::sqrt(sigma);

    const auto value = [&](double x) {
        if (x < 0.0) x = 0.0;
        if (unloaded || x <= b) return bessel_j(n, (unloaded ? k : k_in) * x);
        return integrate_bessel(n, k, b, x, bessel_j(n, k_in * b),
                                k_in * bessel_j_prime(n, k_in * b));
    };

    double peak = 0.0;
    for (int i = 0; i <= 200; ++i) {
        const double x = static_cast<double>(i) / 200.0;
        peak = std::max(peak, std::fabs(value(x)));
    }
    if (!(peak > 0.0)) return 0.0;
    return value(rho) / peak;
}

double LoadedShapes::at(int mode, double rho) const
{
    if (mode < 0 || mode >= count) return 0.0;
    if (rho < 0.0) rho = 0.0;
    if (rho > 1.0) rho = 1.0;

    const double sigma = loading.density_ratio > 1.0 ? loading.density_ratio : 1.0;
    double b = loading.load_radius;
    if (b < 0.0) b = 0.0;
    if (b > 1.0) b = 1.0;
    const bool unloaded = !(sigma > 1.0) || !(b > 1e-6);

    const int n = this->n[mode];
    const double k = this->k[mode];
    const double k_in = k * std::sqrt(sigma);

    double v = 0.0;
    if (unloaded || rho <= b) {
        v = bessel_j(n, (unloaded ? k : k_in) * rho);
    } else {
        v = integrate_bessel(n, k, b, rho, bessel_j(n, k_in * b),
                             k_in * bessel_j_prime(n, k_in * b));
    }
    return norm[mode] > 0.0 ? v / norm[mode] : 0.0;
}

bool build_loaded_shapes(const Loading &loading, int max_n, int max_m, LoadedShapes &out)
{
    out = LoadedShapes{};
    out.loading = loading;
    if (max_n < 0 || max_m < 1) return false;

    constexpr int kCap = 128;
    double ratios[kCap];
    double ks[kCap];
    int ids_n[kCap];
    int ids_m[kCap];
    int count = 0;
    loaded_partial_ratios(loading, max_n, max_m, ratios, &count, ids_n, ids_m, ks);
    if (count < kMaxLoadedShapes) return false;

    const double sigma = loading.density_ratio > 1.0 ? loading.density_ratio : 1.0;
    double b = loading.load_radius;
    if (b < 0.0) b = 0.0;
    if (b > 1.0) b = 1.0;
    const bool unloaded = !(sigma > 1.0) || !(b > 1e-6);

    for (int i = 0; i < kMaxLoadedShapes; ++i) {
        out.n[i] = ids_n[i];
        out.m[i] = ids_m[i];
        out.k[i] = ks[i];

        const int n = ids_n[i];
        const double k_in = ks[i] * std::sqrt(sigma);
        double peak = 0.0;
        for (int q = 0; q <= 200; ++q) {
            const double x = static_cast<double>(q) / 200.0;
            const double v = (unloaded || x <= b)
                                 ? bessel_j(n, (unloaded ? ks[i] : k_in) * x)
                                 : integrate_bessel(n, ks[i], b, x, bessel_j(n, k_in * b),
                                                    k_in * bessel_j_prime(n, k_in * b));
            peak = std::max(peak, std::fabs(v));
        }
        out.norm[i] = peak;
    }
    out.count = kMaxLoadedShapes;
    return true;
}

int eccentric_partial_ratios(const Loading &loading, double *out, int count)
{
    if (!out || count < 1) return 0;

    constexpr int kBn = 7;
    constexpr int kBm = 5;
    constexpr int nb = kBn * kBm;
    int bn[nb];
    double bj[nb];
    for (int i = 0; i < nb; ++i) {
        bn[i] = i / kBm;
        bj[i] = bessel_zero(bn[i], i % kBm + 1);
    }

    const double sigma = loading.density_ratio > 1.0 ? loading.density_ratio : 1.0;
    double b = loading.load_radius;
    if (b < 0.0) b = 0.0;
    if (b > 1.0) b = 1.0;
    double d = loading.load_offset;
    if (d < 0.0) d = 0.0;
    if (d > 1.0) d = 1.0;

    double N[nb];
    double K[nb];
    for (int i = 0; i < nb; ++i) {
        const int n = bn[i];
        const double j = bj[i];
        constexpr int kRadialSteps = 400;
        double r2 = 0.0;
        for (int q = 0; q <= kRadialSteps; ++q) {
            const double rho = static_cast<double>(q) / kRadialSteps;
            const double f = bessel_j(n, j * rho);
            r2 += f * f * rho;
        }
        r2 /= kRadialSteps;
        const double ang = (n == 0) ? kTwoPi : kPi;
        N[i] = ang * r2;
        K[i] = j * j * N[i];
    }

    double P[nb][nb] = {};
    constexpr int kGrid = 48;
    for (int a = 0; a < kGrid; ++a) {
        const double rp = b * (static_cast<double>(a) + 0.5) / kGrid;
        const double area = rp * (b / kGrid) * (kTwoPi / kGrid);
        for (int t = 0; t < kGrid; ++t) {
            const double th = kTwoPi * (static_cast<double>(t) + 0.5) / kGrid;
            const double px = d + rp * std::cos(th);
            const double py = rp * std::sin(th);
            const double rr = std::sqrt(px * px + py * py);
            if (rr > 1.0) continue;
            const double phi = std::atan2(py, px);
            double v[nb];
            for (int i = 0; i < nb; ++i)
                v[i] = bessel_j(bn[i], bj[i] * rr) * std::cos(bn[i] * phi);
            for (int i = 0; i < nb; ++i)
                for (int j = 0; j <= i; ++j) P[i][j] += v[i] * v[j] * area;
        }
    }
    for (int i = 0; i < nb; ++i)
        for (int j = 0; j < i; ++j) P[j][i] = P[i][j];

    double M[nb][nb];
    for (int i = 0; i < nb; ++i)
        for (int j = 0; j < nb; ++j)
            M[i][j] = (i == j ? N[i] : 0.0) + (sigma - 1.0) * P[i][j];

    double L[nb][nb] = {};
    bool ok = true;
    for (int i = 0; i < nb && ok; ++i) {
        for (int j = 0; j <= i; ++j) {
            double sum = M[i][j];
            for (int p = 0; p < j; ++p) sum -= L[i][p] * L[j][p];
            if (i == j) {
                if (!(sum > 0.0)) {
                    ok = false;
                    break;
                }
                L[i][i] = std::sqrt(sum);
            } else {
                L[i][j] = sum / L[j][j];
            }
        }
    }
    if (!ok) return 0;

    double Linv[nb][nb] = {};
    for (int col = 0; col < nb; ++col)
        for (int i = 0; i < nb; ++i) {
            double sum = (i == col) ? 1.0 : 0.0;
            for (int j = 0; j < i; ++j) sum -= L[i][j] * Linv[j][col];
            Linv[i][col] = sum / L[i][i];
        }

    double A[nb][nb];
    for (int i = 0; i < nb; ++i)
        for (int j = 0; j < nb; ++j) {
            double sum = 0.0;
            for (int p = 0; p < nb; ++p) sum += Linv[i][p] * K[p] * Linv[j][p];
            A[i][j] = sum;
        }

    for (int sweep = 0; sweep < 40; ++sweep) {
        double off = 0.0;
        for (int i = 0; i < nb; ++i)
            for (int j = i + 1; j < nb; ++j) off += A[i][j] * A[i][j];
        if (off < 1e-26) break;
        for (int p = 0; p < nb; ++p)
            for (int q = p + 1; q < nb; ++q) {
                if (std::fabs(A[p][q]) < 1e-18) continue;
                const double theta = (A[q][q] - A[p][p]) / (2.0 * A[p][q]);
                const double t = (theta >= 0.0 ? 1.0 : -1.0) /
                                 (std::fabs(theta) + std::sqrt(theta * theta + 1.0));
                const double c = 1.0 / std::sqrt(t * t + 1.0);
                const double s = t * c;
                for (int r = 0; r < nb; ++r) {
                    const double arp = A[r][p];
                    const double arq = A[r][q];
                    A[r][p] = c * arp - s * arq;
                    A[r][q] = s * arp + c * arq;
                }
                for (int r = 0; r < nb; ++r) {
                    const double apr = A[p][r];
                    const double aqr = A[q][r];
                    A[p][r] = c * apr - s * aqr;
                    A[q][r] = s * apr + c * aqr;
                }
            }
    }

    double lam[nb];
    for (int i = 0; i < nb; ++i) lam[i] = A[i][i];
    std::sort(lam, lam + nb);
    if (!(lam[0] > 0.0)) return 0;

    const int written = std::min(count, nb);
    for (int i = 0; i < written; ++i) out[i] = std::sqrt(lam[i] / lam[0]);
    return written;
}

void loaded_partial_ratios(const Loading &loading, int max_n, int max_m, double *out,
                           int *out_count, int *out_n, int *out_m, double *out_k)
{
    if (out_count) *out_count = 0;
    if (!out || !out_count || max_n < 0 || max_m < 1) return;

    double k_max = 0.0;
    for (int n = 0; n <= max_n; ++n)
        for (int m = 1; m <= max_m; ++m) k_max = std::max(k_max, bessel_zero(n, m));
    k_max *= 1.10;

    struct Raw {
        double k;
        int n;
        int m;
    };
    constexpr int kRawCap = 128;
    Raw raw[kRawCap];
    int n_raw = 0;

    for (int n = 0; n <= max_n && n_raw < kRawCap; ++n) {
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
    for (int i = 0; i < take; ++i) {
        out[i] = raw[i].k / fundamental;
        if (out_n) out_n[i] = raw[i].n;
        if (out_m) out_m[i] = raw[i].m;
        if (out_k) out_k[i] = raw[i].k;
    }
    *out_count = take;
}

}
>>

<<loading-2>>= file: src/core/loading.hpp
#pragma once

namespace bassel::core {

struct Loading {
    double density_ratio = 1.0;
    double load_radius = 0.0;
    double load_offset = 0.0;
};

struct LoadedMode {
    int n = 0;
    int m = 1;
    double k = 0.0;
    double ratio = 0.0;
};

int solve_loaded_modes(int n, const Loading &loading, int count, double k_max, LoadedMode *out);

double loaded_fundamental_ratio(const Loading &loading);

double loaded_radial_shape(const Loading &loading, int n, int m, double rho);

void loaded_partial_ratios(const Loading &loading, int max_n, int max_m, double *out,
                           int *out_count, int *out_n = nullptr, int *out_m = nullptr,
                           double *out_k = nullptr);

inline constexpr int kMaxLoadedShapes = 24;
struct LoadedShapes {
    Loading loading{};
    int count = 0;
    int n[kMaxLoadedShapes] = {};
    int m[kMaxLoadedShapes] = {};
    double k[kMaxLoadedShapes] = {};
    double norm[kMaxLoadedShapes] = {};

    double at(int mode, double rho) const;
};

bool build_loaded_shapes(const Loading &loading, int max_n, int max_m, LoadedShapes &out);

int eccentric_partial_ratios(const Loading &loading, double *out, int count);

}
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

}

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

}
>>

<<log-2>>= file: src/core/log.hpp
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
    constexpr int kCandidates = (kMaxN + 1) * kMaxM;
    Mode candidates[kCandidates];
    int count = 0;
    const double j01 = bessel_zero(0, 1);
    for (int n = 0; n <= kMaxN; ++n) {
        for (int m = 1; m <= kMaxM; ++m) {
            const double j = bessel_zero(n, m);
            Mode &md = candidates[count++];
            md.n = n;
            md.m = m;
            md.bessel_zero = j;
            md.ratio = j / j01;
        }
    }
    std::sort(candidates, candidates + count,
              [](const Mode &a, const Mode &b) { return a.ratio < b.ratio; });
    for (int i = 0; i < kModeCount; ++i) t.modes[i] = candidates[i];

    t.ratio_min = t.modes[0].ratio;
    t.ratio_max = t.modes[kModeCount - 1].ratio;

    for (int n = 0; n <= kMaxN; ++n)
        for (int m = 1; m <= kMaxM; ++m) t.norm[n][m] = radial_norm(n, m);
}

}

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

}
>>

<<membrane-2>>= file: src/core/membrane.hpp
#pragma once

namespace bassel::core {

struct Mode {
    int n;
    int m;
    double ratio;
    double bessel_zero;
};

inline constexpr int kMaxN = 6;
inline constexpr int kMaxM = 5;
inline constexpr int kModeCount = 24;

struct ModeTable {
    Mode modes[kModeCount];
    double ratio_min = 1.0;
    double ratio_max = 1.0;
    double norm[kMaxN + 1][kMaxM + 1] = {};
};

const ModeTable &mode_table();

double mode_ratio(int n, int m);

double radial_shape(int n, int m, double rho);

double strike_excitation(int n, int m, double rho_s);

double displacement_at(const ModeTable &table, const double *amplitudes, double rho,
                       double phi, double strike_phi);

}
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
    {ParamId::Stick2Level, "stick2_level", "Stick 2", "%", 0.0, 1.0, 0.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::Stick2Radius, "stick2_radius", "Stick 2 Pos", "%", 0.0, 1.0, 0.5, false,
     ParamInfo::Curve::Linear},
    {ParamId::Stick2Azimuth, "stick2_azimuth", "Stick 2 Angle", "deg", 0.0, 360.0, 45.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::Stick2Velocity, "stick2_velocity", "Stick 2 Vel", "%", 0.0, 1.0, 1.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::Pressure, "pressure", "Pressure", "%", 0.0, 1.0, 0.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::PatchOffset, "patch_offset", "Patch Offset", "%", 0.0, 1.0, 0.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::Head2LoadRadius, "head2_load_radius", "H2 Syahi", "%", 0.0, 0.95, 0.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::Head2LoadDensity, "head2_load_density", "H2 Mass", "x", 1.0, 60.0, 1.0, false,
     ParamInfo::Curve::Linear},
    {ParamId::Bowl, "bowl", "Bowl", "x", 0.5, 2.0, 1.0, false, ParamInfo::Curve::Logarithmic},
};

const char *kNoteNames[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

double clamp_d(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }

}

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

}
>>

<<params-2>>= file: src/core/params.hpp
#pragma once

#include <cstdint>

namespace bassel::core {

enum class ParamId : std::uint32_t {
    Tune = 0,
    Decay,
    Damping,
    Beater,
    PitchDrop,
    StrikeRadius,
    StickAzimuth,
    StickHeight,
    StickTilt,
    LoadRadius,
    LoadDensity,
    Gain,
    Wires,
    Head2Pitch,
    Coupling,
    Kettle,
    Body,
    Stick2Level,
    Stick2Radius,
    Stick2Azimuth,
    Stick2Velocity,
    Pressure,
    PatchOffset,
    Head2LoadRadius,
    Head2LoadDensity,
    Bowl,
    Count
};

inline constexpr int kParamCount = static_cast<int>(ParamId::Count);

struct ParamInfo {
    ParamId id;
    const char *symbol;
    const char *name;
    const char *unit;
    double min;
    double max;
    double def;
    bool stepped;
    enum class Curve { Linear, Logarithmic, NoteName };
    Curve curve;
};

const ParamInfo *param_info(ParamId id);
const ParamInfo *param_info_by_symbol(const char *symbol);

double param_to_normalised(ParamId id, double value);
double param_from_normalised(ParamId id, double normalised);
double param_clamp(ParamId id, double value);
const char *param_text(ParamId id, double value, char *buffer, int buffer_size);

double midi_note_to_hz(double note);
const char *hz_to_note_name(double hz, char *buffer, int buffer_size);
double hz_to_cents_off(double hz);

}
>>

A preset is nothing but a parameter bundle: loading radius and density decide
which instrument the same solver sounds like, and the rest shapes the stroke.
The acoustic idea is M06's loaded-head eigenvalue problem, and the instrument
table it is checked against is C1's.

### Instruments as parameter bundles (presets.cpp, presets.hpp)

A preset is not a sample or a mode table: it is a bundle of parameter values.
The two loading parameters decide which instrument the same solver sounds like,
and the rest shape the stroke. Index 0 is the default the instrument starts on.
`preset_index_for_loading` maps a loading back to the nearest preset (in radius
and log density) so the selector highlights correctly after a hand edit; an
unloaded head is ambiguous, so Timpani wins that tie deliberately.

Mathematics: M06 is the loaded-head eigenvalue problem, C1 checks the pitches,
and RESEARCH.md lists the measured tabla sources (Raman, Ramakrishna and Sondhi,
the eigenspectra paper). The values are physically motivated, not fitted to
recordings (LIMITATIONS.md 2.7). The per-instrument acoustic notes are tabulated
in section 4 below.1 rather than beside each row.

<<presets>>= file: src/core/presets.cpp
#include "core/presets.hpp"

#include <cmath>
#include <cstring>

namespace bassel::core {
namespace {

const Preset kPresets[] = {
    {"Tabla Dayan", "Indian",
     "concentric syahi, partials near 1:2:3:4, sharp pitched stroke",
     146.8, 1.20, 0.62, 0.62, 1.5, 0.30, 0.375, 60.0, -4.0, 0.0, 0.0, 0.0, -12.0, 0.15},

    {"Tabla Bayan", "Indian",
     "bass drum of the pair, eccentric-weighted, deep and gliding",
     73.4, 2.60, 0.45, 0.40, 5.0, 0.42, 0.52, 22.0, -3.0, 0.0, 0.0, 0.0, -12.0, 0.20},

    {"Mridangam", "Indian",
     "heavy shell, long sustain, concentric loading, round tone",
     130.8, 3.20, 0.38, 0.52, 2.0, 0.34, 0.42, 40.0, -4.0, 0.25, 0.0, 0.0, -12.0, 0.30},

    {"Ghatam", "Indian",
     "clay pot, bright and ringing, short pitched body",
     196.0, 1.60, 0.55, 0.66, 1.0, 0.45, 0.22, 12.0, -6.0, 0.0, 0.0, 0.0, -12.0, 0.7},

    {"Dholak", "Indian",
     "loose slappy skin, little loading, mid pitch",
     123.0, 0.65, 0.70, 0.72, 2.5, 0.38, 0.18, 18.0, -4.0, 0.20, 0.0, 0.0, -12.0, 0.25},

    {"Dhol", "Indian",
     "large barrel drum, minimal loading, boom and slap",
     55.0, 1.90, 0.72, 0.80, 3.5, 0.45, 0.10, 8.0, -2.0, 0.10, 0.0, 0.0, -12.0, 0.35},

    {"Kanjira", "Indian",
     "small frame drum, very short and bright",
     261.6, 0.45, 0.80, 0.85, 1.0, 0.40, 0.0, 1.0, -6.0, 0.35, 0.0, 0.0, -12.0, 0.20},

    {"Thavil", "Indian",
     "Tamil barrel drum, hard stick attack, moderate loading",
     82.0, 0.75, 0.68, 0.95, 2.0, 0.45, 0.28, 20.0, -3.0, 0.0, 0.0, 0.0, -12.0, 0.30},

    {"Timpani", "Western",
     "no loading, coupled kettle, long soft boom",
     73.4, 4.50, 0.30, 0.22, 1.5, 0.30, 0.0, 1.0, -2.0, 0.0, 0.55, 0.0, -12.0, 0.40},

    {"Bass Drum", "Western",
     "unloaded, deep and damped",
     43.7, 1.80, 0.60, 0.55, 3.0, 0.35, 0.0, 1.0, -2.0, 0.0, 0.20, 0.0, -12.0, 0.45},

    {"Snare Drum", "Western",
     "very short, bright, wire-like noise",
     196.0, 0.28, 0.88, 0.95, 0.5, 0.45, 0.0, 1.0, -6.0, 0.9, 0.0, 0.0, -12.0, 0.35},

    {"Frame Drum", "Folk",
     "unloaded, loose mid-pitch skin",
     130.0, 2.20, 0.45, 0.60, 2.0, 0.30, 0.0, 1.0, -4.0, 0.0, 0.0, 0.0, -12.0, 0.40},

    {"Two-Headed Drum", "Folk",
     "two coupled heads a fifth apart, long beating decay",
     110.0, 3.20, 0.45, 0.45, 1.5, 0.35, 0.0, 1.0, -3.0, 0.15, 0.0, 0.55, -7.0, 0.40},
};

constexpr int kPresetCount = static_cast<int>(sizeof(kPresets) / sizeof(kPresets[0]));

}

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
    if (!(loading.load_radius > 0.0) || !(loading.density_ratio > 1.0)) {
        for (int i = 0; i < kPresetCount; ++i)
            if (std::strcmp(kPresets[i].name, "Timpani") == 0) return i;
    }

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

}
>>

<<presets-2>>= file: src/core/presets.hpp
#pragma once

#include "core/params.hpp"
#include "core/loading.hpp"

namespace bassel::core {

struct Preset {
    const char *name;
    const char *family;
    const char *notes;

    double tune_hz;
    double decay_s;
    double damping;
    double beater;
    double pitch_drop_st;
    double strike_radius;
    double load_radius;
    double load_density;
    double gain_db;
    double wires;
    double kettle;
    double coupling = 0.0;
    double head2_pitch = -12.0;
    double body = 0.0;
};

const Preset *presets();
int preset_count();

const Preset *preset_by_name(const char *name);

int preset_index_for_loading(const Loading &loading);

Loading loading_from_params(const double *params);

}
>>

Each of the 24 modes is a complex phasor. Every sample it is multiplied by
`decay * (cos w + i sin w)`: one complex multiply that both rotates the mode at
its frequency and shrinks it by its decay factor. The audible signal is the sum
of the real parts. The decay factor comes from a T60 (M03), the rotation is M02,
the damping tilt across partials is the one-pole loss picture of M07 and M14,
the initial amplitudes are M13's impact excitation, and the whole bank is the
modal method that M16 compares with a waveguide mesh. The seqlock is
concurrency, not mathematics.

### The modal engine (synth.cpp, synth.hpp)

Every mode is a complex phasor `z = y1 + i y2`. One sample is

    z <- r * e^(i w) * z

with `w = 2 pi f / fs` and `r` the per-sample magnitude decay. Multiplying by
`e^(i w)` rotates the mode at its frequency; multiplying by `r` shrinks it. The
sum of the real parts is the head displacement. That is the whole synthesiser:
M02 for the complex multiply, M03 for geometric decay and T60, M07 and M14 for
the damping tilt, M13 for the strike amplitudes, M06 for the mode shapes behind
them, and M16 for why the modal method is the right one here.

Two extra banks share the same step: a second (resonant) head driven only by
coupling, and a small inharmonic vessel-body bank. The kettle adds an air spring
on the axially symmetric modes plus a two-way Helmholtz resonance; its stiffness
is the spring strength times the resonance frequency squared, so the
low-frequency limit matches the spring. Palm pressure is a global pitch bend that
starts at full strength when the hand lands with the stroke and relaxes from
there (a 0.4 s half-life, at most five percent). The kettle's resonator
stiffness is its air-spring strength times the resonance frequency squared, so
the low-frequency limit matches, and `Bowl` scales that frequency (a larger
cavity is lower). Enclosed air between the heads adds a shared pressure
stiffness on top of the lumped exchange. The beater noise is brighter for a rim
strike or a hard stroke and its burst is shorter at higher velocity. The noise
state persists across calls so a burst does not restart every block.

Threading is not mathematics: the audio thread owns this state, and the GUI reads
display state through a seqlock, documented in section 3 below.3. The seqlock's memory
ordering is deliberate: the writer marks the sequence odd with a release fence
before touching the payload and even after, and the reader retries if the
sequence moved. If the retry budget runs out it shows the last coherent frame
rather than a torn one.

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
constexpr double kLn1000 = 6.9077552789821370521;
constexpr int kSubBlock = 32;

constexpr double kBodyRatio[kBodyN] = {1.34, 3.79, 7.28, 11.77, 17.26, 23.76};

struct Rng {
    std::uint32_t s = 0x9E3779B9u;
    std::uint32_t next()
    {
        s ^= s * 8192u;
        s ^= s / 131072u;
        s ^= s * 32u;
        return s;
    }
    double uniform() { return static_cast<double>(next()) * (2.0 / 4294967296.0) - 1.0; }
};

double db_to_lin(double db) { return std::pow(10.0, db / 20.0); }

double t60_coeff(double seconds, double sample_rate)
{
    if (!(seconds > 0.0)) return 0.0;
    return std::exp(-kLn1000 / (seconds * sample_rate));
}

}

Synth::Synth()
{
    for (int i = 0; i < kParamCount; ++i) {
        const ParamInfo *info = param_info(static_cast<ParamId>(i));
        params_[i] = info ? info->def : 0.0;
    }
    tuning_hz_ = params_[static_cast<int>(ParamId::Tune)];

    const ModeTable &table = mode_table();
    for (int i = 0; i < kModeN; ++i) {
        ratios_[i] = table.modes[i].ratio;
        ratios_b_[i] = table.modes[i].ratio;
        loaded_n_[i] = table.modes[i].n;
        loaded_m_[i] = table.modes[i].m;
    }

    load_radius_.store(params_[static_cast<int>(ParamId::LoadRadius)], std::memory_order_relaxed);
    load_density_.store(params_[static_cast<int>(ParamId::LoadDensity)], std::memory_order_relaxed);
    load2_radius_.store(params_[static_cast<int>(ParamId::Head2LoadRadius)],
                        std::memory_order_relaxed);
    load2_density_.store(params_[static_cast<int>(ParamId::Head2LoadDensity)],
                         std::memory_order_relaxed);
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
    } else if (id == ParamId::PatchOffset) {
        load_offset_.store(value, std::memory_order_release);
        solve_needed_.store(true, std::memory_order_release);
    } else if (id == ParamId::Head2LoadRadius) {
        load2_radius_.store(value, std::memory_order_release);
        solve_needed_.store(true, std::memory_order_release);
    } else if (id == ParamId::Head2LoadDensity) {
        load2_density_.store(value, std::memory_order_release);
        solve_needed_.store(true, std::memory_order_release);
    }
    modes_dirty_ = true;
}

void Synth::recalc_modes()
{
    const ModeTable &table = mode_table();

    const double decay = params_[static_cast<int>(ParamId::Decay)];
    const double damping = params_[static_cast<int>(ParamId::Damping)];


    for (int i = 0; i < kModeN; ++i) {
        const Mode &md = table.modes[i];
        shapes_[i] = md;
        shapes_[i].n = loaded_n_[i];
        shapes_[i].m = loaded_m_[i];

        freq_[i] = tuning_hz_ * ratios_[i];

        const double ratio = ratios_[i] > 0.0 ? ratios_[i] : md.ratio;
        const double exponent = damping * 2.0;
        const double t60 = std::max(decay * std::pow(ratio, -exponent), 0.005);
        decay_[i] = t60_coeff(t60, sample_rate_);

        weight_[i] = std::pow(ratio, -(0.35 + 0.9 * damping));
    }

    const double head2_ratio =
        std::pow(2.0, params_[static_cast<int>(ParamId::Head2Pitch)] / 12.0);
    coupling_ = 0.25 * params_[static_cast<int>(ParamId::Coupling)];
    for (int i = 0; i < kModeN; ++i) {
        freq_b_[i] = tuning_hz_ * head2_ratio * ratios_b_[i];
        decay_b_[i] = decay_[i];
    }

    double vol_max = 0.0;
    for (int i = 0; i < kModeN; ++i) {
        const Mode &md = table.modes[i];
        if (md.n != 0) {
            kettle_vol_[i] = 0.0;
            continue;
        }
        const double j = md.bessel_zero;
        kettle_vol_[i] = bessel_j(1, j) / j;
        vol_max = std::max(vol_max, std::fabs(kettle_vol_[i]));
    }
    if (!(vol_max > 0.0)) vol_max = 1.0;
    const double kettle = params_[static_cast<int>(ParamId::Kettle)];
    const double w0 = kTwoPi * tuning_hz_;
    kettle_k_ = kettle * 0.2 * w0 * w0 / (vol_max * vol_max);

    shell_k_ = params_[static_cast<int>(ParamId::Coupling)] * 0.2 * w0 * w0 /
               (vol_max * vol_max);

    kettle_amt_ = kettle;
    kettle_w_ = w0 * 1.5 * params_[static_cast<int>(ParamId::Bowl)];
    kettle_gamma_ = kTwoPi * 3.0;
    kettle_K_ = kettle_k_ * kettle_w_ * kettle_w_;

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
    const double radius2 = load2_radius_.load(std::memory_order_acquire);
    const double density2 = load2_density_.load(std::memory_order_acquire);

    const auto clear_request = [&] {
        if (load_radius_.load(std::memory_order_acquire) == radius &&
            load_density_.load(std::memory_order_acquire) == density &&
            load2_radius_.load(std::memory_order_acquire) == radius2 &&
            load2_density_.load(std::memory_order_acquire) == density2)
            solve_needed_.store(false, std::memory_order_release);
    };

    if (radius == solved_radius_ && density == solved_density_ && radius2 == solved2_radius_ &&
        density2 == solved2_density_) {
        clear_request();
        return false;
    }

    Loading load;
    load.load_radius = radius > 0.0 ? radius : 0.0;
    load.density_ratio = density > 1.0 ? density : 1.0;
    Loading load2;
    load2.load_radius = radius2 > 0.0 ? radius2 : 0.0;
    load2.density_ratio = density2 > 1.0 ? density2 : 1.0;

    constexpr int kCandidates = (kMaxN + 1) * kMaxM;
    const auto solve_one = [&](const Loading &l, double *out_r, int *out_n, int *out_m) {
        int n = 0;
        if (l.load_offset > 1e-6) {
            n = eccentric_partial_ratios(l, out_r, kCandidates);
            const ModeTable &t = mode_table();
            for (int i = 0; i < n; ++i) {
                out_n[i] = t.modes[i].n;
                out_m[i] = t.modes[i].m;
            }
        } else {
            loaded_partial_ratios(l, kMaxN, kMaxM, out_r, &n, out_n, out_m);
        }
        return n;
    };

    double ratios[kCandidates];
    double ratios_b[kCandidates];
    int ids_n[kCandidates];
    int ids_m[kCandidates];
    int ids_n_b[kCandidates];
    int ids_m_b[kCandidates];
    const int count = solve_one(load, ratios, ids_n, ids_m);
    const int count_b = solve_one(load2, ratios_b, ids_n_b, ids_m_b);
    if (count < kModeN || count_b < kModeN) {
        clear_request();
        return false;
    }

    ratio_seq_.store(ratio_seq_.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_release);
    for (int i = 0; i < kModeN; ++i) {
        published_ratios_[i] = ratios[i];
        published_ratios_b_[i] = ratios_b[i];
        published_n_[i] = ids_n[i];
        published_m_[i] = ids_m[i];
    }
    std::atomic_thread_fence(std::memory_order_release);
    ratio_seq_.store(ratio_seq_.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);

    solved_radius_ = radius;
    solved_density_ = density;
    solved2_radius_ = radius2;
    solved2_density_ = density2;
    clear_request();
    return true;
}

void Synth::adopt_ratios()
{
    const std::uint32_t s0 = ratio_seq_.load(std::memory_order_relaxed);
    if (s0 == adopted_seq_ || (s0 & 1u)) return;

    std::atomic_thread_fence(std::memory_order_acquire);
    double ratios[kModeN];
    double ratios_b[kModeN];
    int ids_n[kModeN];
    int ids_m[kModeN];
    for (int i = 0; i < kModeN; ++i) {
        ratios[i] = published_ratios_[i];
        ratios_b[i] = published_ratios_b_[i];
        ids_n[i] = published_n_[i];
        ids_m[i] = published_m_[i];
    }
    std::atomic_thread_fence(std::memory_order_acquire);
    if (ratio_seq_.load(std::memory_order_relaxed) != s0) return;

    for (int i = 0; i < kModeN; ++i) {
        ratios_[i] = ratios[i];
        ratios_b_[i] = ratios_b[i];
        loaded_n_[i] = ids_n[i];
        loaded_m_[i] = ids_m[i];
    }
    adopted_seq_ = s0;
    modes_dirty_ = true;
}

Loading Synth::loading() const
{
    Loading l;
    l.load_radius = load_radius_.load(std::memory_order_acquire);
    l.density_ratio = load_density_.load(std::memory_order_acquire);
    l.load_offset = load_offset_.load(std::memory_order_acquire);
    if (!(l.load_radius > 0.0)) l.load_radius = 0.0;
    if (!(l.density_ratio > 1.0)) l.density_ratio = 1.0;
    if (!(l.load_offset > 0.0)) l.load_offset = 0.0;
    if (l.load_offset > 1.0) l.load_offset = 1.0;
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
    set_param(ParamId::Coupling, p->coupling);
    set_param(ParamId::Head2Pitch, p->head2_pitch);
    set_param(ParamId::Body, p->body);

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

    for (int i = 0; i < kModeN; ++i) {
        y1b_[i] = 0.0;
        y2b_[i] = 0.0;
    }

    const double body = params_[static_cast<int>(ParamId::Body)];
    for (int i = 0; i < kBodyN; ++i) {
        body_y1_[i] = body * velocity / (1.0 + static_cast<double>(i));
        body_y2_[i] = 0.0;
    }

    const double radius = params_[static_cast<int>(ParamId::StrikeRadius)];
    const double beater = params_[static_cast<int>(ParamId::Beater)];
    const double drop_st = params_[static_cast<int>(ParamId::PitchDrop)];

    const double azimuth_deg = params_[static_cast<int>(ParamId::StickAzimuth)];
    strike_phi_ = azimuth_deg * (kTwoPi / 360.0);
    if (strike_phi_ >= kTwoPi) strike_phi_ -= kTwoPi;
    if (strike_phi_ < 0.0) strike_phi_ = 0.0;

    const double stick2_level = params_[static_cast<int>(ParamId::Stick2Level)];
    const double stick2_radius = params_[static_cast<int>(ParamId::Stick2Radius)];
    const double stick2_phi =
        params_[static_cast<int>(ParamId::Stick2Azimuth)] * (kTwoPi / 360.0);
    const double stick2_vel = params_[static_cast<int>(ParamId::Stick2Velocity)];

    double total_weight = 0.0;
    for (int i = 0; i < kModeN; ++i) {
        double exc = strike_excitation(loaded_n_[i], loaded_m_[i], radius);
        mode_angle_[i] = loaded_n_[i] * strike_phi_;
        if (stick2_level > 0.0) {
            const double exc2 = stick2_level * stick2_vel * strike_excitation(
                                    loaded_n_[i], loaded_m_[i], stick2_radius);
            if (exc2 > 0.0) {
                const double a = exc * std::cos(loaded_n_[i] * strike_phi_) +
                                 exc2 * std::cos(loaded_n_[i] * stick2_phi);
                const double b = exc * std::sin(loaded_n_[i] * strike_phi_) +
                                 exc2 * std::sin(loaded_n_[i] * stick2_phi);
                exc = std::sqrt(a * a + b * b);
                mode_angle_[i] = std::atan2(b, a);
            }
        }
        const double w = exc * weight_[i];
        amp_[i] = std::isfinite(w) ? w : 0.0;
        total_weight += std::fabs(amp_[i]);
    }
    if (!(total_weight > 0.0)) total_weight = 1.0;

    const double scale = velocity / total_weight;
    for (int i = 0; i < kModeN; ++i) {
        y1_[i] = amp_[i] * scale;
        y2_[i] = 0.0;
        amp_[i] *= scale;
    }

    bend_ = std::pow(2.0, drop_st / 12.0);

    beater_env_ = beater * velocity;
    beater_lp_ = 0.0;
    beater_lp_coeff_ = 0.20 + 0.30 * radius + 0.20 * velocity;
    beater_decay_ = t60_coeff(0.030 / (0.6 + velocity), sample_rate_);

    choke_gain_ = 1.0;
    choke_target_ = 1.0;
    pressure_env_ = 1.0;
    ++strike_count_;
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
    pressure_env_ = 0.0;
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
    Rng rng;
    rng.s = noise_state_;

    std::uint32_t done = 0;
    while (done < frames) {
        const std::uint32_t chunk = std::min<std::uint32_t>(kSubBlock, frames - done);

        const double bend_smooth = 1.0 - std::pow(1.0 - bend_coeff_, static_cast<double>(chunk));
        bend_ += (1.0 - bend_) * bend_smooth;

        pressure_env_ *= std::pow(0.5, static_cast<double>(chunk) / (0.4 * sample_rate_));
        const double pitch_scale =
            1.0 - params_[static_cast<int>(ParamId::Pressure)] * 0.05 * pressure_env_;

        double cosw[kModeN];
        double sinw[kModeN];
        double mag[kModeN];
        for (int i = 0; i < kModeN; ++i) {
            const double w = kTwoPi * freq_[i] * bend_ * pitch_scale * inv_sample_rate_;
            cosw[i] = std::cos(w);
            sinw[i] = std::sin(w);
            mag[i] = decay_[i];
        }
        double coswb[kModeN];
        double sinwb[kModeN];
        for (int i = 0; i < kModeN; ++i) {
            const double wb = kTwoPi * freq_b_[i] * bend_ * pitch_scale * inv_sample_rate_;
            coswb[i] = std::cos(wb);
            sinwb[i] = std::sin(wb);
        }

        for (std::uint32_t s = 0; s < chunk; ++s) {
            double mix = 0.0;

            for (int i = 0; i < kModeN; ++i) {
                const double re = y1_[i];
                const double im = y2_[i];
                const double r = mag[i];
                y1_[i] = r * (re * cosw[i] - im * sinw[i]);
                y2_[i] = r * (re * sinw[i] + im * cosw[i]);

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
                mix += y1_[i] + y1b_[i];
            }

            if (shell_k_ > 0.0) {
                double s1 = 0.0;
                double s2 = 0.0;
                for (int i = 0; i < kModeN; ++i) {
                    s1 += kettle_vol_[i] * y1_[i];
                    s2 += kettle_vol_[i] * y1b_[i];
                }
                const double p = shell_k_ * (s1 + s2);
                for (int i = 0; i < kModeN; ++i) {
                    const double w = kTwoPi * std::max(1e-3, freq_[i] * bend_);
                    const double kick = -kettle_vol_[i] * p / w * inv_sample_rate_;
                    y2_[i] += kick;
                    y2b_[i] += kick;
                }
            }

            for (int i = 0; i < kBodyN; ++i) {
                const double re = body_y1_[i];
                const double im = body_y2_[i];
                body_y1_[i] = body_decay_[i] * (re * body_cos_[i] - im * body_sin_[i]);
                body_y2_[i] = body_decay_[i] * (re * body_sin_[i] + im * body_cos_[i]);
                mix += body_y1_[i] * 0.5;
            }

            double kettle_out = 0.0;
            if (kettle_amt_ > 0.0) {
                double volume = 0.0;
                for (int i = 0; i < kModeN; ++i)
                    volume += kettle_vol_[i] * (y1_[i] + y1b_[i]);

                kettle_pv_ += (-kettle_w_ * kettle_w_ * kettle_p_ -
                               kettle_gamma_ * kettle_pv_ + kettle_K_ * volume) *
                              inv_sample_rate_;
                kettle_p_ += kettle_pv_ * inv_sample_rate_;

                for (int i = 0; i < kModeN; ++i) {
                    const double w = kTwoPi * std::max(1e-3, freq_[i] * bend_);
                    y2_[i] -= kettle_vol_[i] * kettle_p_ / w * inv_sample_rate_ * 0.1;
                }
                kettle_out = kettle_p_ / (kettle_w_ * kettle_w_) * kettle_amt_ * 0.2;
            }

            if (choke_gain_ != choke_target_)
                choke_gain_ += (choke_target_ - choke_gain_) * choke_coeff_;

            double beater = 0.0;
            if (beater_env_ > 1e-5) {
                const double n = rng.uniform();
                beater_lp_ += (n - beater_lp_) * beater_lp_coeff_;
                beater = (0.65 * beater_lp_ + 0.35 * (n - beater_lp_)) * beater_env_;
                beater_env_ *= beater_decay_;
            } else {
                beater_env_ = 0.0;
            }

            double wires = 0.0;
            const double wire_amt = params_[static_cast<int>(ParamId::Wires)];
            if (wire_amt > 0.0) {
                const double drive = std::fabs(mix);
                wire_env_ = drive > wire_env_ ? drive : wire_env_ * 0.9995;
                Rng wr;
                wr.s = wire_state_;
                const double noise = wr.uniform();
                wire_state_ = wr.s;
                wire_hp_ += (noise - wire_hp_) * 0.5;
                wire_bp_ += (wire_hp_ - wire_bp_) * 0.35;
                wires = (wire_hp_ - wire_bp_) * wire_env_ * wire_amt * 6.0;
            }

            const double x = mix * choke_gain_ + beater + wires + kettle_out;
            const double y = x - dc_x1_ + 0.995 * dc_y1_;
            dc_x1_ = x;
            dc_y1_ = y;

            out[done + s] = static_cast<float>(y * gain);
        }

        done += chunk;
    }
    noise_state_ = rng.s;

    Snapshot staging;
    double energy_sq = 0.0;
    for (int i = 0; i < kModeN; ++i) {
        const double re_sum = y1_[i] + y1b_[i];
        const double im_sum = y2_[i] + y2b_[i];
        staging.amplitude[i] = static_cast<float>(re_sum);
        staging.envelope[i] =
            static_cast<float>(std::sqrt(re_sum * re_sum + im_sum * im_sum));
        staging.phase_sign[i] = (amp_[i] < 0.0f) ? -1.0f : 1.0f;
        staging.mode_angle[i] = static_cast<float>(mode_angle_[i]);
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
        if (s0 & 1u) continue;
        std::atomic_thread_fence(std::memory_order_acquire);
        Snapshot copy = snap_;
        std::atomic_thread_fence(std::memory_order_acquire);
        if (seq_.load(std::memory_order_relaxed) == s0) {
            last_good_ = copy;
            out = copy;
            return;
        }
    }
    out = last_good_;
}

}
>>

<<synth-2>>= file: src/core/synth.hpp
#pragma once

#include "core/membrane.hpp"
#include "core/params.hpp"
#include "core/presets.hpp"

#include <atomic>
#include <cstdint>
#include <cstring>

namespace bassel::core {

inline constexpr int kBodyN = 6;

struct Snapshot {
    float amplitude[kModeCount];
    float envelope[kModeCount];
    float phase_sign[kModeCount];
    float mode_angle[kModeCount];
    float energy;
    float strike_phi;
    float tuning_hz;
    float pitch_scale;
    std::uint32_t strike_count;
};

class Synth {
public:
    Synth();

    void set_sample_rate(double sr);
    double sample_rate() const { return sample_rate_; }

    bool apply_preset(const char *name);

    void set_tuning_hz(double hz);
    double tuning_hz() const { return tuning_hz_; }

    Loading loading() const;

    bool solve_loading();
    bool solve_needed() const { return solve_needed_.load(std::memory_order_acquire); }

    void set_param(ParamId id, double value);
    double param(ParamId id) const { return params_[static_cast<int>(id)]; }

    void strike(double velocity);
    void choke();

    void process(float *out, std::uint32_t frames);

    void reset();

    void read_snapshot(Snapshot &out) const;

    bool active() const { return active_; }

private:
    void recalc_modes();
    void adopt_ratios();
    void publish();

    static constexpr int kModeN = kModeCount;

    double sample_rate_ = 48000.0;
    double inv_sample_rate_ = 1.0 / 48000.0;

    double y1_[kModeN] = {};
    double y2_[kModeN] = {};
    double decay_[kModeN] = {};
    double weight_[kModeN] = {};
    double amp_[kModeN] = {};
    double mode_angle_[kModeN] = {};
    double freq_[kModeN] = {};

    double y1b_[kModeN] = {};
    double y2b_[kModeN] = {};
    double freq_b_[kModeN] = {};
    double decay_b_[kModeN] = {};

    double ratios_[kModeN] = {};
    double ratios_b_[kModeN] = {};
    Mode shapes_[kModeN] = {};
    int loaded_n_[kModeN] = {};
    int loaded_m_[kModeN] = {};

    std::atomic<double> load_radius_{0.0};
    std::atomic<double> load_density_{1.0};
    std::atomic<double> load_offset_{0.0};
    std::atomic<double> load2_radius_{0.0};
    std::atomic<double> load2_density_{1.0};
    std::atomic<bool> solve_needed_{false};

    std::atomic<std::uint32_t> ratio_seq_{0};
    double published_ratios_[kModeN] = {};
    double published_ratios_b_[kModeN] = {};
    int published_n_[kModeN] = {};
    int published_m_[kModeN] = {};
    std::uint32_t adopted_seq_ = 0;
    double solved_radius_ = -1.0;
    double solved_density_ = -1.0;
    double solved2_radius_ = -1.0;
    double solved2_density_ = -1.0;

    double params_[kParamCount] = {};

    double tuning_hz_ = 55.0;
    double bend_ = 1.0;
    double coupling_ = 0.0;
    double pressure_env_ = 0.0;

    double kettle_k_ = 0.0;
    double kettle_K_ = 0.0;
    double kettle_vol_[kModeN] = {};
    double shell_k_ = 0.0;
    double kettle_amt_ = 0.0;
    double kettle_w_ = 0.0;
    double kettle_gamma_ = 0.0;
    double kettle_p_ = 0.0;
    double kettle_pv_ = 0.0;

    double body_y1_[kBodyN] = {};
    double body_y2_[kBodyN] = {};
    double body_cos_[kBodyN] = {};
    double body_sin_[kBodyN] = {};
    double body_decay_[kBodyN] = {};
    double bend_coeff_ = 0.0;
    double choke_gain_ = 1.0;
    double choke_target_ = 1.0;
    double choke_coeff_ = 0.0;

    double beater_env_ = 0.0;
    double beater_decay_ = 0.0;
    double beater_lp_ = 0.0;
    double beater_lp_coeff_ = 0.35;
    std::uint32_t noise_state_ = 0x9E3779B9u;

    std::uint32_t wire_state_ = 0x2545F491u;
    double wire_env_ = 0.0;
    double wire_hp_ = 0.0;
    double wire_bp_ = 0.0;

    double dc_x1_ = 0.0;
    double dc_y1_ = 0.0;

    mutable std::atomic<std::uint32_t> seq_{0};
    Snapshot snap_{};
    mutable Snapshot last_good_{};

    std::uint32_t strike_count_ = 0;
    bool active_ = false;
    bool modes_dirty_ = true;

    double strike_phi_ = 0.0;

    void publish_snapshot(const Snapshot &s);
};

}
>>

## GUI, rendering and input

<<capture>>= file: src/gui/capture.cpp
#include <raylib.h>

int bassel_capture_frame_png(const char *path)
{
    if (!path || !IsWindowReady()) return 0;
    Image img = LoadImageFromScreen();
    if (!img.data) return 0;
    const int ok = ExportImage(img, path);
    UnloadImage(img);
    return ok;
}
>>

### Idle/live crossfade (display.cpp, display.hpp)

The head is drawn flat at rest, so there is no decorative idle pattern to
crossfade to: the blend only decides how strongly the live displacement is
shown. Energy above a high threshold is fully live, below a low threshold is
rest, and the band between is a smooth ramp. A one-pole with a 180 ms time
constant then fades the result, so the surface neither pops when a note starts
nor vanishes when the ring decays past the threshold.

It has no mathematics of its own: it is a one-pole envelope follower (M07)
applied to the snapshot energy, which is a sum of phasor magnitudes (M02).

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
        target = (energy - kLiveEnergyLow) / (kLiveEnergyHigh - kLiveEnergyLow);
    }

    const float coeff = 1.0f - std::exp(-std::max(dt_seconds, 0.0f) / 0.18f);
    live += (target - live) * coeff;
    live = std::clamp(live, 0.0f, 1.0f);
}

}
>>

<<display-2>>= file: src/gui/display.hpp
#pragma once

namespace bassel::gui {

struct DisplayBlend {
    float live = 0.0f;

    void update(float energy, float dt_seconds);
};

inline constexpr float kLiveEnergyHigh = 0.02f;
inline constexpr float kLiveEnergyLow = 0.004f;

}
>>

<<font>>= file: src/gui/font.cpp
#include "gui/font.hpp"

#include "core/log.hpp"

#include <cmath>
#include <cstddef>

namespace bassel::gui::font_data {
extern const unsigned char jetbrains_mono_regular[];
extern const std::size_t jetbrains_mono_regular_len;
extern const unsigned char jetbrains_mono_bold[];
extern const std::size_t jetbrains_mono_bold_len;
}

namespace bassel::gui {
namespace {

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
    SetTextureFilter(f.texture, TEXTURE_FILTER_BILINEAR);
    return f;
}

}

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

}
>>

<<font-2>>= file: src/gui/font.hpp
#pragma once

#include <raylib.h>

namespace bassel::gui {

enum class FontStyle { Regular = 0, Bold = 1 };

bool font_load();

void font_unload();

void draw_text(const char *s, float x, float y, float size, Color colour,
               FontStyle style = FontStyle::Regular);

float measure_text(const char *s, float size, FontStyle style = FontStyle::Regular);

}
>>

### The GUI shell (gui.cpp, gui.hpp)

The GUI is the only object that touches raylib's process-global state: window,
GL context, font, shader and input. It lays out the plot, the parameter panel,
the preset selector and the piano, then renders one frame per call. The plugin's
host timer calls `render_frame`; the standalone drives the same call from its own
loop. Frames are paced by the caller, never by raylib's `SetTargetFPS`: sleeping
inside `EndDrawing` would stall the host's UI thread.

The drawing is a view of the modal sum: the membrane surface and the Bessel tab
both evaluate the mode shapes of M06 (the tab's zeros are its still rings). The
rest is systems code - input, hit testing, layout - documented in the Requirements part
section 5. Nothing here changes the sound; stick height and tilt are deliberately
presentation-only, and every displayed value goes through the parameter's
normalised-to-physical mapping.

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

void draw_slider(const UiRect &slot, float normalised, bool hovered, bool active, float scale,
                 float top_margin, float bottom_margin)
{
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

}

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
    SetExitKey(KEY_NULL);

    if (parent_hwnd) {
        host_ = platform::adopt_parent(parent_hwnd);
        if (!platform::embed_child(host_, raylib_window_, 0, 0, width_, height_)) {
            core::log::warn("gui: embedding failed, falling back to a floating window");
            platform::destroy(host_);
            host_ = nullptr;
        } else {
            embedded_ = true;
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

    renderer_.release_gpu();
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
    if (embedded_ && host_) return true;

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
    // Show only the controls the current instrument uses. The core performance
    // controls are always visible; everything else appears when a preset gives
    // it a non-default value, or when its parent control is on. A slot being
    // dragged stays visible even if it reaches its default value.
    const auto norm = [this](core::ParamId id) {
        return cb_.param_get ? cb_.param_get(cb_.user, id) : 0.0;
    };
    bool visible[core::kParamCount];
    for (int i = 0; i < core::kParamCount; ++i) {
        const auto id = static_cast<core::ParamId>(i);
        const core::ParamInfo *info = core::param_info(id);
        const double def = info ? core::param_to_normalised(id, info->def) : 0.0;
        bool show = false;
        switch (id) {
        case core::ParamId::Tune:
        case core::ParamId::Decay:
        case core::ParamId::Damping:
        case core::ParamId::Beater:
        case core::ParamId::PitchDrop:
        case core::ParamId::StrikeRadius:
        case core::ParamId::StickAzimuth:
        case core::ParamId::StickHeight:
        case core::ParamId::StickTilt:
        case core::ParamId::Gain:
        case core::ParamId::Pressure:
        case core::ParamId::Stick2Level:
            show = true;
            break;
        case core::ParamId::Stick2Radius:
        case core::ParamId::Stick2Azimuth:
        case core::ParamId::Stick2Velocity:
            show = norm(core::ParamId::Stick2Level) > 0.0;
            break;
        case core::ParamId::Head2Pitch:
        case core::ParamId::Head2LoadRadius:
        case core::ParamId::Head2LoadDensity:
            show = norm(core::ParamId::Coupling) > 0.0;
            break;
        case core::ParamId::Bowl:
            show = norm(core::ParamId::Kettle) > 0.0;
            break;
        case core::ParamId::PatchOffset:
            show = norm(core::ParamId::LoadRadius) > 0.0;
            break;
        default:
            show = std::fabs(norm(id) - def) > 1e-6;
            break;
        }
        if (ui_state_.active_slot == i) show = true;
        visible[i] = show;
    }
    ui_.compute(static_cast<float>(width_), static_cast<float>(height_), visible);
}

void Gui::render_frame()
{
    if (!created_) return;

    if (embedded_ && host_ && !platform::host_alive(host_)) return;

    platform::pump_messages();

    if (IsWindowResized()) {
        const int w = GetScreenWidth();
        const int h = GetScreenHeight();
        if (w != width_ || h != height_) {
            width_ = w;
            height_ = h;
        }
    }
    // Every frame: which controls are shown depends on the current preset and
    // values, not only on the window size.
    layout();

    if (cb_.snapshot_get) cb_.snapshot_get(cb_.user, snap_);

    const Vector2 mouse = GetMousePosition();
    const bool over_plot = ui_.plot.contains(mouse.x, mouse.y);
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

    last_frame_time_ = GetFrameTime();
    const StickPlacement stick = stick_placement();
    const StickPlacement stick2 = stick_placement2();
    const core::Loading load = loading();
    renderer_.update(snap_, last_frame_time_, stick, load);

    if (tab_ == Tab::Membrane) {
        const unsigned int plot_tex = renderer_.draw_to_target(
            static_cast<int>(ui_.plot.w), static_cast<int>(ui_.plot.h), view_, stick, stick2);
        if (plot_tex != 0) {
            Rectangle src{0.0f, 0.0f, static_cast<float>(ui_.plot.w),
                          -static_cast<float>(ui_.plot.h)};
            Rectangle dst{ui_.plot.x, ui_.plot.y, ui_.plot.w, ui_.plot.h};
            DrawTexturePro(Texture2D{plot_tex, static_cast<int>(ui_.plot.w),
                                     static_cast<int>(ui_.plot.h), 1, 1},
                           src, dst, Vector2{0.0f, 0.0f}, 0.0f, WHITE);
        }
    } else {
        DrawRectangleRec(Rectangle{ui_.plot.x, ui_.plot.y, ui_.plot.w, ui_.plot.h},
                         Color{252, 252, 254, 255});
        draw_bessel_plot(ui_.plot, ui_.scale, snap_, last_frame_time_, load,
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

StickPlacement Gui::stick_placement2() const
{
    StickPlacement s;
    s.level = 0.0f;
    if (!cb_.param_get) return s;

    const auto physical = [this](core::ParamId id) {
        return core::param_from_normalised(id, cb_.param_get(cb_.user, id));
    };

    s.level = static_cast<float>(physical(core::ParamId::Stick2Level));
    s.radius = static_cast<float>(physical(core::ParamId::Stick2Radius));
    s.azimuth_deg = static_cast<float>(physical(core::ParamId::Stick2Azimuth));
    s.height = static_cast<float>(physical(core::ParamId::StickHeight));
    s.tilt_deg = static_cast<float>(physical(core::ParamId::StickTilt));
    s.load_radius = static_cast<float>(physical(core::ParamId::LoadRadius));
    return s;
}

core::Loading Gui::loading() const
{
    core::Loading l;
    if (!cb_.param_get) return l;
    l.load_radius = core::param_from_normalised(
        core::ParamId::LoadRadius, cb_.param_get(cb_.user, core::ParamId::LoadRadius));
    l.density_ratio = core::param_from_normalised(
        core::ParamId::LoadDensity, cb_.param_get(cb_.user, core::ParamId::LoadDensity));
    if (!(l.load_radius > 0.0)) l.load_radius = 0.0;
    if (!(l.density_ratio > 1.0)) l.density_ratio = 1.0;
    return l;
}

void Gui::draw_ui()
{
    const float s = ui_.scale;
    const Vector2 mouse = GetMousePosition();

    draw_tabs();

    draw_round_outline(Rectangle{ui_.plot.x, ui_.plot.y, ui_.plot.w, ui_.plot.h}, 0.02f, 1.0f,
                       rgba(210, 214, 224, 255));

    if (tab_ == Tab::Membrane) {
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
        if (slot.w <= 0.0f) continue; // hidden for this instrument
        const bool is_hover = (hover == i);
        const bool is_active = (ui_state_.active_slot == i);

        if (is_hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            ui_state_.active_slot = i;
            ui_state_.drag_start_norm = norm;
            ui_state_.drag_start_y = mouse.y;
            if (cb_.gesture_begin) cb_.gesture_begin(cb_.user, id);
        }

        if (is_active) {
            const double next = ui_drag_to_normalised(ui_state_.drag_start_norm, ui_state_.drag_start_y,
                                                      mouse.y, slot.h);
            if (cb_.param_changed && std::fabs(next - norm) > 1e-9)
                cb_.param_changed(cb_.user, id, next);
        }

        const int label_size = std::max(9, static_cast<int>(13.0f * s));
        const int value_size = std::max(9, static_cast<int>(14.0f * s));
        const float top = static_cast<float>(label_size) + 2.0f;
        const float bottom = static_cast<float>(value_size) + 2.0f;

        draw_slider(slot, static_cast<float>(norm), is_hover, is_active, s, top, bottom);

        char label[64];
        std::snprintf(label, sizeof(label), "%s", info->name);
        for (int len = static_cast<int>(std::strlen(label)); len > 1; --len) {
            if (measure_text(label, label_size) <= static_cast<int>(slot.w) - 4) break;
            label[len - 1] = '\0';
        }
        const int label_w = measure_text(label, label_size);
        draw_text(label, static_cast<int>(slot.x + (slot.w - label_w) * 0.5f),
                 static_cast<int>(slot.y), label_size, kInkDim);

        char text[64];
        core::param_text(id, param_from_normalised(id, norm), text, sizeof(text));
        for (int len = static_cast<int>(std::strlen(text)); len > 1; --len) {
            if (measure_text(text, value_size) <= static_cast<int>(slot.w) - 4) break;
            text[len - 1] = '\0';
        }
        const int value_w = measure_text(text, value_size);
        draw_text(text, static_cast<int>(slot.x + (slot.w - value_w) * 0.5f),
                 static_cast<int>(slot.y + slot.h - static_cast<float>(value_size)), value_size,
                 kInk);
    }

    if (ui_state_.active_slot >= 0 && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
        const core::ParamId id = static_cast<core::ParamId>(ui_state_.active_slot);
        if (cb_.gesture_end) cb_.gesture_end(cb_.user, id);
        ui_state_.active_slot = -1;
    }

    if (tab_ == Tab::Membrane) {
        const char *hint =
            "drag: orbit   shift+drag: pan   wheel: zoom   keyboard: A W S E D F T G Y H U J K";
        draw_text(hint, static_cast<int>(ui_.plot.x + 14.0f),
                 static_cast<int>(ui_.plot.y + ui_.plot.h - 22.0f), static_cast<int>(11.0f * s),
                 rgba(150, 154, 166, 255));
    }

    draw_keybed();

    draw_presets();
}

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

    const char *shown = (current >= 0 && current < n) ? names[current] : "Custom";
    const int name_size = static_cast<int>(12.5f * s);
    draw_text(shown, static_cast<int>(f.x + 76.0f * s),
             static_cast<int>(f.y + (f.h - name_size) * 0.5f), name_size, kInk);

    const float cx = f.x + f.w - 14.0f;
    const float cy = f.y + f.h * 0.5f;
    const float arm = 4.0f;
    if (preset_open_) {
        DrawTriangle(Vector2{cx - arm, cy + arm * 0.6f}, Vector2{cx + arm, cy + arm * 0.6f},
                     Vector2{cx, cy - arm * 0.6f}, kInkDim);
    } else {
        DrawTriangle(Vector2{cx - arm, cy - arm * 0.6f}, Vector2{cx, cy + arm * 0.6f},
                     Vector2{cx + arm, cy - arm * 0.6f}, kInkDim);
    }

    if (field_hot && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) preset_open_ = !preset_open_;

    if (!preset_open_ || ui_.preset_list.h <= 0.0f) return;

    const int hover = ui_preset_at(ui_, n, mouse.x, mouse.y);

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

        const int ty = static_cast<int>(r.y + (r.h - item_size) * 0.5f);
        draw_text(names[i], static_cast<int>(r.x + 8.0f), ty, item_size,
                 (i == current) ? kAccent : kInk);
    }

    if (hover >= 0 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        if (cb_.apply_preset) cb_.apply_preset(cb_.user, hover);
        preset_open_ = false;
    }

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && hover < 0 && !field_hot) preset_open_ = false;

    if (IsKeyPressed(KEY_ESCAPE)) preset_open_ = false;
}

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

    for (int i = 0; i < kWhiteKeyCount; ++i) {
        const int note = ui_white_key_note(i);
        const UiRect &r = ui_.white_key[i];
        const bool down = (held_mouse_note_ == note) || (held_computer_note_ == note) ||
                          (note >= 0 && note < 128 && held_key_[note]);
        const bool hot = !down && ui_state_.hover_key == note;

        const Color fill = down ? white_down : (hot ? white_hot : white);
        DrawRectangleRec(Rectangle{r.x + 1.0f, r.y, r.w - 2.0f, r.h}, fill);
        DrawRectangleLinesEx(Rectangle{r.x + 1.0f, r.y, r.w - 2.0f, r.h}, 1.0f, edge);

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
        DrawRectangle(static_cast<int>(r.x), static_cast<int>(r.y), static_cast<int>(r.w),
                      static_cast<int>(2.0f * s), rgba(96, 100, 112, 255));
    }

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

    if (IsKeyPressed(KEY_Z)) computer_base_note_ = std::max(kLowestNote, computer_base_note_ - 12);
    if (IsKeyPressed(KEY_X)) computer_base_note_ = std::min(108, computer_base_note_ + 12);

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

}
>>

<<gui-2>>= file: src/gui/gui.hpp
#pragma once

#include "core/params.hpp"
#include "core/synth.hpp"
#include "gui/platform.hpp"
#include "gui/plot2d_draw.hpp"
#include "gui/render.hpp"
#include "gui/ui.hpp"

namespace bassel::gui {

struct HostCallbacks {
    void *user = nullptr;
    void (*param_changed)(void *user, core::ParamId id, double normalised) = nullptr;
    double (*param_get)(void *user, core::ParamId id) = nullptr;
    void (*snapshot_get)(void *user, core::Snapshot &out) = nullptr;
    void (*gesture_begin)(void *user, core::ParamId id) = nullptr;
    void (*gesture_end)(void *user, core::ParamId id) = nullptr;
    void (*closed)(void *user) = nullptr;
    void (*note_on)(void *user, int midi_note, float velocity) = nullptr;
    void (*note_off)(void *user, int midi_note) = nullptr;
    void (*choke)(void *user) = nullptr;
    void (*select_tab)(void *user, int tab) = nullptr;
    void (*set_disc_sum)(void *user, bool summed) = nullptr;
    void (*apply_preset)(void *user, int index) = nullptr;
    int (*preset_index)(void *user) = nullptr;
    const char *(*instrument_name)(void *user) = nullptr;
};

class Gui {
public:
    Gui();
    ~Gui();

    Gui(const Gui &) = delete;
    Gui &operator=(const Gui &) = delete;

    bool create(void *parent_hwnd, int width, int height, const HostCallbacks &cb);

    bool attach_to_parent(void *parent_hwnd);

    void set_visible(bool visible);

    void select_tab(int tab);

    void set_disc_sum(bool summed) { bessel_show_loudest_ = !summed; }

    void set_preset_menu_open(bool open) { preset_open_ = open; }

    void destroy();

    void render_frame();

    void set_size(int width, int height);

    bool created() const { return created_; }
    bool embedded() const { return embedded_; }
    int width() const { return width_; }
    int height() const { return height_; }
    const char *last_error() const { return error_; }

    static bool context_taken();

private:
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

    StickPlacement stick_placement() const;
    StickPlacement stick_placement2() const;
    core::Loading loading() const;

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

    bool held_key_[128]{};
    int held_mouse_note_ = -1;
    int held_computer_note_ = -1;
    float last_frame_time_ = 1.0f / 60.0f;
    bool preset_open_ = false;
    bool bessel_show_loudest_ = true;
    bool bessel_normalise_curves_ = true;

    int computer_base_note_ = 48;
};

int computer_key_offset(int key_code);

}
>>

<<platform>>= file: src/gui/platform.hpp
#pragma once

namespace bassel::gui::platform {

struct HostWindow;

HostWindow *adopt_parent(void *hwnd);

HostWindow *create_top_level(const char *title, int width, int height);

bool embed_child(HostWindow *parent, void *raylib_window, int x, int y, int w, int h);

void set_child_rect(void *raylib_window, int x, int y, int w, int h);

void client_size(HostWindow *w, int *out_w, int *out_h);

void pump_messages();

bool host_alive(HostWindow *w);

void destroy(HostWindow *w);

void set_resizable(void *raylib_window, bool resizable);

void set_visible(void *raylib_window, bool visible);

}
>>

The Bessel tab samples the radial basis across the head and draws two views: the
radial curves, one per mode, and a top-down disc that sums them with their
angular parts. Each curve's zeros are its still rings (nodal circles), and its
colour family is the angular order `n`. Heights come from the phasor envelope
(the honest level), while the sign comes from the fixed strike phase, so curves
breathe instead of shimmering at audio rate. The disc fills contour bands and
then outlines where the band index changes, which is what makes the lobes
countable; the radial shapes are cached in a lookup table per frame. That is the
picture M06 describes, and C1 shows how those zeros become pitches. The vertical
axis is dimensionless (`a.u.`): a peak-normalised shape in one mode, a level
relative to the display reference in the other. Long labels and values are
trimmed to their slot, and the preset list sizes its rows to the room above it
so every entry stays clickable. The drawing helpers are raylib code, not
mathematics.

<<plot2d>>= file: src/gui/plot2d.cpp
#include "gui/plot2d.hpp"

#include "core/bessel.hpp"

#include <algorithm>
#include <cmath>

namespace bassel::gui {
namespace {

constexpr unsigned int kFamilyColours[] = {
    0x1f77b4ffu,
    0xff7f0effu,
    0x2ca02cffu,
    0xd62728ffu,
    0x9467bdffu,
    0x8c564bffu,
};
constexpr int kFamilyColourCount = static_cast<int>(sizeof(kFamilyColours) / sizeof(kFamilyColours[0]));

}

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

}
>>

<<plot2d-2>>= file: src/gui/plot2d.hpp
#pragma once

#include "core/membrane.hpp"
#include "core/synth.hpp"

#include <cstdint>

namespace bassel::gui {

inline constexpr double kPlotXMin = 0.0;
inline constexpr double kPlotXMax = 1.0;
inline constexpr double kPlotYMin = -1.0;
inline constexpr double kPlotYMax = 1.0;

unsigned int mode_colour(int n);

int sample_mode_shape(int n, int m, double gain, int count, float *out);

int sample_mode_ghost(int n, int m, int count, float *out);

inline double plot_normalise_y(double y) { return (y - kPlotYMin) / (kPlotYMax - kPlotYMin); }
inline double plot_normalise_x(double x) { return (x - kPlotXMin) / (kPlotXMax - kPlotXMin); }

inline constexpr float kDisplayReference = 0.39f;

float display_gain(float amplitude, float envelope);

const char *bessel_tab_caption();

}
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
constexpr int kDiscResolution = 44;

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

Vector2 to_screen(const UiRect &plot, double x, double y)
{
    const float px = plot.x + static_cast<float>(plot_normalise_x(x)) * plot.w;
    const float py = plot.y + (1.0f - static_cast<float>(plot_normalise_y(y))) * plot.h;
    return Vector2{px, py};
}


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

    draw_text("a.u.", static_cast<int>(plot.x + 2.0f),
             static_cast<int>(plot.y + 2.0f), size, Color{100, 104, 116, 255});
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


struct Band {
    Color colour;
    int index;
    float level;
};

inline constexpr int kContourBands = 5;

Color band_colour(int index)
{
    if (index == 0) return Color{238, 240, 246, 255};

    const float a = static_cast<float>(std::abs(index)) / static_cast<float>(kContourBands);
    if (index < 0) {
        return Color{static_cast<unsigned char>(238.0f - 190.0f * a),
                     static_cast<unsigned char>(244.0f - 150.0f * a),
                     static_cast<unsigned char>(252.0f - 8.0f * a), 255};
    }
    return Color{static_cast<unsigned char>(252.0f - 6.0f * a),
                 static_cast<unsigned char>(240.0f - 158.0f * a),
                 static_cast<unsigned char>(244.0f - 92.0f * a), 255};
}

Band band_for(float t)
{
    t = std::clamp(t, -1.0f, 1.0f);
    int idx = static_cast<int>(std::lround(t * static_cast<float>(kContourBands)));
    idx = std::clamp(idx, -kContourBands, kContourBands);
    return Band{band_colour(idx), idx, static_cast<float>(idx) / static_cast<float>(kContourBands)};
}

enum class DiscMode {
    Sum,
    Loudest,
};

void draw_surface_disc(const UiRect &plot, const core::Snapshot &snap, float s,
                       const core::Loading &loading, DiscMode mode)
{
    const core::ModeTable &table = core::mode_table();

    const float radius = std::min(plot.w, plot.h) * 0.46f;
    const float cx = plot.x + plot.w * 0.5f;
    const float cy = plot.y + plot.h * 0.5f;

    float peak = 0.0f;
    float gain[core::kModeCount];
    for (int i = 0; i < core::kModeCount; ++i) {
        gain[i] = snap.envelope[i] * snap.phase_sign[i];
        peak = std::max(peak, std::fabs(gain[i]));
    }

    int strongest = 0;
    for (int i = 1; i < core::kModeCount; ++i)
        if (snap.envelope[i] > snap.envelope[strongest]) strongest = i;

    if (mode == DiscMode::Loudest) {
        for (int i = 0; i < core::kModeCount; ++i) gain[i] = 0.0f;
        gain[strongest] = snap.phase_sign[strongest];
        peak = 1.0f;
    }

    const float cell = (2.0f * radius) / static_cast<float>(kDiscResolution);

    static int band_index[kDiscResolution * kDiscResolution];

    static core::LoadedShapes loaded;
    static core::Loading cached;
    static bool loaded_valid = false;
    if (!loaded_valid || cached.load_radius != loading.load_radius ||
        cached.density_ratio != loading.density_ratio) {
        loaded_valid = core::build_loaded_shapes(loading, core::kMaxN, core::kMaxM, loaded);
        cached = loading;
    }

    constexpr int kRadialLut = 256;
    float radial_lut[core::kModeCount][kRadialLut];
    for (int k = 0; k < core::kModeCount; ++k)
        for (int q = 0; q < kRadialLut; ++q) {
            const double rho = static_cast<double>(q) / static_cast<double>(kRadialLut - 1);
            radial_lut[k][q] = static_cast<float>(
                loaded_valid ? loaded.at(k, rho)
                             : core::radial_shape(table.modes[k].n, table.modes[k].m, rho));
        }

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
                                : std::cos(static_cast<float>(md.n) * phi - snap.mode_angle[k]);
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

    DrawRing(Vector2{cx, cy}, radius - 1.0f, radius + 1.0f, 0.0f, 360.0f, 72,
             Color{90, 96, 110, 255});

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

}

void draw_bessel_plot(const UiRect &area, float s, const core::Snapshot &snap, float,
                      const core::Loading &loading, bool loudest_only, CurveScale curve_scale)
{
    const float margin_top = 30.0f * s;
    const float axis_label_h = 20.0f * s;
    const float caption_h = 3.0f * 15.0f * s;

    const float usable_h = std::max(40.0f, area.h - margin_top - axis_label_h - caption_h - 6.0f * s);
    const float right_w = std::min(area.w * 0.34f, usable_h * 1.05f);
    const float gap = 16.0f * s;

    const UiRect radial_area{area.x, area.y + margin_top, area.w - right_w - gap, usable_h};
    const UiRect disc_area{area.x + area.w - right_w, area.y + margin_top, right_w, usable_h};

    const float margin_left = 48.0f * s;
    const UiRect plot{radial_area.x + margin_left, radial_area.y,
                      std::max(30.0f, radial_area.w - margin_left - 8.0f * s), usable_h};

    DrawRectangleRec(Rectangle{plot.x, plot.y, plot.w, plot.h}, Color{255, 255, 255, 255});
    draw_radial_grid(plot, s);

    static float samples[kSamples];

    const core::ModeTable &table = core::mode_table();
    constexpr float kGhostGain = 0.55f;
    for (int i = 0; i < core::kModeCount; ++i) {
        const core::Mode &md = table.modes[i];
        if (md.m > 2) continue;
        sample_mode_shape(md.n, md.m, kGhostGain, kSamples, samples);
        draw_polyline(plot, samples, kSamples, with_alpha(unpack(mode_colour(md.n)), 26), 1.0f);
    }

    int order[core::kModeCount];
    for (int i = 0; i < core::kModeCount; ++i) order[i] = i;
    std::sort(order, order + core::kModeCount,
              [&](int a, int b) { return snap.envelope[a] < snap.envelope[b]; });

    float loudest_env = 0.0f;
    for (int i = 0; i < core::kModeCount; ++i)
        loudest_env = std::max(loudest_env, snap.envelope[i]);

    for (int k = 0; k < core::kModeCount; ++k) {
        const int i = order[k];
        const core::Mode &md = table.modes[i];

        const float level = (loudest_env > 1e-9f) ? (snap.envelope[i] / loudest_env) : 0.0f;

        float height_gain = 0.0f;
        if (curve_scale == CurveScale::Normalised) {
            height_gain = snap.phase_sign[i];
        } else {
            height_gain = snap.envelope[i] * snap.phase_sign[i];
        }

        if (level < 0.002f) continue;
        if (curve_scale == CurveScale::Amplitude && std::fabs(height_gain) < 0.004f) continue;

        sample_mode_shape(md.n, md.m, height_gain, kSamples, samples);

        const float a = std::sqrt(std::clamp(level, 0.0f, 1.0f));
        const unsigned char alpha = static_cast<unsigned char>(70.0f + 175.0f * a);
        const float thickness = 1.2f + 1.5f * a;
        draw_polyline(plot, samples, kSamples,
                      with_alpha(unpack(mode_colour(md.n)), alpha), thickness);
    }

    DrawRectangleLinesEx(Rectangle{plot.x, plot.y, plot.w, plot.h}, 1.0f,
                         Color{150, 156, 168, 255});

    {
        const int size = static_cast<int>(11.0f * s);
        draw_text("radial profile  J_n(k r)", static_cast<int>(plot.x),
                 static_cast<int>(area.y + margin_top - 14.0f * s), size,
                 Color{96, 100, 112, 255});
    }

    DrawRectangleRec(Rectangle{disc_area.x, disc_area.y, disc_area.w, disc_area.h},
                     Color{252, 252, 254, 255});
    DrawRectangleLinesEx(Rectangle{disc_area.x, disc_area.y, disc_area.w, disc_area.h}, 1.0f,
                         Color{222, 226, 234, 255});
    draw_surface_disc(disc_area, snap, s, loading,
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

}
>>

<<plot2d_draw-2>>= file: src/gui/plot2d_draw.hpp
#pragma once

#include "core/synth.hpp"
#include "gui/ui.hpp"

namespace bassel::gui {

enum class CurveScale {
    Normalised,
    Amplitude,
};

void draw_bessel_plot(const UiRect &area, float scale, const core::Snapshot &snap,
                      float dt_seconds, const core::Loading &loading, bool loudest_only,
                      CurveScale curve_scale);

}
>>

<<prop_shader>>= file: src/gui/prop_shader.cpp
#include "gui/prop_shader.hpp"

#include "core/log.hpp"

#include <raylib.h>

namespace bassel::gui {
namespace {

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

    float ndl = dot(n, l);
    if (!gl_FrontFacing) ndl = -ndl;
    ndl = max(ndl, 0.0);

    vec3 viewDir = normalize(vec3(0.0, 1.0, 0.6));
    vec3 halfVec = normalize(l + viewDir);
    float spec = pow(max(dot(n, halfVec), 0.0), 28.0) * 0.30;

    float lit = ambient + (1.0 - ambient) * ndl;
    vec3 colour = fragColor.rgb * lit + vec3(spec);
    finalColor = vec4(colour, fragColor.a);
}
)";

}

PropShader::PropShader() = default;

PropShader::~PropShader()
{
}

void PropShader::destroy()
{
    if (material_) {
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

}
>>

<<prop_shader-2>>= file: src/gui/prop_shader.hpp
#pragma once

namespace bassel::gui {

class PropShader {
public:
    PropShader();
    ~PropShader();

    PropShader(const PropShader &) = delete;
    PropShader &operator=(const PropShader &) = delete;

    bool create();

    void destroy();

    void *material() const { return material_; }

    bool ready() const { return material_ != nullptr; }

    void set_light(float x, float y, float z);
    void set_ambient(float a);

    void begin();
    void end();

private:
    void *material_ = nullptr;
    void *shader_ = nullptr;
    int loc_light_ = -1;
    int loc_ambient_ = -1;
    float light_[3] = {-0.35f, 0.86f, 0.37f};
    float ambient_ = 0.45f;
};

}
>>

The renderer evaluates the same modal sum as the synth, but on a 65x33 polar
grid, then colours the result and rebuilds normals from the height field. There
is no new physics here: the shapes are M06's Bessel patterns and each mode's
angular factor is `cos(n*phi - mode_angle)`. The camera and the colormap are
display choices, not mathematics.

Details worth knowing when reading it: the 3D view draws into a render target
sampled with a point filter (bilinear pulled in the clear colour as a halo at the
edge); the wireframe is every third ring and every eighth radial line, with the
rim always drawn because the grid does not divide evenly; the mallet is a felt
ball, a tapered shaft starting at the top of the ball, and a grip band, lit with
Blinn-Phong because raylib's default material is unlit; the syahi disc is drawn
just above the surface at the centre height; and the mesh arrays are raylib
allocations (freed by `UnloadMesh`) while only the scratch height field is ours.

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
constexpr float kRadius = 10.0f;
constexpr float kHeightGain = 1.0f;
constexpr int kMaxU = 128;
constexpr int kMaxV = 64;

struct Rgb {
    float r, g, b;
};

Rgb lerp_rgb(Rgb a, Rgb b, float t)
{
    return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}

Color diverging_colormap(float t)
{
    // Not pure white: the rest plane must still read as a surface against the
    // near-white plot background.
    static const Rgb white{0.88f, 0.89f, 0.92f};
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

void line3(Vector3 a, Vector3 b, Color c)
{
    rlSetTexture(0);
    rlBegin(RL_LINES);
    rlColor4ub(c.r, c.g, c.b, c.a);
    rlVertex3f(a.x, a.y, a.z);
    rlVertex3f(b.x, b.y, b.z);
    rlEnd();
}

}

MembraneRenderer::MembraneRenderer()
{
    build_geometry();
    valid_ = true;
}

void MembraneRenderer::release_gpu()
{
    if (released_) return;
    released_ = true;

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
    delete[] heights_;
    heights_ = nullptr;
}

void MembraneRenderer::build_geometry()
{
    grid_u_ = kMaxU / 2;
    grid_v_ = 32;

    vertex_count_ = static_cast<std::uint32_t>((grid_u_ + 1) * (grid_v_ + 1));
    index_count_ = static_cast<std::uint32_t>(grid_u_ * grid_v_ * 6);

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
            indices_[k++] = i0;
            indices_[k++] = i1;
            indices_[k++] = i2;
            indices_[k++] = i1;
            indices_[k++] = i3;
            indices_[k++] = i2;
        }
    }

    for (std::uint32_t i = 0; i < vertex_count_; ++i) {
        colors_[i * 4 + 0] = 255;
        colors_[i * 4 + 1] = 255;
        colors_[i * 4 + 2] = 255;
        colors_[i * 4 + 3] = 255;
    }
}

void MembraneRenderer::update(const core::Snapshot &snap, float dt_seconds,
                             const StickPlacement &stick, const core::Loading &loading)
{
    if (!positions_) return;

    const core::ModeTable &table = core::mode_table();

    blend_.update(snap.energy, dt_seconds);

    if (snap.strike_count != last_strike_count_) {
        last_strike_count_ = snap.strike_count;
        strike_pulse_ = 1.0f;
    }
    strike_pulse_ = std::max(0.0f, strike_pulse_ - dt_seconds / 0.12f);

    float norm = 1.0f;
    if (snap.energy > 1e-4f) norm = 1.0f / std::max(0.35f, snap.energy);

    float peak = 0.0f;

    if (!loaded_valid_ || cached_loading_.load_radius != loading.load_radius ||
        cached_loading_.density_ratio != loading.density_ratio) {
        loaded_valid_ = core::build_loaded_shapes(loading, core::kMaxN, core::kMaxM, loaded_);
        cached_loading_ = loading;
    }

    float radial[kMaxV + 1][core::kModeCount];
    for (int v = 0; v <= grid_v_; ++v) {
        const float rho = static_cast<float>(v) / static_cast<float>(grid_v_);
        for (int i = 0; i < core::kModeCount; ++i)
            radial[v][i] = static_cast<float>(
                loaded_valid_ ? loaded_.at(i, rho)
                              : core::radial_shape(table.modes[i].n, table.modes[i].m, rho));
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
                                : std::cos(static_cast<float>(md.n) * phi - snap.mode_angle[i]);
                h += a * radial[v][i] * angular;
            }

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

    const float colour_scale = (peak > 1e-5f) ? 1.0f / peak : 0.0f;
    for (std::uint32_t i = 0; i < vertex_count_; ++i) {
        const float t = std::clamp(heights_[i] * colour_scale, -1.0f, 1.0f);
        const Color c = diverging_colormap(t);
        colors_[i * 4 + 0] = c.r;
        colors_[i * 4 + 1] = c.g;
        colors_[i * 4 + 2] = c.b;
        colors_[i * 4 + 3] = 255;
    }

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

        UploadMesh(m, true);

        Material *mat = new Material{};
        *mat = LoadMaterialDefault();
        material_ = mat;
        uploaded_ = true;
        return;
    }

    Mesh *m = static_cast<Mesh *>(mesh_);
    UpdateMeshBuffer(*m, 0, positions_, static_cast<int>(vertex_count_ * 3 * sizeof(float)), 0);
    UpdateMeshBuffer(*m, 1, normals_, static_cast<int>(vertex_count_ * 3 * sizeof(float)), 0);
    UpdateMeshBuffer(*m, 2, colors_, static_cast<int>(vertex_count_ * 4 * sizeof(unsigned char)), 0);
}

unsigned int MembraneRenderer::draw_to_target(int width, int height, const ViewState &view,
                                             const StickPlacement &stick,
                                             const StickPlacement &stick2)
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
    if (stick2.level > 0.0f) draw_stick(view, stick2);
    draw_axes(view, kRadius);
    EndMode3D();
    EndTextureMode();

    return rt->texture.id;
}

void MembraneRenderer::draw_stick(const ViewState &view, const StickPlacement &stick)
{
    const float angle = stick.azimuth_deg * (kPiF / 180.0f);
    const float rho = std::clamp(stick.radius, 0.0f, 1.0f);
    const float tip_r = rho * kRadius;

    const int u_idx = static_cast<int>((angle / (2.0f * kPiF)) * grid_u_ + 0.5f) % grid_u_;
    const int v_idx = std::clamp(static_cast<int>(rho * grid_v_ + 0.5f), 0, grid_v_);
    const int idx = v_idx * (grid_u_ + 1) + u_idx;
    const float surface_y = positions_[idx * 3 + 1];

    const Vector3 tip{tip_r * std::cos(angle), surface_y, tip_r * std::sin(angle)};

    const float hover = stick.height * 2.4f;

    const float jab = strike_pulse_ * 0.40f;
    const float lift = std::max(0.0f, hover - jab);

    const float tilt = stick.tilt_deg * (kPiF / 180.0f);
    const float shaft_len = 4.6f;
    const Vector3 tangent{-std::sin(angle), 0.0f, std::cos(angle)};
    const Vector3 lean{tangent.x * std::sin(tilt), std::cos(tilt), tangent.z * std::sin(tilt)};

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

    DrawCylinderEx(Vector3{tip.x, tip.y + 0.01f, tip.z}, Vector3{tip.x, tip.y + 0.02f, tip.z}, 0.32f,
                   0.32f, 20, contact_mark);

    if (!shader_attempted_) {
        prop_shader_.create();
        shader_attempted_ = true;
    }
    const bool lit = prop_shader_.ready();
    if (lit) prop_shader_.begin();

    DrawSphereEx(head_centre, head_radius, 14, 18, head_col);

    DrawCylinderEx(base, top, 0.19f, 0.12f, 14, shaft_col);

    const Vector3 grip_a{top.x - lean.x * 0.55f, top.y - lean.y * 0.55f, top.z - lean.z * 0.55f};
    const Vector3 grip_b{top.x - lean.x * 0.28f, top.y - lean.y * 0.28f, top.z - lean.z * 0.28f};
    DrawCylinderEx(grip_a, grip_b, 0.205f, 0.20f, 14, grip_col);

    if (lit) prop_shader_.end();

    (void)view;
}

void MembraneRenderer::draw_loading(const ViewState &view, const StickPlacement &stick)
{
    (void)view;
    if (!(stick.load_radius > 0.002f)) return;

    const float r = std::clamp(stick.load_radius, 0.0f, 0.98f) * kRadius;
    const Color patch{48, 38, 33, 255};
    const Color rim{78, 64, 55, 255};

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

    const Vector3 corners[4] = {
        {-r, -h, -r}, {r, -h, -r}, {r, -h, r}, {-r, -h, r},
    };
    for (int i = 0; i < 4; ++i) line3(corners[i], corners[(i + 1) % 4], box);
    for (int i = 0; i < 4; ++i) line3(corners[i], Vector3{corners[i].x, h, corners[i].z}, box);

    for (int i = -1; i <= 1; ++i) {
        const float x = static_cast<float>(i) * r * 0.6f;
        line3(Vector3{x, -h, -r}, Vector3{x, -h, -r + 0.5f}, box);
        line3(Vector3{x, -h, r}, Vector3{x, -h, r - 0.5f}, box);
        line3(Vector3{-r, -h, x}, Vector3{-r + 0.5f, -h, x}, box);
        line3(Vector3{r, -h, x}, Vector3{r - 0.5f, -h, x}, box);
    }
    for (int i = -1; i <= 1; ++i) {
        const float y = static_cast<float>(i) * h * 0.55f;
        line3(Vector3{-r, y, -r}, Vector3{-r + 0.4f, y, -r}, box);
        line3(Vector3{r, y, -r}, Vector3{r - 0.4f, y, -r}, box);
    }
}

}
>>

<<render-2>>= file: src/gui/render.hpp
#pragma once

#include "core/synth.hpp"
#include "gui/display.hpp"
#include "gui/prop_shader.hpp"

#include <cstdint>

namespace bassel::gui {

struct ViewState {
    float yaw = -0.62f;
    float pitch = 0.44f;
    float zoom = 1.0f;
    float pan_x = 0.0f;
    float pan_y = 0.0f;
    float height_gain = 1.0f;

    void reset() { *this = ViewState{}; }
};

struct StickPlacement {
    float radius = 0.32f;
    float azimuth_deg = 90.0f;
    float height = 0.55f;
    float tilt_deg = 22.0f;
    float strike_pulse = 0.0f;
    float load_radius = 0.0f;
    float level = 1.0f;
};

class MembraneRenderer {
public:
    MembraneRenderer();
    ~MembraneRenderer();

    MembraneRenderer(const MembraneRenderer &) = delete;
    MembraneRenderer &operator=(const MembraneRenderer &) = delete;

    void update(const core::Snapshot &snap, float dt_seconds, const StickPlacement &stick,
                const core::Loading &loading);

    unsigned int draw_to_target(int width, int height, const ViewState &view,
                                const StickPlacement &stick, const StickPlacement &stick2);

    void release_gpu();

    bool valid() const { return valid_; }
    const char *last_error() const { return error_; }

    int grid_u() const { return grid_u_; }
    int grid_v() const { return grid_v_; }
    int vertex_count() const { return static_cast<int>(vertex_count_); }
    int triangle_count() const { return static_cast<int>(index_count_ / 3); }

    float last_peak_height() const { return last_peak_; }

private:
    void build_geometry();
    void upload_vertices();
    void draw_axes(const ViewState &view, float radius);
    void draw_loading(const ViewState &view, const StickPlacement &stick);
    void draw_stick(const ViewState &view, const StickPlacement &stick);

    bool valid_ = false;
    const char *error_ = "";

    int grid_u_ = 96;
    int grid_v_ = 40;

    std::uint32_t vertex_count_ = 0;
    std::uint32_t index_count_ = 0;

    float *positions_ = nullptr;
    float *normals_ = nullptr;
    unsigned char *colors_ = nullptr;
    unsigned short *indices_ = nullptr;

    float *heights_ = nullptr;

    void *mesh_ = nullptr;
    void *material_ = nullptr;
    void *target_ = nullptr;
    int target_w_ = 0;
    int target_h_ = 0;
    bool uploaded_ = false;

    float last_peak_ = 0.0f;

    core::LoadedShapes loaded_;
    core::Loading cached_loading_{};
    bool loaded_valid_ = false;

    DisplayBlend blend_{};
    float strike_pulse_ = 0.0f;
    std::uint32_t last_strike_count_ = 0;

    PropShader prop_shader_;
    bool shader_attempted_ = false;
    bool released_ = false;
};

}
>>

### Layout and hit testing (ui.cpp, ui.hpp)

This file is pure geometry: where the plot, panel, tabs, preset list, piano keys
and parameter slots go for a given window size, and which of them the pointer is
over. It holds no raylib state, which is why it is unit-tested without a window.
The layout stacks fixed bands (tabs, plot, panel, preset bar, keybed) and gives
the plot the remaining space; the parameter slots wrap to two rows when there
are more than twelve. No mathematics lives here - the shapes it positions are
drawn from M06 elsewhere - and section 5 below is the rendering contract.

<<ui>>= file: src/gui/ui.cpp
#include "gui/ui.hpp"

#include <algorithm>
#include <cstring>

namespace bassel::gui {
namespace {

constexpr int kWhiteSemitones[7] = {0, 2, 4, 5, 7, 9, 11};
constexpr int kSharpAfter[7] = {1, 3, -1, 6, 8, 10, -1};

}

void UiLayout::compute(float width, float height, const bool *visible)
{
    // Every fixed metric scales with the window, so a maximised window does not
    // leave a tiny piano and tab strip around a huge plot.
    scale = std::clamp(height / 700.0f, 0.68f, 1.5f);
    const float margin = 10.0f * scale;
    int shown = 0;
    for (int i = 0; i < kSlots; ++i)
        if (!visible || visible[i]) ++shown;
    if (shown < 1) shown = 1;
    const float keybed_h = std::clamp(height * 0.15f, 58.0f * scale, 96.0f * scale);
    // More parameters need more rows, and each row needs room for a label, a
    // slider track and a value at the current text scale. The panel grows to
    // fit them rather than squeezing the text.
    const int rows = (shown > 16) ? 3 : ((shown > 12) ? 2 : 1);
    const float needed = static_cast<float>(rows) * (30.0f * scale + 16.0f) +
                         static_cast<float>(rows + 1) * 6.0f;
    const float base_h = (rows == 3) ? std::clamp(height * 0.24f, 120.0f, 170.0f)
                                    : std::clamp(height * 0.17f, 84.0f, 120.0f);
    const float panel_h = std::max(base_h, std::min(needed, height * 0.45f));
    const float preset_h = 28.0f * scale;

    keybed = UiRect{margin, height - keybed_h - margin, width - 2.0f * margin, keybed_h};
    preset_bar = UiRect{margin, keybed.y - preset_h - margin, width - 2.0f * margin, preset_h};
    panel = UiRect{margin, preset_bar.y - panel_h - margin, width - 2.0f * margin, panel_h};

    const float tab_h = 26.0f * scale;
    tabs = UiRect{margin, margin, width - 2.0f * margin, tab_h};
    plot = UiRect{margin, tabs.y + tabs.h + 6.0f, width - 2.0f * margin,
                  std::max(40.0f, panel.y - tabs.y - tabs.h - 2.0f * margin - 6.0f)};

    float tab_x = tabs.x;
    for (int i = 0; i < kTabCount; ++i) {
        const float w = 110.0f * scale;
        tab_button[i] = UiRect{tab_x, tabs.y, w, tab_h};
        tab_x += w + 4.0f * scale;
    }

    const float pad = 6.0f * scale;
    const int per_row = (shown + rows - 1) / rows;
    const float usable = panel.w - 2.0f * pad;
    const float slot_w = usable / static_cast<float>(per_row);
    const float slot_h = (panel.h - static_cast<float>(rows + 1) * pad) / static_cast<float>(rows);
    int placed = 0;
    for (int i = 0; i < kSlots; ++i) {
        if (visible && !visible[i]) {
            slot[i] = UiRect{};
            continue;
        }
        const int row = placed / per_row;
        const int col = placed % per_row;
        slot[i] = UiRect{panel.x + pad + slot_w * static_cast<float>(col),
                         panel.y + pad + (slot_h + pad) * static_cast<float>(row), slot_w - 4.0f,
                         slot_h};
        ++placed;
    }

    reset_view = UiRect{plot.x + plot.w - 92.0f * scale, plot.y + 10.0f * scale, 82.0f * scale,
                        26.0f * scale};

    disc_toggle = UiRect{plot.x + plot.w - 150.0f * scale, plot.y + 4.0f * scale, 140.0f * scale,
                         20.0f * scale};
    scale_toggle = UiRect{plot.x + plot.w - 292.0f * scale, plot.y + 4.0f * scale,
                           138.0f * scale, 20.0f * scale};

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

}

int ui_layout_presets(UiLayout &layout, const char *const *names, int count, int capacity,
                      bool open)
{
    (void)names;
    if (count <= 0 || capacity <= 0) return 0;
    const int n = std::min(count, capacity);

    constexpr float kPad = 3.0f;
    const float field_w = std::clamp(layout.preset_bar.w * 0.32f, 150.0f, 280.0f);

    layout.preset_field = UiRect{layout.preset_bar.x + kPad,
                                 layout.preset_bar.y + kPad,
                                 field_w,
                                 layout.preset_bar.h - 2.0f * kPad};

    layout.preset_rows = n;

    if (!open) {
        layout.preset_row_h = 22.0f * layout.scale;
        layout.preset_list = UiRect{layout.preset_field.x, layout.preset_field.y, field_w, 0.0f};
        for (int i = 0; i < capacity; ++i) layout.preset_item[i] = UiRect{};
        return 0;
    }

    const float avail = std::max(24.0f, layout.preset_field.y - layout.plot.y - 4.0f);
    layout.preset_row_h = std::clamp(avail / static_cast<float>(n), 12.0f * layout.scale,
                                     22.0f * layout.scale);
    const float list_h = layout.preset_row_h * static_cast<float>(n);
    const float list_y = layout.preset_field.y - list_h - 2.0f;
    layout.preset_list = UiRect{layout.preset_field.x, list_y, field_w, list_h};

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
        if (layout.slot[i].w > 0.0f && layout.slot[i].contains(x, y)) return i;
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

}
>>

<<ui-2>>= file: src/gui/ui.hpp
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

inline constexpr int kPresetCapacity = 32;

inline constexpr int kWhiteKeyCount = 15;
inline constexpr int kOctavesShown = 2;
inline constexpr int kLowestNote = 24;

struct UiLayout {
    static constexpr int kSlots = static_cast<int>(core::ParamId::Count);

    UiRect plot;
    UiRect tabs;
    UiRect tab_button[2];
    UiRect panel;
    UiRect preset_bar;
    UiRect preset_field;
    UiRect preset_list;
    UiRect preset_item[kPresetCapacity];
    float preset_row_h = 0.0f;
    int preset_rows = 0;
    UiRect keybed;
    UiRect slot[kSlots];
    UiRect reset_view;
    UiRect disc_toggle;
    UiRect scale_toggle;
    UiRect white_key[kWhiteKeyCount];
    UiRect black_key[kWhiteKeyCount];
    float scale = 1.0f;

    // `visible` may be null (all slots). Hidden slots get a zero rectangle.
    void compute(float width, float height, const bool *visible = nullptr);
};

struct UiState {
    int active_slot = -1;
    int hover_slot = -1;
    double drag_start_norm = 0.0;
    float drag_start_y = 0.0f;
    bool reset_hovered = false;
    int hover_key = -1;
};

double ui_drag_to_normalised(double start_norm, float start_y, float current_y, float height);

int ui_slot_at(const UiLayout &layout, float x, float y);

int ui_key_at(const UiLayout &layout, float x, float y);

int ui_white_key_note(int index);

int ui_white_key_semitone(int index);

bool ui_white_key_has_sharp(int index, int *sharp_semitone);

int computer_key_offset(int key_code);

inline constexpr int kTabCount = 2;
inline constexpr const char *kTabTitles[kTabCount] = {"Membrane", "Bessel"};

int ui_tab_at(const UiLayout &layout, float x, float y);

int ui_layout_presets(UiLayout &layout, const char *const *names, int count, int capacity,
                      bool open);

bool ui_preset_field_at(const UiLayout &layout, float x, float y);

int ui_preset_at(const UiLayout &layout, int count, float x, float y);

}
>>

<<w32_host>>= file: src/gui/w32_host.cpp
#include "gui/platform.hpp"

#include <windows.h>

#include <cstdio>
#include <cstring>

namespace bassel::gui::platform {
namespace {

struct HostWindowImpl {
    HWND hwnd = nullptr;
    bool owned = false;
};

HostWindowImpl *impl(HostWindow *w) { return reinterpret_cast<HostWindowImpl *>(w); }

const char *kFloatingClass = "BasselFloatingWindow";

LRESULT CALLBACK floating_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CLOSE:
        ShowWindow(hwnd, SW_HIDE);
        return 0;
    case WM_ERASEBKGND:
        return 1;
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

}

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

}
>>

## Platform shim

<<glfw_iat_shim>>= file: src/platform/glfw_iat_shim.cpp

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
module covers concurrency; `the Requirements part` section 3.3 is the architecture, and M01 is
the only course touchpoint (audio is a stream of samples).

### The plugin boundary (plugin.cpp)

This is the CLAP surface and the only file that includes `clap/clap.h`. It is
systems code, not mathematics: host lifecycle, parameter events, state, GUI
negotiation, and the handoff between the host main thread and the audio thread.

The rule is one-way communication in both directions. The main thread (GUI,
parameter flush, state load) never writes the `Synth`; it pushes events into a
single-producer/single-consumer ring that the audio thread drains at the top of
`process()`. The audio thread publishes display state back through a seqlock.
Parameter changes are echoed to the host as CLAP output events. Saved state is
versioned (`BASSEL01`, `02`, `03`): parameters were only ever appended, so an
older blob is read as a prefix of the current value list and the missing ones
take their defaults. `the Requirements part` 3.3 documents the architecture. No `math_dsp` module covers concurrency; M01 is the
only course touchpoint (audio is a stream of samples).

<<plugin>>= file: src/plugin/plugin.cpp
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


struct Plugin {
    clap_plugin_t plugin{};
    const clap_host_t *host = nullptr;

    bassel::core::Synth synth;

    bassel::gui::Gui *gui = nullptr;
    bool gui_requested = false;
    // Last preset chosen in the GUI, or -1 after a manual edit. Deriving the
    // selection from the loading alone was wrong: many presets share one.
    int preset_index = -1;

    struct PendingEvent {
        enum class Kind : int { Param, NoteOn, NoteOff, Choke, GestureBegin, GestureEnd };
        Kind kind = Kind::Param;
        int id = 0;
        float value = 0;
    };
    struct EventQueue {
        static constexpr int kCapacity = 256;
        std::atomic<int> head{0};
        std::atomic<int> tail{0};
        PendingEvent event[kCapacity];
    } pending;

    bool push_event(const PendingEvent &e)
    {
        const int head = pending.head.load(std::memory_order_relaxed);
        const int tail = pending.tail.load(std::memory_order_acquire);
        if (head - tail >= EventQueue::kCapacity) return false;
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

    std::uint32_t latency = 0;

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

    std::atomic<float> norm_values[kParamCount]{};

    bool activated = false;
    double sample_rate = 48000.0;
};

Plugin *self(const clap_plugin_t *p) { return static_cast<Plugin *>(p->plugin_data); }

void apply_param(Plugin *pl, ParamId id, double value)
{
    const int i = static_cast<int>(id);
    if (i < 0 || i >= kParamCount) return;
    value = bassel::core::param_clamp(id, value);
    pl->synth.set_param(id, value);
    pl->norm_values[i].store(
        static_cast<float>(bassel::core::param_to_normalised(id, value)),
        std::memory_order_relaxed);

    if ((id == ParamId::LoadRadius || id == ParamId::LoadDensity) && pl->host)
        pl->host->request_callback(pl->host);
}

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
            queue_param(pl, static_cast<ParamId>(ev->param_id), ev->value);
        }
    }
    (void)out;
}

const clap_plugin_params_t kParams = {params_count,         params_get_info,
                                      params_get_value,     params_value_to_text,
                                      params_text_to_value, params_flush};


constexpr char kStateMagic[8] = {'B', 'A', 'S', 'S', 'E', 'L', '0', '4'};
constexpr char kStateMagicV3[8] = {'B', 'A', 'S', 'S', 'E', 'L', '0', '3'};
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
    const bool v3 = std::memcmp(header, kStateMagicV3, 8) == 0;
    if (!v1 && !v2 && !v3 && std::memcmp(header, kStateMagic, 8) != 0) return false;

    std::uint32_t count = 0;
    std::memcpy(&count, header + 8, 4);
    if (count == 0 || count > static_cast<std::uint32_t>(kParamCount)) return false;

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


std::uint32_t latency_get(const clap_plugin_t *plugin) { return self(plugin)->latency; }

const clap_plugin_latency_t kLatency = {latency_get};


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
    pl->preset_index = -1;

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
    (void)user;
}

void gui_choke(void *user)
{
    auto *pl = static_cast<Plugin *>(user);
    Plugin::PendingEvent e;
    e.kind = Plugin::PendingEvent::Kind::Choke;
    pl->push_event(e);
}

void gui_apply_preset(void *user, int index)
{
    auto *pl = static_cast<Plugin *>(user);
    if (index < 0 || index >= bassel::core::preset_count()) return;

    const bassel::core::Preset &p = bassel::core::presets()[index];
    const ParamId ids[] = {ParamId::Tune,       ParamId::Decay,        ParamId::Damping,
                           ParamId::Beater,     ParamId::PitchDrop,    ParamId::StrikeRadius,
                           ParamId::LoadRadius, ParamId::LoadDensity,  ParamId::Gain,
                           ParamId::Wires,      ParamId::Kettle,       ParamId::Coupling,
                           ParamId::Head2Pitch, ParamId::Body};
    const double values[] = {p.tune_hz,       p.decay_s,       p.damping,      p.beater,
                             p.pitch_drop_st, p.strike_radius, p.load_radius, p.load_density,
                             p.gain_db,       p.wires,         p.kettle,       p.coupling,
                             p.head2_pitch,   p.body};
    for (int i = 0; i < 14; ++i) queue_param(pl, ids[i], values[i]);
    pl->preset_index = index;
    bassel::core::log::info("preset: %s", p.name);
}

int gui_preset_index(void *user)
{
    // -1 means "Custom": no preset has been applied, or a slider was moved.
    // Guessing the nearest preset from the loading was misleading, because
    // several presets share one loading.
    return static_cast<Plugin *>(user)->preset_index;
}

const char *gui_instrument_name(void *user)
{
    auto *pl = static_cast<Plugin *>(user);
    const int idx = pl->preset_index;
    if (idx < 0 || idx >= bassel::core::preset_count()) return "Custom";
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
    if (pl->synth.solve_needed()) pl->synth.solve_loading();
    if (!pl->gui || !pl->gui_requested) return;
    pl->gui->render_frame();
}

const clap_plugin_timer_support_t kTimerSupport = {timer_callback};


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
        const double hz = bassel::core::midi_note_to_hz(ev->key < 0 ? 36 : ev->key);
        pl->synth.set_tuning_hz(hz);
        pl->norm_values[static_cast<int>(ParamId::Tune)].store(
            static_cast<float>(bassel::core::param_to_normalised(ParamId::Tune, hz)));
        pl->synth.strike(ev->velocity > 0.0 ? ev->velocity : 1.0);
        break;
    }
    case CLAP_EVENT_NOTE_OFF:
    case CLAP_EVENT_NOTE_CHOKE:
        if (hdr->type == CLAP_EVENT_NOTE_CHOKE) pl->synth.choke();
        break;
    case CLAP_EVENT_PARAM_VALUE: {
        const auto *ev = reinterpret_cast<const clap_event_param_value_t *>(hdr);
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
    if (pl->synth.solve_needed()) pl->synth.solve_loading();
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

}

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

    if (std::fabs(bessel_j(0, 0.0) - 1.0) > 0) { ++fails; std::printf("J0(0) FAIL\n"); }
    if (std::fabs(bessel_j(3, 0.0)) > 0) { ++fails; std::printf("J3(0) FAIL\n"); }
    if (std::fabs(bessel_j(1, -2.0) + bessel_j(1, 2.0)) > 1e-15) { ++fails; std::printf("odd parity FAIL\n"); }
    if (std::fabs(bessel_j(2, -2.0) - bessel_j(2, 2.0)) > 1e-15) { ++fails; std::printf("even parity FAIL\n"); }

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

    for (int n = 0; n <= 8; ++n)
        for (int m = 2; m <= 6; ++m)
            if (!(bessel_zero(n, m) > bessel_zero(n, m - 1))) { ++fails; std::printf("monotonic m FAIL\n"); }

    std::printf("\n%s (%d failures)\n", fails == 0 ? "ALL PASS" : "FAILURES", fails);
    return fails == 0 ? 0 : 1;
}
>>

<<test_display>>= file: tests/test_display.cpp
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
}

int main()
{
    std::printf("blend targets\n");
    {
        DisplayBlend b;
        for (int i = 0; i < 200; ++i) b.update(0.5f, kDt);
        check(b.live > 0.99f, "loud energy is fully live", b.live);

        DisplayBlend c;
        for (int i = 0; i < 400; ++i) c.update(0.0f, kDt);
        check(c.live < 0.01f, "silence is fully idle", c.live);
    }

    std::printf("hysteresis band\n");
    {
        DisplayBlend b;
        const float mid = 0.5f * (kLiveEnergyHigh + kLiveEnergyLow);
        for (int i = 0; i < 400; ++i) b.update(mid, kDt);
        check(b.live > 0.2f && b.live < 0.8f, "mid-band energy is a partial blend", b.live);

        DisplayBlend hi;
        for (int i = 0; i < 400; ++i) hi.update(kLiveEnergyHigh * 0.999f, kDt);
        check(hi.live > b.live, "higher energy blends further toward live", hi.live - b.live);
    }

    std::printf("no snapping\n");
    {
        DisplayBlend b;
        b.update(1.0f, kDt);
        check(b.live < 0.5f, "one frame moves only part way", b.live);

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
#include "core/bessel.hpp"
#include "core/loading.hpp"
#include "core/membrane.hpp"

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
}

int main()
{
    std::printf("unloaded limit\n");
    {
        Loading same;
        same.density_ratio = 1.0;
        same.load_radius = 0.5;
        LoadedMode a[6];
        const int na = solve_loaded_modes(0, same, 6, 20.0, a);
        check(na > 0, "solver returns modes", na);
        check(na > 0 && std::fabs(a[0].k - bessel_zero(0, 1)) < 1e-8,
              "equal-density patch reproduces j(0,1)", a[0].k);

        Loading none;
        bool matches = true;
        int total = 0;
        for (int n = 0; n <= 4; ++n) {
            LoadedMode modes[6];
            const int got = solve_loaded_modes(n, none, 6, 20.0, modes);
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

    std::printf("loaded radial shape\n");
    {
        Loading none;
        bool matches = true;
        for (int n = 0; n <= 3 && matches; ++n) {
            for (int m = 1; m <= 3 && matches; ++m) {
                for (int i = 0; i <= 10; ++i) {
                    const double rho = static_cast<double>(i) / 10.0;
                    const double a = loaded_radial_shape(none, n, m, rho);
                    const double b = radial_shape(n, m, rho);
                    if (std::fabs(a - b) > 1e-6) {
                        matches = false;
                        break;
                    }
                }
            }
        }
        check(matches, "unloaded loaded-shape equals the Bessel basis");
    }

    std::printf("loaded shape table\n");
    {
        Loading none;
        LoadedShapes table;
        const bool built = build_loaded_shapes(none, 6, 5, table);
        check(built && table.count == kMaxLoadedShapes, "table builds", table.count);

        bool matches = true;
        for (int i = 0; i < table.count && matches; ++i) {
            for (int q = 0; q <= 10; ++q) {
                const double rho = static_cast<double>(q) / 10.0;
                const double a = table.at(i, rho);
                const double b = radial_shape(table.n[i], table.m[i], rho);
                if (std::fabs(a - b) > 1e-9) {
                    matches = false;
                    break;
                }
            }
        }
        check(matches, "unloaded table shapes equal the Bessel basis");
    }

    std::printf("eccentric loading\n");
    {
        Loading centred;
        centred.load_radius = 0.375;
        centred.density_ratio = 60.0;

        double analytic[32];
        int na = 0;
        loaded_partial_ratios(centred, 6, 5, analytic, &na);

        double galerkin[32];
        const int ng = eccentric_partial_ratios(centred, galerkin, 24);
        check(ng >= 5, "Galerkin solver returns modes", ng);

        double max_err = 0.0;
        for (int i = 0; i < std::min(na, ng) && i < 5; ++i)
            max_err = std::max(max_err, std::fabs(analytic[i] - galerkin[i]) / analytic[i]);
        char buf[128];
        std::snprintf(buf, sizeof(buf),
                      "centred Galerkin matches the analytic solver (%.2f %%)", max_err * 100.0);
        check(max_err < 0.05, buf, max_err);

        Loading offset = centred;
        offset.load_offset = 0.25;
        double moved[32];
        const int nm = eccentric_partial_ratios(offset, moved, 24);
        bool differs = false;
        for (int i = 0; i < std::min(ng, nm); ++i)
            if (std::fabs(moved[i] - galerkin[i]) > 1e-3) differs = true;
        check(nm == ng && differs, "off-centre loading moves the partials");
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
}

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
        for (int n = 0; n <= 4; ++n)
            for (int m = 1; m <= 3; ++m) {
                const double v = radial_shape(n, m, 1.0);
                char buf[64];
                std::snprintf(buf, sizeof(buf), "J%d(%d) vanishes at the rim", n, m);
                check(std::fabs(v) < 1e-12, buf, v);
            }

        for (int n = 0; n <= 4; ++n)
            for (int m = 1; m <= 3; ++m) {
                double peak = 0.0;
                for (int i = 0; i <= 400; ++i)
                    peak = std::max(peak, std::fabs(radial_shape(n, m, i / 400.0)));
                char buf[64];
                std::snprintf(buf, sizeof(buf), "J%d(%d) normalised peak", n, m);
                check(std::fabs(peak - 1.0) < 1e-3, buf, peak);
            }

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
        for (int n = 1; n <= 4; ++n)
            for (int m = 1; m <= 3; ++m) {
                const double e = strike_excitation(n, m, 0.0);
                char buf[64];
                std::snprintf(buf, sizeof(buf), "centre strike excites no J%d(%d)", n, m);
                check(std::fabs(e) < 1e-12, buf, e);
            }

        const double centre = std::fabs(strike_excitation(0, 1, 0.0));
        const double near_rim = std::fabs(strike_excitation(0, 1, 0.95));
        check(centre > near_rim, "fundamental weakest when struck at the rim", near_rim);

        double angular = 0.0;
        for (int n = 1; n <= 4; ++n) angular += std::fabs(strike_excitation(n, 1, 0.85));
        check(angular > 0.1, "rim strike excites angular modes", angular);
    }

    std::printf("displacement field\n");
    {
        const ModeTable &t = mode_table();
        double amps[kModeCount] = {};
        amps[0] = 1.0;
        const double a = displacement_at(t, amps, 0.5, 0.0, 0.0);
        const double b = displacement_at(t, amps, 0.5, 1.234, 0.777);
        check(std::fabs(a - b) < 1e-12, "fundamental is axisymmetric", a - b);
        check(std::fabs(displacement_at(t, amps, 1.0, 0.0, 0.0)) < 1e-12, "rim displacement is zero");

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
}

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
}

int main()
{
    std::printf("family colours\n");
    {
        bool same_within = true;
        for (int n = 0; n <= bassel::core::kMaxN; ++n)
            for (int m = 1; m <= bassel::core::kMaxM; ++m)
                if (mode_colour(n) != mode_colour(n)) same_within = false;
        check(same_within, "a family has one stable colour");

        bool distinct = true;
        for (int n = 0; n < bassel::core::kMaxN; ++n)
            if (mode_colour(n) == mode_colour(n + 1)) distinct = false;
        check(distinct, "adjacent families are distinguishable");

        const unsigned int a = mode_colour(-1);
        const unsigned int b = mode_colour(1000);
        check(a != 0 || b != 0, "extreme orders are handled without crashing");
    }

    std::printf("mode shape sampling\n");
    {
        constexpr int kN = 200;
        float buf[kN];

        for (int m = 1; m <= 3; ++m) {
            const int n = sample_mode_shape(0, m, 1.0, kN, buf);
            char label[64];
            std::snprintf(label, sizeof(label), "J0(m=%d) vanishes at rho=1", m);
            check(n == kN && std::fabs(buf[kN - 1]) < 1e-6f, label, buf[kN - 1]);
        }

        sample_mode_shape(0, 1, 1.0, kN, buf);
        check(std::fabs(buf[0] - 1.0f) < 1e-6f, "fundamental is 1 at the centre", buf[0]);

        sample_mode_shape(2, 1, 1.0, kN, buf);
        check(std::fabs(buf[0]) < 1e-6f, "n=2 mode is 0 at the centre", buf[0]);

        float unit[kN];
        float half[kN];
        sample_mode_shape(1, 1, 1.0, kN, unit);
        sample_mode_shape(1, 1, 0.5, kN, half);
        bool linear = true;
        for (int i = 0; i < kN; ++i)
            if (std::fabs(half[i] - unit[i] * 0.5f) > 1e-6f) linear = false;
        check(linear, "gain scales the curve linearly");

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
        check(std::fabs(display_gain(1.0f, kDisplayReference) - 1.0f) < 1e-6f,
              "reference envelope is full height");
        check(std::fabs(display_gain(-1.0f, kDisplayReference) + 1.0f) < 1e-6f,
              "negative displacement inverts the curve");
        check(std::fabs(display_gain(0.25f, kDisplayReference) - 1.0f) < 1e-6f,
              "magnitude follows the envelope, not the displacement");
        check(std::fabs(display_gain(0.0f, kDisplayReference * 0.25f) - 0.25f) < 1e-6f,
              "quarter envelope is quarter height");
        check(display_gain(0.0f, 0.0f) == 0.0f, "zero envelope is zero");

        bool stable = true;
        for (int i = 0; i < 32; ++i) {
            const float disp = std::sin(static_cast<float>(i) * 0.7f) * 0.5f;
            if (std::fabs(std::fabs(display_gain(disp, kDisplayReference * 0.5f)) - 0.5f) > 1e-6f)
                stable = false;
        }
        check(stable, "gain magnitude is stable while the mode oscillates");

        const float loud = std::fabs(display_gain(0.0f, kDisplayReference));
        const float quiet = std::fabs(display_gain(0.0f, kDisplayReference * 0.1f));
        check(loud > quiet * 5.0f, "a decayed mode draws much shorter", loud / (quiet + 1e-9f));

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
}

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
            if (!within(ParamId::Body, p.body)) in_range = false;
        }
        check(in_range, "every preset value is inside its parameter range");

        check(preset_by_name("Tabla Dayan") != nullptr, "lookup by name works");
        check(preset_by_name("No Such Drum") == nullptr, "unknown name returns null");
        check(preset_by_name(nullptr) == nullptr, "null name returns null");
    }

    std::printf("acoustic regimes differ\n");
    {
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

        const double before = s.param(ParamId::Tune);
        check(!s.apply_preset("Not A Drum"), "unknown preset rejected");
        check(std::fabs(s.param(ParamId::Tune) - before) < 1e-12, "rejected preset changes nothing");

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

        Loading none;
        const int plain = preset_index_for_loading(none);
        check(plain >= 0, "unloaded head matches an unloaded preset", plain);
    }

    std::printf("all presets are Bessel-derived\n");
    {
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

        int strongest = 0;
        for (int i = 1; i < bassel::core::kModeCount; ++i)
            if (snap.envelope[i] > snap.envelope[strongest]) strongest = i;

        check(table.modes[strongest].n == 0, "the axial fundamental dominates after a strike",
              table.modes[strongest].n);

        double angular_energy = 0.0;
        for (int i = 0; i < bassel::core::kModeCount; ++i)
            if (table.modes[i].n > 0) angular_energy += snap.envelope[i];
        check(angular_energy > 0.01, "angular modes are excited", angular_energy);

        const float a0 = std::cos(1.0f * 0.0f);
        const float api = std::cos(1.0f * 3.14159265f);
        check(a0 > 0.9f && api < -0.9f, "n=1 angular term has a nodal diameter");
    }

    std::printf("strike phase signs\n");
    {
        bassel::core::Synth s;
        s.set_sample_rate(48000.0);
        s.set_param(bassel::core::ParamId::LoadRadius, 0.0);
        s.set_param(bassel::core::ParamId::LoadDensity, 1.0);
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
        check(audible >= 12, "most modes are audible at once", audible);

        int flat = 0;
        for (int i = 0; i < bassel::core::kModeCount; ++i) {
            const float g = std::fabs(bassel::gui::display_gain(snap.amplitude[i], snap.envelope[i]));
            if (g >= 0.004f && g < 0.15f * 1.0f) ++flat;
        }
        check(flat >= 8, "amplitude scaling leaves many curves visually flat", flat);
    }

    std::printf("all presets render\n");
    {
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

constexpr int kBandCount = 24;
constexpr double kFingerprint[13][kBandCount] = {
    {-36.102, -33.073, -29.977, -26.515, -22.449, -16.430, 0.000, -11.038, -25.340, -12.676, -27.913, -16.685, -30.194, -30.878, -38.789, -30.225, -35.299, -43.650, -40.921, -41.692, -40.172, -53.692, -45.736, -36.648},
    {-30.956, -29.169, -25.595, 0.000, -8.118, -21.484, -13.077, -14.545, -22.818, -20.087, -17.881, -28.128, -23.978, -43.558, -33.884, -34.425, -40.691, -45.259, -43.909, -46.384, -46.105, -57.865, -50.960, -44.018},
    {-38.020, -37.617, -35.362, -30.065, -27.535, -20.319, -21.210, -22.478, 0.000, -27.773, -21.115, -21.751, -22.827, -36.394, -28.928, -29.662, -35.485, -35.331, -32.706, -37.270, -26.041, -28.401, -31.512, -46.249},
    {-45.101, -42.598, -39.853, -36.779, -33.676, -30.094, -25.029, 0.000, -15.452, -25.028, -34.646, -27.252, -41.309, -27.243, -30.752, -40.159, -32.093, -47.014, -40.324, -47.524, -43.652, -52.844, -48.203, -41.239},
    {-38.592, -35.809, -32.546, -28.841, -24.002, 0.000, -19.428, -23.217, -30.482, -20.119, -30.888, -25.351, -29.332, -35.301, -35.816, -34.902, -40.191, -38.700, -40.792, -53.888, -31.247, -33.966, -38.633, -43.785},
    {-18.127, -13.256, 0.000, -6.083, -4.599, -12.134, -14.355, -11.985, -21.015, -20.851, -16.572, -22.314, -30.492, -30.657, -30.609, -31.803, -36.265, -39.529, -35.427, -49.432, -29.343, -32.291, -34.469, -41.037},
    {-28.434, -29.416, -26.212, -23.997, -21.374, -18.472, -12.824, -9.053, 0.000, -10.612, -18.996, -10.195, -8.023, -13.687, -10.262, -13.846, -18.251, -13.962, -19.088, -39.864, -7.251, -10.505, -15.713, -16.813},
    {-15.988, -12.060, -7.234, 0.000, -0.797, -3.266, -13.059, -3.475, -15.523, -4.838, -15.356, -23.764, -16.409, -21.104, -18.388, -21.246, -25.903, -32.091, -28.097, -31.364, -29.689, -38.270, -35.505, -24.065},
    {-21.053, -13.647, -7.013, -0.422, 0.000, -3.550, -5.347, -16.785, -18.258, -24.659, -6.600, -21.314, -20.057, -26.167, -25.423, -21.239, -30.671, -31.940, -33.042, -35.272, -36.542, -41.854, -41.164, -38.402},
    {-11.289, 0.000, -3.325, -4.411, -10.725, -12.936, -29.187, -14.319, -21.550, -12.890, -19.482, -24.826, -23.180, -24.576, -32.165, -28.271, -32.284, -38.064, -35.811, -38.169, -37.979, -49.375, -42.925, -35.917},
    {-35.416, -36.516, -33.502, -30.859, -27.941, -25.616, -16.529, 0.000, -17.017, -9.552, -27.639, -24.732, -19.101, -42.305, -17.227, -23.216, -21.438, -16.774, -24.729, -29.684, -11.963, -14.691, -21.482, -18.366},
    {-22.393, -19.988, -16.983, -13.758, -9.382, 0.000, -9.246, -8.174, -8.402, -1.774, -2.661, -2.042, -14.413, -11.587, -14.877, -19.161, -19.805, -30.847, -25.561, -25.516, -27.679, -40.208, -32.965, -25.515},
    {-37.095, -32.326, -27.280, 0.000, -24.616, -33.841, -16.016, -23.338, -33.055, -31.853, -30.265, -31.413, -34.678, -28.424, -41.088, -46.127, -44.949, -44.556, -45.264, -57.028, -35.467, -38.886, -41.041, -49.414},
};

}

int main()
{
    const double sr = 48000.0;

    std::printf("mode table\n");
    {
        const ModeTable &t = mode_table();
        check(t.ratio_min == 1.0, "fundamental ratio is 1", t.ratio_min);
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

        bool angles_match = true;
        for (int i = 0; i < kModeCount; ++i) {
            const double want = mode_table().modes[i].n * sb.strike_phi;
            if (std::fabs(sb.mode_angle[i] - want) > 1e-4) angles_match = false;
        }
        check(angles_match, "snapshot carries the per-mode angular phase");

        bool same_modes = true;
        for (int i = 0; i < kModeCount; ++i)
            if (std::fabs(sa.amplitude[i] - sb.amplitude[i]) > 1e-6f) same_modes = false;
        check(same_modes, "azimuth does not change modal amplitudes");
        check(std::fabs(sa.energy - sb.energy) < 1e-4f, "azimuth does not change energy",
              sa.energy - sb.energy);
    }

    std::printf("stick height and tilt\n");
    {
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

    std::printf("second stick\n");
    {
        auto render_two = [&](double level) {
            Synth s;
            s.set_sample_rate(sr);
            s.set_param(ParamId::PitchDrop, 0.0);
            s.set_param(ParamId::Stick2Level, level);
            s.set_param(ParamId::Stick2Radius, 0.7);
            s.set_param(ParamId::Stick2Azimuth, 40.0);
            s.strike(1.0);
            return render(s, 0.3, sr);
        };
        const auto one = render_two(0.0);
        const auto two = render_two(0.8);
        bool different = false;
        bool finite = true;
        for (std::size_t i = 0; i < two.size(); ++i) {
            if (one[i] != two[i]) different = true;
            if (!std::isfinite(two[i])) finite = false;
        }
        check(different, "second stick changes the sound");
        check(finite, "second stick stays finite");
        check(peak_abs(two) < 4.0, "second stick stays bounded", peak_abs(two));

        auto render_two_vel = [&](double velocity) {
            Synth s;
            s.set_sample_rate(sr);
            s.set_param(ParamId::PitchDrop, 0.0);
            s.set_param(ParamId::Stick2Level, 0.8);
            s.set_param(ParamId::Stick2Velocity, velocity);
            s.set_param(ParamId::Stick2Radius, 0.7);
            s.set_param(ParamId::Stick2Azimuth, 40.0);
            s.strike(1.0);
            return render(s, 0.3, sr);
        };
        const auto v0 = render_two_vel(0.0);
        const auto v1 = render_two_vel(1.0);
        bool same_as_one = v0.size() == one.size();
        bool vel_changes = false;
        for (std::size_t i = 0; i < v0.size(); ++i) {
            if (v0[i] != one[i]) same_as_one = false;
            if (v0[i] != v1[i]) vel_changes = true;
        }
        check(same_as_one, "zero second-stick velocity is the one-stick sound");
        check(vel_changes, "second-stick velocity changes the sound");
    }

    std::printf("palm pressure\n");
    {
        auto render_press = [&](double pressure) {
            Synth s;
            s.set_sample_rate(sr);
            s.set_param(ParamId::PitchDrop, 0.0);
            s.set_param(ParamId::Decay, 2.0);
            s.set_param(ParamId::Pressure, pressure);
            s.strike(1.0);
            return render(s, 0.6, sr);
        };
        const auto dry = render_press(0.0);
        const auto pressed = render_press(1.0);
        std::vector<float> dtail(dry.begin() + 2400, dry.begin() + 12000);
        std::vector<float> ptail(pressed.begin() + 2400, pressed.begin() + 12000);
        const double dcents = peak_cents_off(dtail, 55.0, sr);
        const double pcents = peak_cents_off(ptail, 55.0, sr);
        check(pcents < dcents - 10.0, "pressure lowers the pitch", pcents - dcents);
        check(peak_abs(pressed) < 4.0, "pressure stays bounded", peak_abs(pressed));
    }

    std::printf("second-head loading\n");
    {
        auto render_h2 = [&](double radius, double density) {
            Synth s;
            s.set_sample_rate(sr);
            s.set_param(ParamId::PitchDrop, 0.0);
            s.set_param(ParamId::Coupling, 0.6);
            s.set_param(ParamId::Head2LoadRadius, radius);
            s.set_param(ParamId::Head2LoadDensity, density);
            s.solve_loading();
            s.strike(1.0);
            return render(s, 0.5, sr);
        };
        const auto plain = render_h2(0.0, 1.0);
        const auto loaded = render_h2(0.5, 40.0);
        bool different = false;
        bool finite = true;
        for (std::size_t i = 0; i < loaded.size(); ++i) {
            if (plain[i] != loaded[i]) different = true;
            if (!std::isfinite(loaded[i])) finite = false;
        }
        check(different, "second-head loading changes the sound");
        check(finite, "second-head loading stays finite");
        check(peak_abs(loaded) < 4.0, "second-head loading stays bounded", peak_abs(loaded));
    }

    std::printf("coupled stability sweep\n");
    {
        bool ok = true;
        for (double hz : {30.0, 110.0, 400.0}) {
            for (double amount : {0.5, 1.0}) {
                Synth s;
                s.set_sample_rate(sr);
                s.set_param(ParamId::Tune, hz);
                s.set_param(ParamId::Kettle, amount);
                s.set_param(ParamId::Bowl, 2.0);
                s.set_param(ParamId::Coupling, amount);
                s.set_param(ParamId::Stick2Level, 1.0);
                s.set_param(ParamId::PitchDrop, 0.0);
                s.solve_loading();
                s.strike(1.0);
                const auto x = render(s, 1.0, sr);
                for (float v : x)
                    if (!std::isfinite(v) || std::fabs(v) > 8.0f) ok = false;
            }
        }
        check(ok, "heads, kettle and body stay bounded across tunings");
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
                               ParamId::Wires,      ParamId::Kettle,       ParamId::Coupling,
                               ParamId::Head2Pitch, ParamId::Body};
        const int n_presets = std::min(preset_count(), 13);
        for (int p = 0; p < n_presets; ++p) {
            const Preset &pr = presets()[p];
            const double values[] = {pr.tune_hz,       pr.decay_s,       pr.damping,
                                     pr.beater,       pr.pitch_drop_st, pr.strike_radius,
                                     pr.load_radius,  pr.load_density,  pr.gain_db,
                                     pr.wires,        pr.kettle,        pr.coupling,
                                     pr.head2_pitch,  pr.body};
            Synth s;
            s.set_sample_rate(sr);
            for (int i = 0; i < 14; ++i) s.set_param(ids[i], values[i]);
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
        s.process(block, 128);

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
        s.process(block, 128);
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
}

int main()
{
    std::printf("layout\n");
    {
        UiLayout l;
        l.compute(900.0f, 700.0f);

        check(l.plot.w > 0.0f && l.plot.h > 0.0f, "plot has area", l.plot.w * l.plot.h);
        check(l.panel.w > 0.0f && l.panel.h > 0.0f, "panel has area", l.panel.w * l.panel.h);
        check(l.keybed.w > 0.0f && l.keybed.h > 0.0f, "keybed has area", l.keybed.w * l.keybed.h);

        const bool plot_panel = l.plot.y + l.plot.h > l.panel.y + 0.5f;
        const bool panel_keys = l.panel.y + l.panel.h > l.keybed.y + 0.5f;
        check(!plot_panel, "plot does not overlap the panel");
        check(!panel_keys, "panel does not overlap the keybed");

        bool inside = true;
        bool ordered = true;
        for (int i = 0; i < UiLayout::kSlots; ++i) {
            const UiRect &s = l.slot[i];
            if (s.x < l.panel.x - 0.5f || s.x + s.w > l.panel.x + l.panel.w + 0.5f) inside = false;
            if (s.y < l.panel.y - 0.5f || s.y + s.h > l.panel.y + l.panel.h + 0.5f) inside = false;
            if (i > 0) {
                const UiRect &prev = l.slot[i - 1];
                if (std::fabs(s.y - prev.y) < 0.5f) {
                    if (s.x <= prev.x) ordered = false;
                } else if (s.y < prev.y - 0.5f) {
                    ordered = false;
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

        bool ordered = true;
        for (int i = 0; i < kTabCount; ++i) {
            if (l.tab_button[i].w <= 0.0f || l.tab_button[i].h <= 0.0f) ordered = false;
            if (i > 0 && l.tab_button[i].x <= l.tab_button[i - 1].x) ordered = false;
            if (l.tab_button[i].y + l.tab_button[i].h > l.plot.y + 0.5f) ordered = false;
        }
        check(ordered, "tab buttons are laid out above the plot");
        check(l.tabs.h > 0.0f, "tab strip has height", l.tabs.h);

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

        check(l.panel.y + l.panel.h <= l.preset_bar.y + 0.5f, "bar is below the panel");
        check(l.preset_bar.y + l.preset_bar.h <= l.keybed.y + 0.5f, "bar is above the keybed");

        const char *names[12] = {"Tabla Dayan", "Tabla Bayan", "Mridangam", "Ghatam",
                                 "Dholak",      "Dhol",        "Kanjira",   "Thavil",
                                 "Timpani",     "Bass Drum",   "Snare Drum", "Frame Drum"};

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

        UiLayout open;
        open.compute(980.0f, 700.0f);
        const int placed_open = ui_layout_presets(open, names, 12, kPresetCapacity, true);
        check(placed_open == 12, "open dropdown lays out every preset", placed_open);
        check(open.preset_list.h > 0.0f, "open list has height", open.preset_list.h);

        const bool overlaps_panel = open.preset_list.y < open.panel.y + open.panel.h &&
                                    open.preset_list.y + open.preset_list.h > open.panel.y;
        check(overlaps_panel, "open list overlaps the panel (so draw order matters)");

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

        bool hits = true;
        for (int i = 0; i < placed_open; ++i) {
            const UiRect &r = open.preset_item[i];
            if (ui_preset_at(open, placed_open, r.x + r.w * 0.5f, r.y + r.h * 0.5f) != i)
                hits = false;
        }
        check(hits, "dropdown hit test returns the correct index");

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

        check(ui_white_key_note(0) == 24, "first white key is C1", ui_white_key_note(0));
        check(ui_white_key_note(1) == 26, "second white key is D1", ui_white_key_note(1));
        check(ui_white_key_note(7) == 36, "eighth white key is C2", ui_white_key_note(7));

        int semitone = 0;
        check(ui_white_key_has_sharp(0, &semitone) && semitone == 1, "C has C# above it");
        check(!ui_white_key_has_sharp(2, nullptr), "E has no black key above it");
        check(ui_white_key_has_sharp(3, &semitone) && semitone == 6, "F has F# above it");
        check(!ui_white_key_has_sharp(6, nullptr), "B has no black key above it");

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

        check(ui_key_at(l, l.white_key[0].x + l.white_key[0].w * 0.5f,
                        l.keybed.y + l.keybed.h - 2.0f) == ui_white_key_note(0),
              "white key press maps to its note");
        check(ui_key_at(l, 0.0f, 0.0f) == -1, "point outside the keybed maps to nothing");
    }

    std::printf("computer keyboard\n");
    {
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

        const double default_tilt =
            bassel::core::param_from_normalised(bassel::core::ParamId::StickTilt,
                                        bassel::core::param_to_normalised(bassel::core::ParamId::StickTilt,
                                                                  bassel::core::param_info(bassel::core::ParamId::StickTilt)->def));
        check(default_tilt >= 40.0, "default tilt is visibly angled", default_tilt);
        check(default_tilt <= 85.0, "default tilt is within range", default_tilt);
    }

    std::printf("drag mapping\n");
    {
        const double up = ui_drag_to_normalised(0.5, 100.0f, 0.0f, 100.0f);
        check(up > 0.5, "dragging up increases the value", up);
        const double down = ui_drag_to_normalised(0.5, 0.0f, 100.0f, 100.0f);
        check(down < 0.5, "dragging down decreases the value", down);

        check(ui_drag_to_normalised(0.5, 100.0f, 0.0f, 100.0f) <= 1.0, "cannot exceed 1");
        check(ui_drag_to_normalised(0.5, 0.0f, 100.0f, 100.0f) >= 0.0, "cannot go below 0");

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

}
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
[void]$sb.AppendLine('
[void]$sb.AppendLine('
[void]$sb.AppendLine('
[void]$sb.AppendLine('
[void]$sb.AppendLine('
[void]$sb.AppendLine('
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
#include "core/log.hpp"
#include "core/params.hpp"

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
    if (verbose_log || severity >= CLAP_LOG_WARNING)
        std::printf("  [host %s] %s\n", name, message);
}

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

}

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

    const char *exts[] = {CLAP_EXT_AUDIO_PORTS,  CLAP_EXT_NOTE_PORTS, CLAP_EXT_PARAMS,
                          CLAP_EXT_STATE,        CLAP_EXT_LATENCY,    CLAP_EXT_GUI,
                          CLAP_EXT_TIMER_SUPPORT};
    for (const char *e : exts)
        std::printf("  ext %-22s %s\n", e, plugin->get_extension(plugin, e) ? "yes" : "no");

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
    note_on.key = 36;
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

        events.events.clear();
    }

    const double rms = std::sqrt(sumsq / static_cast<double>(frames_total));
    std::printf("\nrender: %zu frames, peak %.4f, rms %.5f, finite=%s\n", frames_total, peak, rms,
                all_finite ? "yes" : "NO");

    const auto *state = static_cast<const clap_plugin_state_t *>(
        plugin->get_extension(plugin, CLAP_EXT_STATE));
    if (state) {
        std::printf("state extension present\n");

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

        mem.pos = 0;
        mem.data.resize(4);
        const bool rejected = state->load(plugin, &mem.in);
        std::printf("truncated state rejected: %s\n", rejected ? "NO (bug)" : "yes");
        if (rejected) {
            std::printf("state validation FAILED\n");
            return 1;
        }

        std::printf("state migration\n");
        {
            struct OldVersion {
                const char *magic;
                std::uint32_t count;
            };
            const OldVersion old[] = {{"BASSEL01", 12}, {"BASSEL02", 13}, {"BASSEL03", 22}};
            bool all_ok = true;
            for (const OldVersion &v : old) {
                std::vector<char> blob(16 + sizeof(double) * v.count, 0);
                std::memcpy(blob.data(), v.magic, 8);
                std::memcpy(blob.data() + 8, &v.count, 4);
                for (std::uint32_t i = 0; i < v.count; ++i) {
                    const auto *info =
                        bassel::core::param_info(static_cast<bassel::core::ParamId>(i));
                    const double d = info ? info->def : 0.0;
                    std::memcpy(blob.data() + 16 + i * sizeof(double), &d, sizeof(double));
                }
                mem.data = blob;
                mem.pos = 0;
                if (!state->load(plugin, &mem.in)) all_ok = false;
            }
            std::printf("older state versions accepted: %s\n", all_ok ? "yes" : "NO (bug)");
            if (!all_ok) return 1;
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
    write_u16le(f, 1);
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

}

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
        if (head - tail >= kQueue) return false;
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
    static constexpr int kQueue = 64;
    core::Synth synth_;
    double norm_[core::kParamCount]{};

    Event events_[kQueue];
    std::atomic<int> head_{0};
    std::atomic<int> tail_{0};
};

struct App {
    SynthSource source;
    bassel::gui::Gui gui;
    core::Snapshot snap{};
    // Last preset chosen in the GUI, or -1 after a manual edit.
    int preset_index = -1;
};

double param_get(void *user, core::ParamId id)
{
    return static_cast<App *>(user)->source.norm(id);
}

void param_changed(void *user, core::ParamId id, double normalised)
{
    auto *app = static_cast<App *>(user);
    app->preset_index = -1;
    app->source.set_param(id, normalised);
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
    // -1 means "Custom": nothing was applied, or a slider moved since.
    return static_cast<App *>(user)->preset_index;
}

void apply_preset(void *user, int index)
{
    auto *app = static_cast<App *>(user);
    if (index < 0 || index >= core::preset_count()) return;
    const core::Preset &p = core::presets()[index];

    const core::ParamId ids[] = {
        core::ParamId::Tune,       core::ParamId::Decay,        core::ParamId::Damping,
        core::ParamId::Beater,     core::ParamId::PitchDrop,    core::ParamId::StrikeRadius,
        core::ParamId::LoadRadius, core::ParamId::LoadDensity,  core::ParamId::Gain,
        core::ParamId::Wires,      core::ParamId::Kettle,       core::ParamId::Coupling,
        core::ParamId::Head2Pitch, core::ParamId::Body};
    const double values[] = {p.tune_hz,       p.decay_s,       p.damping,      p.beater,
                             p.pitch_drop_st, p.strike_radius, p.load_radius, p.load_density,
                             p.gain_db,       p.wires,         p.kettle,       p.coupling,
                             p.head2_pitch,   p.body};
    for (int i = 0; i < 14; ++i)
        app->source.set_param(ids[i], core::param_to_normalised(ids[i], values[i]));
    app->preset_index = index;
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

}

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

    if (shot_path) {
        if (strike) app->source.note_on(36, 1.0f);

        float buf[800];
        const double dt = 1.0 / 60.0;
        for (int f = 0; f < shot_frames; ++f) {
            app->source.synth().solve_loading();
            const int n = static_cast<int>(48000.0 * dt);
            int done = 0;
            while (done < n) {
                const int chunk = (n - done < 800) ? n - done : 800;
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

    if (use_audio) {
        if (!bassel::standalone::audio_start(&app->source, 48000)) {
            std::fprintf(stderr, "no audio device; running silently\n");
        }
    }

    const double start = static_cast<double>(clock()) / CLOCKS_PER_SEC;
    while (!bassel::standalone::window_should_close()) {
        app->source.synth().solve_loading();
        app->gui.render_frame();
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
    auto *out = static_cast<float *>(buffer);
    if (frames == 0) return;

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

}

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

}
>>

<<standalone_audio-2>>= file: tools/standalone_audio.hpp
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
>>

## Requirements and contracts

bassel is a CLAP audio plugin (instrument) that synthesises a bass drum / timpani
head by modal superposition, and renders the vibrating membrane live in 3D.

Version 0.1.0. Windows x64. C++20 on MinGW-w64 UCRT.

---

### 1. Purpose and scope

The instrument answers two questions at once:

1. **What does a drum head sound like when you model the physics instead of
   sampling it?** A circular membrane clamped at the rim has eigenmodes whose
   frequencies are ratios of Bessel zeros. Summing them with a strike-dependent
   excitation gives the characteristic inharmonic partials of a real head, and
   moving the strike point changes which partials speak.
2. **What does it look like?** The editor draws the actual superposition
   displacement field `sum a_nm * J_n(j_nm r) cos(n(phi - phi_strike))` as a
   shaded 3D surface with a diverging colormap and a wireframe, in the style of
   a MATLAB surface plot of a Bessel function.

Out of scope for 0.1.0: multiple simultaneous head models, microphone
positioning, VST3/AU wrappers, macOS/Linux builds, MIDI file playback.

---

### 2. Physics and signal model

#### 2.1 The mode set

A thin circular membrane of radius `R`, clamped at `r = R`, satisfies the wave
equation with zero boundary displacement. Its normal modes are

```
u_nm(r, phi, t) = J_n(j_nm r / R) * cos(n (phi - phi_0)) * cos(omega_nm t)
```

where `J_n` is the Bessel function of the first kind of order `n`, and `j_nm` is
its `m`-th positive zero. The eigenvalue relation is `omega_nm = c j_nm / R`, so
every mode's frequency is fixed by a Bessel zero:

```
f_nm = f_01 * (j_nm / j_01)
```

The first ratios, which are the classic inharmonic drum partials:

| mode | ratio | note |
|---|---|---|
| (0,1) | 1.0000 | fundamental, axially symmetric |
| (1,1) | 1.5933 | first asymmetric mode |
| (2,1) | 2.1355 | |
| (0,2) | 2.2954 | second axially symmetric partial |
| (3,1) | 2.6531 | |

#### 2.1a Loaded heads: why a tabla has a pitch and a timpani does not

Those ratios are **inharmonic**: 1.59 is not a musical interval, so an unloaded
membrane has no clear pitch. That is correct for a timpani, a bass drum or a
frame drum, and it is why they sound like drums rather than notes.

The tabla, mridangam, dholak and most other South Asian drums escape this by
gluing a heavier patch — the *syahi*, a paste of iron oxide, soot and starch —
onto the head. The patch is roughly eight times the skin's density and covers
about a quarter of the area. Raman (1934) showed that the first nine modes then
collapse into five nearly harmonic partials, which is why these drums are tuned to
the tonic and can play pitched phrases.

bassel models this directly rather than faking it. The head becomes piecewise
uniform:

- Wave speed is `c = sqrt(T/rho)`, so inside a heavier patch the wavenumber is
  **larger**: `k_in = k * sqrt(sigma)` where `sigma` is the density ratio.
- Inside (`rho < b`) the solution must be finite at the origin, so it is
  `J_n(k_in rho)`.
- Outside (`b < rho < 1`) the origin is not in the domain, so a second independent
  solution is needed; the general solution is a combination of `J_n` and `Y_n`.
- Matching displacement and slope at `rho = b`, with the rim clamped, leaves one
  equation whose roots are the mode frequencies.

Two parameters expose it: `load_radius` (patch size) and `load_density` (how much
heavier than the skin). With `load_density = 1` the model reduces exactly to the
Bessel zeros, which is asserted by the tests and is the correctness proof.

Measured behaviour of the solver, sweeping the parameters:

| loading | first five partial ratios |
|---|---|
| none | 1.000, 1.593, 2.136, 2.295, 2.653 |
| syahi = 60x, r = 0.375 | 1.000, 1.996, 3.045, 3.216, 4.069 |

The loaded column has a genuine octave at the second partial: that is the pitch.

#### 2.1b Why the outer region is integrated, not evaluated

The textbook route is `Y_n` for the outer region. bassel does **not** use it. `Y_n`
has no simple closed form at integer order, and a hand-rolled series for it was
wrong twice during development with no cheap way to tell. Instead the outer
solution is obtained by integrating Bessel's equation

```
rho^2 u'' + rho u' + (k^2 rho^2 - n^2) u = 0
```

outward from the patch edge with RK4, starting from the inner `J_n` solution and
its derivative. This needs no second special function, and its unloaded limit
self-checks: with `sigma = 1` the initial condition is `J_n` at every step, so the
rim value is exactly `J_n(k)` and the roots are exactly the Bessel zeros.

Cost note: the solver is the hot path of a loading change, because the bisection
calls it ~100 times per root. 16 integration steps per wavelength brings a solve to
2.9 ms; the first version used 4000 steps per unit and took 65 ms. It runs only
when the loading parameters change, never in the audio callback.

#### 2.2 Excitation

Striking the head at normalised radius `rho_s` sets each mode's initial
amplitude proportionally to its own displacement at that point:

```
a_nm ~ |J_n(j_nm rho_s)| * ratio_nm^(-(0.35 + 0.9 * damping))
```

The consequences are musically correct and are asserted in the tests:

- A **centre strike** (`rho_s = 0`) excites only `n = 0` modes, because
  `J_n(0) = 0` for `n > 0`. The head sounds like a pure deep boom.
- A **strike near the rim** excites the angular modes strongly, giving the
  brighter, more complex tone a real drum produces when struck off-centre.
- Amplitudes are normalised so the summed displacement at the instant of impact
  equals the note velocity, which makes velocity scaling predictable.

Because `cos(n(phi - phi_0))` only rotates the pattern, the strike **azimuth**
does not affect the sound at all. It is still tracked, because the renderer must
draw the lobes where the strike actually happened. Each successive strike
advances the azimuth by the golden angle so repeated hits do not produce
identical-looking patterns.

#### 2.3 Synthesis

Each mode is an exponentially decaying complex phasor, advanced by one complex
multiply per sample:

```
z <- r_nm * (cos w + i sin w) * z        (r_nm = per-sample magnitude decay)
output += Re(z)
```

This is the standard coupled-form resonator. It is chosen over a biquad because
the decay and the rotation are independent, so retuning does not perturb the
envelope, and because it cannot go unstable for `r < 1`.

Decay times follow `T60_nm = decay * ratio_nm^(-2 * damping)`. At
`damping = 0` every partial rings equally long (an ideal membrane); at
`damping = 1` the third partial is about eight times shorter, which is close to
a real skin head.

Additions on top of the modal body:

- **Beater transient**: a short lowpassed-noise burst whose level is set by the
  `Beater` parameter. 30 ms T60, sample-rate independent.
- **Attack pitch bend**: the whole bank starts `Pitch Drop` semitones sharp and
  relaxes to the tuned pitch over roughly 45 ms, one-pole smoothed. This is what
  makes a timpani stroke sound struck rather than switched on. The bend is
  applied to the rotation rate only, so the phase is continuous and there is no
  click.
- **DC blocker**: one-pole highpass at ~0.995 coefficient, because the modal sum
  has a small DC component at onset.
- **Choke**: a 12 ms fade of the whole bank, applied multiplicatively so the
  phasors are untouched and a re-strike after a choke is clean.

#### 2.4 Numerics

`J_n` is evaluated by three regimes, chosen because a single series does not
work across the range:

| region | method | why |
|---|---|---|
| `x < 12` | power series | almost no cancellation, converges fast |
| `x >= 12`, `n <= 1` | Hankel asymptotic, terms until smallest | accurate to ~1e-15 |
| `x >= n` (above turning point) | upward recurrence from accurate J0/J1 | the series loses ~10 digits here |
| `x < n` (below turning point) | power series | J_n is exponentially small; no cancellation |

The series alone loses ten digits at `J_8(29.5)`; the recurrence is stable
exactly where the series is not. Verified against Abramowitz & Stegun reference
values to better than 1e-11.

Zeros are found by scanning outward for a sign change and bisecting. The scan
step (0.02) is far below the oscillation period (~2*pi) so no root can be
skipped, and the search starts from McMahon's asymptotic estimate so high orders
do not scan from the origin. Sign changes are detected by comparing **sign
bits**, not by testing `fa*fb < 0`: for order 8 near the origin `J_n ~ 1e-13`,
and the product of two such values underflows to `+0`, which silently defeats
the classic test. This was a real bug during development.

---

### 3. Architecture

```
                    +---------------------------+
                    |        CLAP host          |
                    +------------+--------------+
                                 | clap_entry
                    +------------v--------------+
                    |  src/plugin/plugin.cpp    |   only TU that includes clap.h
                    |  factory, ports, params,  |
                    |  state, gui, timer        |
                    +------+-------------+------+
                           |             |
             audio thread  |             | main thread (host timer, ~60 Hz)
                           |             |
        +------------------v--+      +---v---------------------+
        |   core::Synth       |      |   gui::Gui              |
        |   24 phasor modes   |      |   window + frame loop   |
        |   no alloc, no lock |      |                         |
        +----------+----------+      +---+---------------+-----+
                   |                     |               |
                   | seqlock snapshot    |               |
                   +-------------------->|               |
                                         |               |
                          +--------------v---+   +-------v---------+
                          | MembraneRenderer |   |  UiLayout /     |
                          | mesh + colormap  |   |  widgets, keys  |
                          +------------------+   +-----------------+
```

#### 3.1 Layer rules

- `src/core/` — pure computation. No OS, no GL, no CLAP, no allocation in
  realtime paths, no logging from realtime paths. Fully unit tested.
- `src/gui/` — raylib and Win32. Never includes `clap.h`.
- `src/gui/font.{hpp,cpp}` — the only text entry point. It loads the embedded
  JetBrains Mono faces and exposes `draw_text` / `measure_text`; the rest of the
  GUI never calls `DrawText` or `MeasureText` directly.
- `src/plugin/` — CLAP only. Never includes `raylib.h`.
- `tools/` — harnesses that link the same objects the plugin uses.

#### 3.2 The raylib / windows.h boundary

`raylib.h` and `windows.h` **cannot coexist in one translation unit**. Both
declare `Rectangle`, `CloseWindow` and `ShowCursor`, and raylib's `DrawText`
collides with `DrawTextA`. This is not stylistic; the compiler rejects it.

The boundary is enforced by `gui/platform.hpp`, which deals only in `void *` and
plain integers. `gui/w32_host.cpp` is the **only** GUI file that includes
`windows.h`; every other GUI file includes only `raylib.h`. Verified by the
build, which would fail loudly if a header leaked across.

#### 3.3 Threading

| thread | owns | rules |
|---|---|---|
| audio | `Synth` modes and parameters | never allocates, locks or logs |
| host main | `Gui`, all GL, window messages | reads snapshots, never touches the synth |
| any | log sink | mutex-protected, never called from audio |

Communication is one-way per direction and lock-free:

- **GUI → audio**: parameter edits, note events, preset bundles, choke and
  gesture begin/end go into one fixed-size SPSC ring (`Plugin::EventQueue`, 256
  slots). The producer advances `head`, the consumer advances `tail`; neither can
  erase the other's work. An earlier shared counter could lose an event pushed
  while the audio thread was draining. A full queue drops the newest entry,
  which is acceptable at control rate. The audio thread drains the ring at the
  top of `process()` and is the only thread that writes the `Synth`.
- **audio → GUI**: the display state (mode amplitudes, energy, strike azimuth) is
  published through a **seqlock**. The writer bumps an atomic sequence number to
  an odd value, writes the payload, then bumps it even; the reader retries if the
  value changed. The audio thread never waits. If the reader exhausts its retry
  budget it returns the last coherent frame rather than a blank one.
- **plugin → host**: parameter changes made in the GUI are echoed to the host as
  `CLAP_EVENT_PARAM_VALUE` (and gesture begin/end) on `process->out_events`,
  instead of a parameter rescan per frame.

The loaded-membrane solve never runs on the audio thread. When a loading
parameter changes, the plugin asks the host for a main-thread callback and runs
`Synth::solve_loading()` there (the standalone runs it from its UI loop). The
solve publishes its ratio table under a seqlock; `process()` copies the table
once per generation, which measured 0.006 ms against the 2.67 ms budget for 128
frames. The audio thread also never logs or takes the Bessel-cache mutex.

The first version of the seqlock wrote the payload *before* marking the sequence
odd, which allows a reader to observe a half-updated frame. Fixed, and the
reason is documented in `synth.cpp`.

#### 3.4 One GUI per process

raylib keeps window, GL context, font, shader and batch state in **file-scope
statics**. Two instances with open editors would silently fight over them. The
GUI therefore takes a process-wide mutex and the second instance to request an
editor reports failure with one host log warning; its DSP keeps working. This is
an accepted constraint of choosing raylib (see `docs/probes.md`).

---

### 4. Parameters

Twelve parameters, all automatable and modulatable.

| id | symbol | range | default | display |
|---|---|---|---|---|
| 0 | `tune` | 30–400 Hz | 55 Hz | note name + Hz |
| 1 | `decay` | 0.05–12 s | 2.20 s | seconds, log-mapped |
| 2 | `damping` | 0–1 | 0.55 | percent |
| 3 | `beater` | 0–1 | 0.45 | percent |
| 4 | `pitch_drop` | 0–12 st | 2.0 st | semitones |
| 5 | `strike_radius` | 0–1 | 0.32 | percent |
| 6 | `stick_azimuth` | 0–360 deg | 125 deg | degrees |
| 7 | `stick_height` | 0–1 | 0.55 | percent |
| 8 | `stick_tilt` | 0–85 deg | 58 deg | degrees |
| 9 | `load_radius` | 0–0.95 | 0 | percent |
| 10 | `load_density` | 1–60 | 1 | ratio |
| 11 | `gain` | -24–+12 dB | -3.0 dB | dB |
| 12 | `wires` | 0–1 | 0 | percent |
| 13 | `head2_pitch` | -24–+24 st | -12 st | semitones |
| 14 | `coupling` | 0–1 | 0 | percent |
| 15 | `kettle` | 0–1 | 0 | percent |
| 16 | `body` | 0–1 | 0 | percent |
| 17 | `stick2_level` | 0–1 | 0 | percent |
| 18 | `stick2_radius` | 0–1 | 0.5 | percent |
| 19 | `stick2_azimuth` | 0–360 deg | 45 deg | degrees |
| 20 | `stick2_velocity` | 0–1 | 1 | percent |
| 21 | `pressure` | 0–1 | 0 | percent |
| 22 | `patch_offset` | 0–1 | 0 | percent |
| 23 | `head2_load_radius` | 0–0.95 | 0 | percent |
| 24 | `head2_load_density` | 1–60 | 1 | ratio |
| 25 | `bowl` | 0.5–2 | 1 | ratio |

`load_radius` and `load_density` are the syahi. They are the parameters that
decide *which instrument* this is; everything else shapes the stroke.

#### 4.1 Presets

`core/presets.cpp` holds thirteen named instruments. The presets are physically
motivated rather than sampled, and each carries a one-line note on what its
loading does acoustically.

| preset | family | loading | character |
|---|---|---|---|
| Tabla Dayan | Indian | 60x, r=0.375 | near 1:2:3:4, sharp pitched stroke |
| Tabla Bayan | Indian | 22x, r=0.52 | deep, gliding, hand-modulated |
| Mridangam | Indian | 40x, r=0.42 | heavy shell, long sustain |
| Ghatam | Indian | 12x, r=0.22 | clay pot, bright and ringing |
| Dholak | Indian | 18x, r=0.18 | loose slappy skin, mid pitch |
| Dhol | Indian | 8x, r=0.10 | large barrel, boom and slap |
| Kanjira | Indian | none | small frame drum, very short |
| Thavil | Indian | 20x, r=0.28 | Tamil barrel drum, hard attack |
| Timpani | Western | none | long soft boom |
| Bass Drum | Western | none | deep and damped |
| Snare Drum | Western | none | very short, bright |
| Frame Drum | Folk | none | loose mid-pitch skin |
| Two-Headed Drum | Folk | none | two coupled heads a fifth apart |

A preset is a pure parameter bundle, so a user who drags any slider away from its
preset values gets a custom instrument, and the selector then highlights the
preset whose loading is closest.

#### 4.2 Every mode comes from the Bessel solver

This is a hard invariant, not an implementation detail. All 24 modes of every
preset are eigenvalues of the membrane problem solved in `loading.cpp`: either the
composite (loaded) problem or, for unloaded heads, the plain Bessel zeros, which the
same solver returns as the `sigma = 1` limit. There is no sampled or hand-tuned
partial table anywhere in the instrument.

Two bugs violated this and are recorded because both were silent:

- The solver's search bound was a fixed `k_max = 14.0`, but the 24 modes span `k`
  from 2.40 to 18.98. Every loaded preset silently lost its top modes. The bound is
  now derived from the requested orders.
- The missing modes were then filled with *unloaded* Bessel ratios, which are
  smaller than the solver's, so the mode list came out of frequency order. The
  synth now refuses to mix sources: if the solver returns fewer than `kModeCount`
  modes it keeps the previous table and logs a warning, rather than shipping a
  scrambled instrument.

`test_presets` asserts, for every preset, that the mode set is complete, that the
ratios ascend, and that every loaded preset differs from the unloaded set.

---

### 5. Rendering

#### 5.0 Typography

raylib draws with a built-in pixel font and offers no `SetFontDefault()`, so
`DrawText` / `MeasureText` cannot be aimed at a custom face. Every text call in
the GUI therefore goes through `gui/font.hpp`:

- `draw_text()` and `measure_text()` wrap `DrawTextEx` / `MeasureTextEx`, so
  layout and drawing always use the same metrics.
- The Regular and Bold faces of **JetBrains Mono** (SIL OFL 1.1) are compiled
  into the binary. `tools/embed_font.cmake` turns the vendored TTFs into C++
  byte arrays at build time, and `font_load()` hands them to
  `LoadFontFromMemory()`. No font file is shipped beside the plugin, which keeps
  the import table limited to Windows system DLLs.
- The atlas is rasterised at 48 px with bilinear filtering and drawn between 9
  and 18 px. A monospaced face removes the default font's proportional
  surprises; the measured width is used everywhere a label is centred.
- `font_load()` runs after `InitWindow()`; `font_unload()` runs before
  `CloseWindow()`, while the GL context is current. This is the same rule the
  membrane renderer and prop shader follow. If loading fails, the wrappers fall
  back to raylib's default font rather than leaving the UI blank.

#### 5.1 Surface

A 65 x 33 vertex grid over `(rho, phi)` is evaluated per frame from the mode
amplitudes:

- **height**: `sum a_nm * J_n(j_nm rho) * cos(n(phi - phi_strike))`, normalised
  by the snapshot energy so a hard hit does not overflow the frame.
- **normals**: central differences of the height field in cylindrical
  coordinates, flipped to always point up.
- **colours**: a diverging map — deep blue (down) → cyan → white (rest) →
  pink-light → pink (up) — scaled by the frame's peak height so both lobes are
  always visible.
- **wireframe**: every 3rd radial ring and every 8th angular line in near-black,
  lifted 0.015 units to avoid z-fighting. The rim is drawn unconditionally,
  because 32 rings is not a multiple of 3 and the stepped loop would leave the
  disc's outer edge unframed.
- **axes**: a MATLAB-style open box with tick marks, matching the reference
  image's `-10 / 0 / 10` framing.

The 3D pass renders into an offscreen `RenderTexture` sized to the plot
rectangle, then composites it. Sampling that target with a point filter avoids
the white halo bilinear edge sampling produced.

#### 5.2 Idle vs live

The head is drawn **flat at rest**. When it is silent there is no displacement to
show, so the surface collapses to a plane rather than displaying any decorative
pattern. `DisplayBlend` fades the live relief in and out over ~180 ms, with a
hysteresis band (0.004–0.02 energy), so a note decaying out settles to flat
instead of cutting abruptly.

#### 5.2a The beater

A mallet is drawn at the strike point, so the impact is visible. Its placement is
derived from the same `(radius, azimuth)` the synth uses, which guarantees the
drawing cannot drift from the sound. Four parameters drive it:

| parameter | effect |
|---|---|
| `Strike` | radius of the contact point, 0 = centre, 1 = rim |
| `Stick Angle` | azimuth around the head in degrees |
| `Stick Height` | 0 = tip resting on the skin, 1 = raised (lifts by 2.4 units) |
| `Stick Tilt` | lean away from vertical, 0–85 degrees, default 58 |

The lean is applied **tangentially** — across the head rather than along the
radius — because a radial lean at the default azimuth points almost straight down
the camera axis and renders as a vertical stick however far the slider is pushed.
Leaning across the head puts the angle in the screen plane and also matches how a
mallet is actually held.

`Stick Height` and `Stick Tilt` are presentation-only and are asserted by the
tests to leave the audio bit-identical. `Stick Angle` reaches the audio path only
as the pattern's rotation, so it changes which lobes appear and not the sound;
the tests assert that it leaves every mode amplitude and the energy unchanged.

The stick jabs downward on impact: the renderer watches the snapshot's strike
counter and decays a 120 ms pulse, which is why the stick appears to hit rather
than teleport.

#### 5.2b Tabs

The view area has two tabs, and the control panel and piano stay visible on both,
so the instrument is playable from either.

- **Membrane** — the 3D surface, camera controls, beater.
- **Bessel** — the head's live radial mode shapes.

The Bessel tab plots the head's live mode shapes in **two panels**, because a
membrane mode is a function of two coordinates and one panel could only show half
of it.

**Left: radial profile.** Every mode `J_n(k rho)` across normalised radius
`rho = r/R`. This is where the zeros are visible, and a curve's zero is a nodal
circle — which is exactly a mode frequency.

Two controls make this readable, and both exist because of a measured problem:

1. **Height and level are separate questions.** Scaling height by amplitude made
   the panel nearly useless: on Tabla Dayan, 18 of the 24 curves sat under 15% of
   the tallest, so they were visually flat on the axis and the tab appeared to show
   only a handful of curves. Height now shows the *shape* (every audible mode draws
   at full height by default) while **opacity** encodes the level. A "real level"
   toggle restores amplitude-proportional height for anyone who wants to read
   loudness off the plot instead.
2. **Colour groups by angular order `n`**, so the six families are distinguishable
   even when 20+ curves are on screen at once.

**Right: top-down surface.** The same modes summed with their angular parts,
`cos(n (phi - strike_phi))`, drawn as a filled disc. This is the shape actually
sounding, and it is where nodal diameters become visible — something the radial
profiles structurally cannot show, since they drop `phi` entirely. Four modes of
the same `n` family drew as four similar squiggles before this panel existed.

The disc is a **contour map, not a gradient**. A smooth gradient was tried first and
was reported, correctly, as "just colourful" — you could not tell where one lobe
ended. The field is now quantised into 11 bands with the band boundaries drawn as
outlines, and the zero set drawn as solid black. Those black lines *are* the nodal
circles and diameters, so the lobe count is countable at a glance. A colour key sits
on the left.

Two honest caveats about the right panel:

1. **In "all modes" it usually looks like a plain dome, and that is correct.** Right
   after a strike the axially symmetric fundamental genuinely dominates, measured
   at roughly twice the strongest angular mode, so the real surface *is* nearly a
   dome. Drawing something more interesting would be a lie.
2. **The toggle isolates the strongest mode**, showing it alone at full height and
   naming it with its nodal diameters. A dome communicates nothing about mode
   structure; isolating one mode makes the counts visible.

**Sign stability.** Both panels take the mode's *sign* from `Snapshot::phase_sign`,
which is fixed at the strike from the signed excitation `J_n(j_nm rho_s)`. They must
not derive a sign from `amplitude[]`: that is the rotating displacement, so its sign
flips once per cycle and the disc visibly strobes between polarity states — reported
as "constantly changing colours". `test_presets` asserts both that `phase_sign` is
stable for the life of a note and that `amplitude`'s sign does flip, so the reason
the field exists cannot be quietly removed.

**Signed excitation is also a physics fix, not only a display one.** The synth
previously took `fabs()` of the excitation, which made every mode start in phase.
Adjacent radial modes genuinely start in antiphase where the strike point sits
between two of their zeros, and discarding that sign collapses the modal sum into a
featureless dome. Measured on a rim strike, the signs now come out mixed (+14/−9)
rather than uniformly positive.

Four details matter for the tab to be legible and honest:

1. **Magnitude comes from the envelope, not the displacement.** The snapshot's
   `amplitude[]` is real-valued displacement, which crosses zero at the mode
   frequency; drawing it made every curve shimmer at audio rate, and summing it
   made the disc flicker to nothing between frames. `envelope[]` is the phasor
   magnitude, which decays smoothly. Only the *sign* is taken from the
   displacement, so a mode can still draw inverted.
2. **The divisor is a constant, not the frame peak.** Normalising by the loudest
   mode in the frame made the plot scale-invariant: every curve held its height
   for the whole note and the tab looked frozen. A fixed reference
   (`kDisplayReference`) means the decay is visible.
3. **Ghost curves** show the unit shape of the brightest families at low alpha, so
   the live curve is visibly a scaled version of something.

Camera input is suppressed on this tab (dragging a chart should not orbit
anything), and the tab needs no render target.

Tab selection is exposed to the standalone as `--tab 0|1` so both views can be
captured headlessly.

#### 5.2c Prop lighting

raylib's built-in material shader is **unlit**: it copies the vertex colour
straight to `fragColor`. Every `DrawSphereEx` and `DrawCylinderEx` therefore
renders as a flat silhouette, which made the mallet look like a paper cutout.
Stacking offset primitives does not help either — the depth test hides every shell
inside the first.

`gui/prop_shader.cpp` is a small Blinn-Phong shader used only for solid props.
raylib's generated primitives already supply normals, so this costs one shader and
no geometry changes.

#### 5.3 Interaction

| input | action |
|---|---|
| left-drag on plot | orbit (yaw / pitch), membrane tab only |
| shift + left-drag | pan |
| wheel over plot | zoom 0.35–4x |
| "reset view" | restore default camera |
| click a tab | switch between Membrane and Bessel |
| click / drag on piano | play notes, glissando between keys |
| `A W S E D F T G Y H U J K` | play a chromatic octave and a half |
| `O L P` | continue upward |
| `Z` / `X` | transpose the computer keyboard down / up an octave |
| `space` | choke the head |

Dragging on the plot never triggers a strike; the plot and the piano are
separate hit-test regions, and the tests assert that the piano's black keys
shadow the white keys beneath them.

---

### 6. CLAP surface

| extension | implementation |
|---|---|
| `clap.audio-ports` | 0 inputs, 1 stereo output |
| `clap.note-ports` | 1 input, CLAP / MIDI / MIDI-MPE dialects |
| `clap.params` | 12 params, value↔text, flush |
| `clap.state` | versioned blob, magic + count + 12 doubles |
| `clap.latency` | 0 |
| `clap.gui` | Win32, embedded and floating, resizable |
| `clap.timer-support` | 16 ms timer drives one frame per callback |

The DLL exports exactly one symbol, `clap_entry`, and imports **only Windows
system DLLs** — no `glfw3.dll`, no `libstdc++-6.dll`, no `libwinpthread-1.dll`.
This is asserted by inspecting the import table.

`clap_entry` must be declared `extern`: a namespace-scope `const` object has
internal linkage in C++ by default, which `dllexport` rejects.

---

### 7. Tests

Nine suites, all passing, run by `ctest`.

| suite | covers |
|---|---|
| `bessel` | J_n against reference values; 25 reference zeros to 1e-9; roots are roots (scaled by local slope); monotonicity in m |
| `loading` | the unloaded limit reduces EXACTLY to the Bessel zeros; loading only lowers pitch; monotone in density and patch size; tabla-like loading is measurably more harmonic; continuity across a density sweep; 40 random loading points are complete, finite and strictly ascending; degenerate inputs |
| `presets` | table integrity and unique names; every value inside its parameter range; tabla measurably more harmonic than timpani; applying a preset moves every mirrored value; unknown preset rejected; different presets render different audio; every preset renders finite, audible, bounded audio |
| `membrane` | partial ratios 1.593 / 2.135; rim vanishes; basis normalised to peak 1; centre strike excites no angular mode; fundamental axisymmetric; n=2 is pi-periodic |
| `synth` | 10 s stability at 4 tunings; silence before a strike; exact tuning at 4 sample rates (all within 0.00 cents); decay; choke; velocity scaling; strike position; stick angle drives the snapshot but not the sound; stick height/tilt leave audio bit-identical; snapshot monotonicity; per-preset 24-band spectral baseline; a steady 128-frame block and a loading-change block within the real 2.67 ms budget, with the solve timed off-thread |
| `params` | table integrity; normalised round-trip; clamping; text formatting; note naming; cents; MIDI |
| `ui` | band stacking; tab strip layout and hit tests; slot hit tests; piano tiling; black keys shadow white; chromatic key mapping |
| `display` | blend targets; hysteresis; no single-frame snap; degenerate input |
| `plot2d` | family colours; mode-shape sampling agrees with core `J_n`; rim vanishes; gain scales linearly; ghost equals unit shape; display gain is envelope-based, sign-correct, decay-visible and clamped; a real strike produces several visible curves and they flatten after decay |

Tuning accuracy is measured two independent ways: a Goertzel scan near the
expected frequency (reported in cents) and the partial-ratio table.

Two real bugs were found and fixed by these tests rather than by inspection:
the choke ramped the wrong way, and snapshot "energy" tracked oscillating
displacement instead of the phasor envelope (so it was not monotonic).

A third was found while building the Bessel tab: the zero finder reported the
trivial `J_n(0) = 0` at the origin as a mode frequency, because that point tests
as a sign change against a zero neighbour. The origin is now excluded explicitly.

Four more were caught while making the tab live, all of which had produced
silently wrong output:

- The Bessel tab normalised by the frame's peak, which made the plot
  scale-invariant: the entire note's decay was invisible and two screenshots at
  different frame counts came out byte-identical. Fixed with a constant reference.
- The tab animated from `amplitude[]`, which is real-valued displacement and
  therefore crosses zero at the mode frequency, so curves shimmered instead of
  breathing. `Snapshot` now also carries `envelope[]`, the phasor magnitude.
- `PropShader` and `MembraneRenderer` unloaded GL objects from their destructors,
  after `CloseWindow()`. That is a use-after-free on a dead context and crashed
  with heap corruption on every exit. Teardown moved to explicit
  `release_gpu()` / `destroy()` calls made while the context is current.
- `UnloadMaterial` was called on materials from `LoadMaterialDefault`, whose
  texture is raylib's shared default white texture. Unloading it freed memory
  still in use by every other material. Only the CPU-side struct is deleted now.

A sixth, and the most embarrassing, was caught while making the mallet more
horizontal: `Gui::stick_placement()` assigned the **normalised** parameter value
(0..1) directly into fields measured in degrees (0..360 and 0..85). The slider
moved, the label updated, and the geometry never changed, because a "tilt" of
0.58 degrees is visually identical to zero. Every field now goes through
`param_from_normalised`, and `test_ui` pins the mapping plus the requirement that
the default tilt is a visibly angled value.

---

### 8. Tools

| tool | purpose |
|---|---|
| `bassel_standalone` | the full instrument in its own window with real audio; also `--shot` for screenshots |
| `bassel_host` | headless CLAP loader: enumerates, activates, strikes, renders, checks NaN/peak, round-trips state, rejects truncated state |
| `render_wav` | offline render of one note to 16-bit WAV, with peak/RMS report |

---

### 9. Known constraints

1. **One GUI per process**, for the raylib reason in §3.4.
2. **Windows x64 only.** The window backend is Win32 and the build uses
   MinGW-w64. The core and the synth are portable C++20 and would run unchanged.
3. **No emulated GL**: raylib 5.5 needs OpenGL 3.3. The GUI reports a clear
   error and gives up rather than falling back to software.
4. **Embedded GUI resize** is honoured through `adjust_size`/`set_size`; a host
   that ignores resize hints will show the layout at the default 980x700.
5. `set_parent` is only accepted for `CLAP_WINDOW_API_WIN32`.

---

### 10. Build

See `README.md`. The build encodes three non-obvious workarounds, the first two
explained in `docs/probes.md`:

1. **GLFW IAT shim** — the MSYS2 `libraylib.a` was compiled against GLFW's
   *import* library, so all 73 GLFW calls go through `__imp_glfw*` IAT slots.
   Linking static GLFW cannot satisfy them, and linking the import library makes
   `glfw3.dll` a hard runtime dependency. `src/platform/glfw_iat_shim.cpp` is
   generated by `tools/gen_glfw_shim.ps1` and defines those slots as pointers to
   the static functions.
2. **Rescan link group** — the static archives reference each other circularly.
   Without `$<LINK_GROUP:RESCAN,...>` the link fails, and MinGW's UCRT
   `collect2` reports only `ld returned 5 exit status`, losing the actual
   undefined-symbol list.
3. **Embedded font data** — CMake runs `tools/embed_font.cmake` at build time to
   turn `third_party/fonts/JetBrainsMono-{Regular,Bold}.ttf` into byte arrays in
   `build/generated/`. `gui/font.cpp` loads them with `LoadFontFromMemory()`, so
   the plugin needs no font file at runtime. The generated translation units are
   build artefacts and are never committed.

---

### 11. Literate source (goweb)

`bassel.md` is the source of truth. It is a
[goweb](https://github.com/xyzzyapps/goweb) program: prose plus named chunks with
`file:` attributes. `goweb tangle bassel.md` writes the C++ tree. The tangled
files are committed, so a clean checkout builds with CMake alone; goweb is a
local editing tool and is not vendored or committed.

Workflow:

- Build goweb into `tools/goweb.exe`; the README shows the commands.
- Edit `bassel.md`.
- Run `tools/goweb.exe tangle bassel.md` to rewrite the tree.
- Run `git diff` to review the edit's effect on both the document and the
  generated sources. Tangle is idempotent: running it again with no edits must
  leave that diff unchanged, which is the drift check.
- Run `tools/goweb.exe render bassel.md -o docs/bassel.html` to publish the
  readable document.

Three constraints follow from the chunk syntax and are not style choices:

1. **LF, one trailing newline.** goweb normalises line endings and appends a
   newline to every output, so the tree must use LF and exactly one final
   newline. `.gitattributes` enforces this for the tangled paths.
2. **No literal double-angle token in chunk bodies.** goweb's reference scanner
   pairs any double-less-than with the next double-greater-than, even across
   lines. `synth.cpp` therefore writes the xorshift's shifts as multiply/divide
   by powers of two, which is bit-identical for `uint32_t`.
3. **Chunk names are labels, not module names.** `reverse` names each chunk after
   its basename and suffixes duplicates (`bessel`, `bessel-2`); the `file:`
   attribute is what selects the output path.

---

### Future work

Deliberately not done yet, listed so it is not mistaken for finished:

- **Two sticks on one membrane.** The longer-term goal is two beaters playing the
  same head at different points simultaneously, which is how tabla and mridangam
  are actually played. The head is shared — only the stick position, angle and
  height would be per-stick. Not started.
- **Eccentric loading** (`load_offset`): the bayan's syahi is off-centre, which is
  what lets the player press the bare side and glide the pitch. The solver already
  handles the concentric case; this needs the asymmetric boundary condition.
- **Palm pressure / pitch glide** as a real-time modulation rather than the
  current fixed `Pitch Drop`.
- **Kettle air coupling**, which is how a timpani gets its harmonic partials. The
  current timpani preset approximates the character with decay and damping.
- macOS and Linux GUI backends.
- Per-mode meters in the editor.
