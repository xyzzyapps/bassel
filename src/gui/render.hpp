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

    // Loaded-shape table for the current loading, rebuilt only when the loading
    // changes (it costs one solver pass plus the normalisation scans).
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
