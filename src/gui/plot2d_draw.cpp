#include "gui/plot2d_draw.hpp"

#include <raylib.h>
#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace bassel::gui {
namespace {

constexpr int kSamples = 720;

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

// Maps a data point to screen space inside the plot rect. `plot` excludes the
// margins reserved for labels.
Vector2 to_screen(const UiRect &plot, double x, double y)
{
    const float px = plot.x + static_cast<float>(plot_normalise_x(x)) * plot.w;
    // Screen y grows downward, so the normalised value is inverted.
    const float py = plot.y + (1.0f - static_cast<float>(plot_normalise_y(y))) * plot.h;
    return Vector2{px, py};
}

void draw_grid(const UiRect &plot, float s)
{
    const Color grid_line{214, 218, 226, 255};
    const Color axis{150, 156, 168, 255};

    // Vertical gridlines every 5 units, matching the reference figure.
    for (int x = 0; x <= 30; x += 5) {
        const float px = plot.x + static_cast<float>(plot_normalise_x(x)) * plot.w;
        DrawLineV(Vector2{px, plot.y}, Vector2{px, plot.y + plot.h}, grid_line);
        char label[8];
        std::snprintf(label, sizeof(label), "%d", x);
        const int size = static_cast<int>(11.0f * s);
        const int w = MeasureText(label, size);
        DrawText(label, static_cast<int>(px - w * 0.5f),
                 static_cast<int>(plot.y + plot.h + 4.0f), size, Color{110, 114, 126, 255});
    }

    // Horizontal gridlines every 0.2.
    for (int i = 0; i <= 8; ++i) {
        const double y = kPlotYMin + 0.2 * static_cast<double>(i);
        const float py = plot.y + (1.0f - static_cast<float>(plot_normalise_y(y))) * plot.h;
        const bool is_zero = std::fabs(y) < 1e-9;
        DrawLineV(Vector2{plot.x, py}, Vector2{plot.x + plot.w, py},
                  is_zero ? axis : grid_line);

        char label[8];
        std::snprintf(label, sizeof(label), "%.1f", y);
        const int size = static_cast<int>(11.0f * s);
        const int w = MeasureText(label, size);
        DrawText(label, static_cast<int>(plot.x - w - 6.0f), static_cast<int>(py - size * 0.5f),
                 size, Color{110, 114, 126, 255});
    }

    // Axis labels.
    const int size = static_cast<int>(12.0f * s);
    DrawText("x", static_cast<int>(plot.x + plot.w * 0.5f),
             static_cast<int>(plot.y + plot.h + 20.0f), size, Color{90, 94, 106, 255});

    // The y label is rotated 90 degrees into the left margin. Written
    // horizontally it collided with the tab title above the plot.
    {
        const char *ylabel = "J_n(x)";
        const int w = MeasureText(ylabel, size);
        rlPushMatrix();
        rlTranslatef(plot.x - 12.0f * s, plot.y + plot.h * 0.5f + static_cast<float>(w) * 0.5f,
                     0.0f);
        rlRotatef(-90.0f, 0.0f, 0.0f, 1.0f);
        DrawText(ylabel, 0, 0, size, Color{90, 94, 106, 255});
        rlPopMatrix();
    }
}

// Draws a polyline through `ys`, which are values at evenly spaced x.
void draw_curve(const UiRect &plot, const float *ys, int count, Color color, float thickness)
{
    if (count < 2) return;
    const double dx = (kPlotXMax - kPlotXMin) / static_cast<double>(count - 1);
    for (int i = 1; i < count; ++i) {
        const double x0 = kPlotXMin + dx * static_cast<double>(i - 1);
        const double x1 = kPlotXMin + dx * static_cast<double>(i);
        // Clamp to the plot range so an excursion cannot draw outside the box.
        const double y0 = std::clamp(static_cast<double>(ys[i - 1]), kPlotYMin, kPlotYMax);
        const double y1 = std::clamp(static_cast<double>(ys[i]), kPlotYMin, kPlotYMax);
        DrawLineEx(to_screen(plot, x0, y0), to_screen(plot, x1, y1), thickness, color);
    }
}

// The dashed reference curve, drawn as short segments with gaps.
void draw_dashed(const UiRect &plot, const float *ys, int count)
{
    const Color color{150, 150, 158, 255};
    for (int i = 1; i < count; ++i) {
        // 6 on, 5 off, in samples.
        if ((i / 6) % 2 != 0) continue;
        const double dx = (kPlotXMax - kPlotXMin) / static_cast<double>(count - 1);
        const double x0 = kPlotXMin + dx * static_cast<double>(i - 1);
        const double x1 = kPlotXMin + dx * static_cast<double>(i);
        const double y0 = std::clamp(static_cast<double>(ys[i - 1]), kPlotYMin, kPlotYMax);
        const double y1 = std::clamp(static_cast<double>(ys[i]), kPlotYMin, kPlotYMax);
        DrawLineEx(to_screen(plot, x0, y0), to_screen(plot, x1, y1), 1.6f, color);
    }
}

void draw_zero_markers(const UiRect &plot, float s)
{
    // Small ticks on the x axis at every zero of every curve. These are the
    // mode frequencies, so they are the most important annotation on the tab.
    const Color marker{96, 100, 112, 255};
    for (int c = 0; c < kCurveCount; ++c) {
        double zeros[24];
        const int n = plot_zeros(bessel_curves()[c].order, kPlotXMin, kPlotXMax, zeros, 24);
        for (int i = 0; i < n; ++i) {
            const float px = plot.x + static_cast<float>(plot_normalise_x(zeros[i])) * plot.w;
            DrawLineV(Vector2{px, plot.y + plot.h}, Vector2{px, plot.y + plot.h + 4.0f * s},
                      with_alpha(marker, 170));
        }
    }
}

void draw_legend(const UiRect &plot, float s)
{
    const int size = static_cast<int>(12.0f * s);
    const float pad = 8.0f * s;
    const float line_h = 17.0f * s;

    // Legend box in the top right, as in the reference figure. The width must fit
// the widest label including the dashed "0.5 cos(x)" reference entry, otherwise
// the last line clips.
    float widest = 0.0f;
    for (int c = 0; c < kCurveCount; ++c)
        widest = std::max(widest, static_cast<float>(MeasureText(bessel_curves()[c].label, size)));
    widest = std::max(widest, static_cast<float>(MeasureText("0.5 cos(x)", size)));

    const int extra = 1; // the dashed reference entry
    const float box_w = widest + 66.0f * s;
    const float box_h = line_h * static_cast<float>(kCurveCount + extra) + pad * 2.0f;
    const Rectangle box{plot.x + plot.w - box_w - 10.0f * s, plot.y + 10.0f * s, box_w, box_h};

    DrawRectangleRec(box, Color{255, 255, 255, 225});
    DrawRectangleLinesEx(box, 1.0f, Color{214, 218, 226, 255});

    for (int c = 0; c < kCurveCount; ++c) {
        const float y = box.y + pad + line_h * static_cast<float>(c) + line_h * 0.5f;
        const Color col = unpack(bessel_curves()[c].rgba);
        DrawLineEx(Vector2{box.x + pad, y}, Vector2{box.x + pad + 22.0f * s, y}, 2.4f, col);
        DrawText(bessel_curves()[c].label, static_cast<int>(box.x + pad + 28.0f * s),
                 static_cast<int>(y - size * 0.5f), size, Color{60, 64, 74, 255});
    }

    // Dashed reference entry.
    const float y = box.y + pad + line_h * static_cast<float>(kCurveCount) + line_h * 0.5f;
    for (int i = 0; i < 3; ++i) {
        const float x0 = box.x + pad + static_cast<float>(i) * 8.0f * s;
        DrawLineEx(Vector2{x0, y}, Vector2{x0 + 4.0f * s, y}, 1.6f, Color{150, 150, 158, 255});
    }
    DrawText("0.5 cos(x)", static_cast<int>(box.x + pad + 28.0f * s),
             static_cast<int>(y - size * 0.5f), size, Color{60, 64, 74, 255});
}

} // namespace

namespace {

// Word-wraps `text` to `max_width` and draws it from (x, y) downward.
// Splitting on spaces before measuring keeps every word intact, which the
// earlier inline version got wrong by dropping the word that forced the wrap.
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

        // Candidate line: current text, a space, then this word.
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

} // namespace

void draw_bessel_plot(const UiRect &area, float s)
{
    // Reserve margins for the axis labels, and a block at the bottom for the
    // wrapping caption. Everything must stay inside `area`: the panel sits
    // directly below it, so drawing past the bottom overlapped the controls.
    const float margin_left = 46.0f * s;
    const float margin_right = 14.0f * s;
    const float margin_top = 14.0f * s;
    const float axis_label_h = 20.0f * s;   // the x tick row plus the "x" label
    const float caption_h = 3.0f * 15.5f * s; // up to three wrapped lines

    const float plot_h = std::max(40.0f, area.h - margin_top - axis_label_h - caption_h - 8.0f * s);
    const UiRect plot{area.x + margin_left, area.y + margin_top,
                      std::max(20.0f, area.w - margin_left - margin_right), plot_h};

    // Plot background and frame.
    DrawRectangleRec(Rectangle{plot.x, plot.y, plot.w, plot.h}, Color{255, 255, 255, 255});
    draw_grid(plot, s);

    // Dashed reference first, so the real curves sit on top of it.
    static float reference[kSamples];
    sample_cosine_reference(kPlotXMin, kPlotXMax, kSamples, reference);
    draw_dashed(plot, reference, kSamples);

    static float samples[kSamples];
    for (int c = 0; c < kCurveCount; ++c) {
        sample_bessel(bessel_curves()[c].order, kPlotXMin, kPlotXMax, kSamples, samples);
        draw_curve(plot, samples, kSamples, unpack(bessel_curves()[c].rgba), 2.2f);
    }

    draw_zero_markers(plot, s);

    // Frame last so the curves cannot cover it.
    DrawRectangleLinesEx(Rectangle{plot.x, plot.y, plot.w, plot.h}, 1.0f,
                         Color{150, 156, 168, 255});

    draw_legend(plot, s);

    // Caption starts below the axis labels and stays within the reserved block.
    const float caption_y = plot.y + plot.h + axis_label_h + 2.0f * s;
    draw_wrapped_caption(plot.x, caption_y, plot.w, s, bessel_tab_caption(), 3);
}

} // namespace bassel::gui