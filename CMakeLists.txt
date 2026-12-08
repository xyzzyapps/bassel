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
