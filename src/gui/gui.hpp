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
