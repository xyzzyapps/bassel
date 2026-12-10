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

    // The vertical axis is dimensionless: a peak-normalised shape in one mode
    // and a level relative to the display reference in the other.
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
    if (index == 0) return Color{252, 252, 254, 255};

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
