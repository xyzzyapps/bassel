#include "gui/plot2d_draw.hpp"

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
        const int w = MeasureText(label, size);
        DrawText(label, static_cast<int>(px - w * 0.5f),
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
        const int w = MeasureText(label, size);
        DrawText(label, static_cast<int>(plot.x - w - 6.0f), static_cast<int>(py - size * 0.5f),
                 size, Color{120, 124, 136, 255});
    }

    const int size = static_cast<int>(11.0f * s);
    const int xw = MeasureText("r / R", size);
    DrawText("r / R", static_cast<int>(plot.x + plot.w - static_cast<float>(xw)),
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

// Colormap for the top-down view. Diverging, so a mode's positive and negative
// lobes are both readable and opposite in sign reads as opposite in hue.
Color signed_colormap(float t)
{
    // t in [-1, 1]
    const float a = std::clamp(std::fabs(t), 0.0f, 1.0f);
    Color base;
    if (t < 0.0f) {
        // blue end
        base = Color{static_cast<unsigned char>(230.0f - 190.0f * a),
                     static_cast<unsigned char>(238.0f - 150.0f * a),
                     static_cast<unsigned char>(252.0f - 5.0f * a), 255};
    } else {
        // pink end
        base = Color{static_cast<unsigned char>(252.0f - 5.0f * a),
                     static_cast<unsigned char>(238.0f - 160.0f * a),
                     static_cast<unsigned char>(242.0f - 90.0f * a), 255};
    }
    return base;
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
        gain[i] = display_gain(snap.amplitude[i], snap.envelope[i]);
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
        // Show the strongest mode at full height, with its real sign.
        gain[strongest] = (snap.amplitude[strongest] < 0.0f) ? -1.0f : 1.0f;
        peak = 1.0f;
    }

    const float cell = (2.0f * radius) / static_cast<float>(kDiscResolution);

    for (int j = 0; j < kDiscResolution; ++j) {
        for (int i = 0; i < kDiscResolution; ++i) {
            // Cell centre in normalised disc coordinates.
            const float u = ((static_cast<float>(i) + 0.5f) / static_cast<float>(kDiscResolution)) * 2.0f - 1.0f;
            const float v = ((static_cast<float>(j) + 0.5f) / static_cast<float>(kDiscResolution)) * 2.0f - 1.0f;

            const float rho = std::sqrt(u * u + v * v);
            if (rho > 1.0f) continue; // outside the head

            const float phi = std::atan2(v, u);

            float h = 0.0f;
            for (int k = 0; k < core::kModeCount; ++k) {
                const core::Mode &md = table.modes[k];
                const float a = gain[k];
                if (std::fabs(a) < 0.004f) continue;
                const float radial = static_cast<float>(core::radial_shape(md.n, md.m, rho));
                const float angular =
                    (md.n == 0) ? 1.0f
                                : std::cos(static_cast<float>(md.n) * (phi - snap.strike_phi));
                h += a * radial * angular;
            }

            const float t = (peak > 1e-6f) ? (h / peak) : 0.0f;
            const Color c = signed_colormap(t);

            DrawRectangle(static_cast<int>(cx + u * radius - cell * 0.5f),
                          static_cast<int>(cy + v * radius - cell * 0.5f),
                          static_cast<int>(cell) + 1, static_cast<int>(cell) + 1, c);
        }
    }

    // Rim, so the disc reads as a head rather than a smear.
    DrawRing(Vector2{cx, cy}, radius - 1.0f, radius + 1.0f, 0.0f, 360.0f, 72,
             Color{120, 126, 140, 255});

    // Label so the panel is self-explanatory, and names the strongest mode in
    // Loudest mode so the reader knows which family they are looking at.
    const int size = static_cast<int>(10.5f * s);
    char caption[96];
    if (mode == DiscMode::Loudest) {
        const core::Mode &md = core::mode_table().modes[strongest];
        std::snprintf(caption, sizeof(caption), "strongest mode  n=%d m=%d", md.n, md.m);
    } else {
        std::snprintf(caption, sizeof(caption), "sum of all modes");
    }
    DrawText(caption, static_cast<int>(plot.x + 4.0f), static_cast<int>(plot.y + plot.h - size - 2.0f),
             size, Color{120, 124, 136, 255});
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

        if (line_len > 0 && MeasureText(candidate, size) > max_width) {
            if (lines >= max_lines) return;
            DrawText(line, static_cast<int>(x), static_cast<int>(y), size, colour);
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
        DrawText(line, static_cast<int>(x), static_cast<int>(y), size, colour);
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
        widest = std::max(widest, static_cast<float>(MeasureText(label, size)));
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
        DrawText(label, static_cast<int>(box.x + pad + 18.0f * s),
                 static_cast<int>(y - size * 0.5f), size, Color{64, 68, 78, 255});
    }
}

} // namespace

void draw_bessel_plot(const UiRect &area, float s, const core::Snapshot &snap, float,
                      bool loudest_only)
{
    const float margin_top = 20.0f * s;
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

    for (int k = 0; k < core::kModeCount; ++k) {
        const int i = order[k];
        const core::Mode &md = table.modes[i];
        const float gain = display_gain(snap.amplitude[i], snap.envelope[i]);
        if (std::fabs(gain) < 0.004f) continue;

        sample_mode_shape(md.n, md.m, gain, kSamples, samples);
        const unsigned char alpha = static_cast<unsigned char>(90 + 165.0f * std::fabs(gain));
        const float thickness = 1.4f + 1.6f * std::fabs(gain);
        draw_polyline(plot, samples, kSamples,
                      with_alpha(unpack(mode_colour(md.n)), alpha), thickness);
    }

    DrawRectangleLinesEx(Rectangle{plot.x, plot.y, plot.w, plot.h}, 1.0f,
                         Color{150, 156, 168, 255});

    // Panel title.
    {
        const int size = static_cast<int>(11.0f * s);
        DrawText("radial profile  J_n(k r)", static_cast<int>(plot.x),
                 static_cast<int>(plot.y - 15.0f * s), size, Color{96, 100, 112, 255});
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
        DrawText("top-down surface  J_n(k r) cos(n phi)", static_cast<int>(disc_area.x),
                 static_cast<int>(disc_area.y - 15.0f * s), size, Color{96, 100, 112, 255});
    }

    draw_legend(plot, s);

    const float caption_y = plot.y + plot.h + axis_label_h + 4.0f * s;
    draw_wrapped_caption(plot.x, caption_y, area.w - margin_left - 8.0f * s, s,
                         bessel_tab_caption(), 3);
}

} // namespace bassel::gui