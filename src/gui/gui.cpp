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
