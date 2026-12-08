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
