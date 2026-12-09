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
    // Current loading from the parameter mirror, for the loaded-shape displays.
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
