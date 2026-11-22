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

void draw_grid(const UiRect &plot, float s)
{
    const Color grid_line{216, 220, 228, 255};
    const Color axis{140, 146, 158, 255};

    // Vertical gridlines every 0.2 of the radius.
    for (int i = 0; i <= 5; ++i) {
        const double rho = 0.2 * static_cast<double>(i);
        const float px = plot.x + static_cast<float>(plot_normalise_x(rho)) * plot.w;
        DrawLineV(Vector2{px, plot.y}, Vector2{px, plot.y + plot.h}, grid_line);
        char label[8];
        std::snprintf(label, sizeof(label), "%.1f", rho);
        const int size = static_cast<int>(11.0f * s);
        const int w = MeasureText(label, size);
        DrawText(label, static_cast<int>(px - w * 0.5f),
                 static_cast<int>(plot.y + plot.h + 5.0f), size, Color{110, 114, 126, 255});
    }

    // Horizontal gridlines, with the rest plane emphasised. One decimal keeps the
    // labels narrow enough to clear the rotated axis title.
    for (int i = 0; i <= 8; ++i) {
        const double y = kPlotYMin + 0.25 * static_cast<double>(i);
        const float py = plot.y + (1.0f - static_cast<float>(plot_normalise_y(y))) * plot.h;
        const bool is_zero = std::fabs(y) < 1e-9;
        DrawLineV(Vector2{plot.x, py}, Vector2{plot.x + plot.w, py}, is_zero ? axis : grid_line);

        char label[8];
        std::snprintf(label, sizeof(label), "%+.1f", y);
        const int size = static_cast<int>(11.0f * s);
        const int w = MeasureText(label, size);
        DrawText(label, static_cast<int>(plot.x - w - 8.0f), static_cast<int>(py - size * 0.5f),
                 size, Color{110, 114, 126, 255});
    }

    const int size = static_cast<int>(12.0f * s);
    // x axis title, placed at the far right of the tick row so it cannot collide
    // with the first tick label or the caption underneath.
    const int xw = MeasureText("r / R", size);
    DrawText("r / R", static_cast<int>(plot.x + plot.w - static_cast<float>(xw)),
             static_cast<int>(plot.y + plot.h + 5.0f), size, Color{90, 94, 106, 255});

    // Rotated y title, parked in the outer margin well clear of the tick labels.
    {
        const char *ylabel = "mode shape";
        const int w = MeasureText(ylabel, size);
        rlPushMatrix();
        rlTranslatef(plot.x - 54.0f * s, plot.y + plot.h * 0.5f + static_cast<float>(w) * 0.5f,
                     0.0f);
        rlRotatef(-90.0f, 0.0f, 0.0f, 1.0f);
        DrawText(ylabel, 0, 0, size, Color{90, 94, 106, 255});
        rlPopMatrix();
    }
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

// Word-wraps `text` to `max_width` and draws it from (x, y) downward.
// `max_lines` bounds the output so the caption can never overflow its block.
void draw_wrapped_caption(float x, float y, float max_width, float s, const char *text,
                          int max_lines)
{
    const int size = static_cast<int>(11.5f * s);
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

// Legend: one row per angular family, with the order count. The modes are
// grouped by n because that is the property the colour encodes.
void draw_legend(const UiRect &plot, float s)
{
    const int size = static_cast<int>(11.5f * s);
    const float pad = 7.0f * s;
    const float row_h = 15.0f * s;
    const int rows = core::kMaxN + 1;

    float widest = 0.0f;
    for (int n = 0; n <= core::kMaxN; ++n) {
        char label[24];
        std::snprintf(label, sizeof(label), "n = %d", n);
        widest = std::max(widest, static_cast<float>(MeasureText(label, size)));
    }

    const float box_w = widest + 34.0f * s;
    const float box_h = row_h * static_cast<float>(rows) + pad * 2.0f;
    const Rectangle box{plot.x + plot.w - box_w - 10.0f * s, plot.y + 10.0f * s, box_w, box_h};

    DrawRectangleRec(box, Color{255, 255, 255, 232});
    DrawRectangleLinesEx(box, 1.0f, Color{214, 218, 226, 255});

    for (int n = 0; n <= core::kMaxN; ++n) {
        const float y = box.y + pad + row_h * static_cast<float>(n) + row_h * 0.5f;
        const Color col = unpack(mode_colour(n));
        DrawLineEx(Vector2{box.x + pad, y}, Vector2{box.x + pad + 16.0f * s, y}, 2.4f, col);
        char label[24];
        std::snprintf(label, sizeof(label), "n = %d", n);
        DrawText(label, static_cast<int>(box.x + pad + 22.0f * s),
                 static_cast<int>(y - size * 0.5f), size, Color{60, 64, 74, 255});
    }
}

} // namespace

void draw_bessel_plot(const UiRect &area, float s, const core::Snapshot &snap, float)
{
    const float margin_left = 66.0f * s;
    const float margin_right = 14.0f * s;
    const float margin_top = 22.0f * s;
    const float axis_label_h = 22.0f * s;
    const float caption_h = 3.0f * 15.5f * s;

    const float plot_h =
        std::max(40.0f, area.h - margin_top - axis_label_h - caption_h - 8.0f * s);
    const UiRect plot{area.x + margin_left, area.y + margin_top,
                      std::max(20.0f, area.w - margin_left - margin_right), plot_h};

    DrawRectangleRec(Rectangle{plot.x, plot.y, plot.w, plot.h}, Color{255, 255, 255, 255});
    draw_grid(plot, s);

    static float samples[kSamples];

    // Ghost curves for the brightest families only: drawing all 24 turned the
    // plot into a haystack, and the point of the ghost is to show motion for the
    // modes you can actually see.
    const core::ModeTable &table = core::mode_table();
    constexpr float kGhostGain = 0.55f;
    for (int i = 0; i < core::kModeCount; ++i) {
        const core::Mode &md = table.modes[i];
        if (md.m > 2) continue; // only the first two radial orders
        sample_mode_shape(md.n, md.m, kGhostGain, kSamples, samples);
        const Color base = unpack(mode_colour(md.n));
        draw_polyline(plot, samples, kSamples, with_alpha(base, 26), 1.0f);
    }

    // Live curves, drawn dimmest-first so the loudest mode ends up on top.
    int order[core::kModeCount];
    for (int i = 0; i < core::kModeCount; ++i) order[i] = i;
    std::sort(order, order + core::kModeCount, [&](int a, int b) {
        return snap.envelope[a] < snap.envelope[b];
    });

    for (int k = 0; k < core::kModeCount; ++k) {
        const int i = order[k];
        const core::Mode &md = table.modes[i];
        const float gain = display_gain(snap.amplitude[i], snap.envelope[i]);
        if (std::fabs(gain) < 0.004f) continue;

        sample_mode_shape(md.n, md.m, gain, kSamples, samples);
        const Color base = unpack(mode_colour(md.n));
        // Louder modes are drawn more opaque, so the dominant partial reads
        // immediately.
        const unsigned char alpha =
            static_cast<unsigned char>(90 + 165.0f * std::fabs(gain));
        const float thickness = 1.5f + 1.7f * std::fabs(gain);
        draw_polyline(plot, samples, kSamples, with_alpha(base, alpha), thickness);
    }

    DrawRectangleLinesEx(Rectangle{plot.x, plot.y, plot.w, plot.h}, 1.0f,
                         Color{150, 156, 168, 255});

    draw_legend(plot, s);

    const float caption_y = plot.y + plot.h + axis_label_h + 6.0f * s;
    draw_wrapped_caption(plot.x, caption_y, plot.w, s, bessel_tab_caption(), 3);
}

} // namespace bassel::gui
