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

// Colormap for the top-down view, quantised into bands.
//
// A smooth gradient looks pretty and communicates nothing: you cannot tell where
// one lobe ends and the next begins, so the mode structure is invisible. Quantising
// to a fixed number of levels turns the disc into a contour map, where each band
// boundary is a level set and the lobe count becomes countable at a glance.
//
// t in [-1, 1]; returns the band colour plus the band index and level so the caller
// can detect boundaries.
struct Band {
    Color colour;
    int index;   // -kBands..+kBands
    float level; // signed value of that band's centre
};

inline constexpr int kContourBands = 5;

Color band_colour(int index)
{
    // index -5..+5. Blue for negative, white at 0, pink for positive.
    if (index == 0) return Color{252, 252, 254, 255};

    const float a = static_cast<float>(std::abs(index)) / static_cast<float>(kContourBands);
    if (index < 0) {
        // blue end
        return Color{static_cast<unsigned char>(238.0f - 190.0f * a),
                     static_cast<unsigned char>(244.0f - 150.0f * a),
                     static_cast<unsigned char>(252.0f - 8.0f * a), 255};
    }
    // pink end
    return Color{static_cast<unsigned char>(252.0f - 6.0f * a),
                 static_cast<unsigned char>(240.0f - 158.0f * a),
                 static_cast<unsigned char>(244.0f - 92.0f * a), 255};
}

Band band_for(float t)
{
    t = std::clamp(t, -1.0f, 1.0f);
    // Quantise to 2*kContourBands+1 bands, so index 0 is the rest band.
    int idx = static_cast<int>(std::lround(t * static_cast<float>(kContourBands)));
    idx = std::clamp(idx, -kContourBands, kContourBands);
    return Band{band_colour(idx), idx, static_cast<float>(idx) / static_cast<float>(kContourBands)};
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
        // Envelope for magnitude, phase_sign for the sign. NOT amplitude: its sign
        // rotates at the mode frequency, which made this disc strobe between
        // polarity states every frame -- exactly what the user reported as
        // "constantly changing colours".
        gain[i] = snap.envelope[i] * snap.phase_sign[i];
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
        // Show the strongest mode at full height, with its fixed sign.
        gain[strongest] = snap.phase_sign[strongest];
        peak = 1.0f;
    }

    const float cell = (2.0f * radius) / static_cast<float>(kDiscResolution);

    // Two passes over the same field. The first fills contour bands; the second
    // draws the outline wherever the band index changes, which is a level set.
    // Filling alone was tried and is exactly what the user reported as
    // "just colourful" -- bands without boundaries read as a smear, not a shape.
    static int band_index[kDiscResolution * kDiscResolution];

    // Radial lookup table. The disc is only 44 cells across, so a 256-entry
    // table is far finer than one cell; it turns tens of thousands of Bessel
    // evaluations per frame into a few thousand.
    constexpr int kRadialLut = 256;
    float radial_lut[core::kModeCount][kRadialLut];
    for (int k = 0; k < core::kModeCount; ++k)
        for (int q = 0; q < kRadialLut; ++q)
            radial_lut[k][q] = static_cast<float>(core::radial_shape(
                table.modes[k].n, table.modes[k].m,
                static_cast<double>(q) / static_cast<double>(kRadialLut - 1)));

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
                                : std::cos(static_cast<float>(md.n) * (phi - snap.strike_phi));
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

    // Boundary pass: darken every cell whose neighbour is in a different band.
    // This is what turns the fill into something you can read, and it makes the
    // lobe structure countable.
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

    // Nodal lines: where the displacement crosses zero. For a single mode these are
    // exactly the nodal circles and diameters, which is the whole point of the
    // panel, so they are drawn solid black on top of everything.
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

    // Colour key, so the bands mean something without a manual.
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

    // Rim, so the disc reads as a head rather than a smear.
    DrawRing(Vector2{cx, cy}, radius - 1.0f, radius + 1.0f, 0.0f, 360.0f, 72,
             Color{90, 96, 110, 255});

    // Label so the panel is self-explanatory, and names the strongest mode in
    // Loudest mode so the reader knows which family they are looking at.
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

} // namespace

void draw_bessel_plot(const UiRect &area, float s, const core::Snapshot &snap, float,
                      bool loudest_only, CurveScale curve_scale)
{
    const float margin_top = 30.0f * s;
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

    // The loudest envelope on this frame, used only for the amplitude mode's
    // relative sizing.
    float loudest_env = 0.0f;
    for (int i = 0; i < core::kModeCount; ++i)
        loudest_env = std::max(loudest_env, snap.envelope[i]);

    for (int k = 0; k < core::kModeCount; ++k) {
        const int i = order[k];
        const core::Mode &md = table.modes[i];

        // Level, in [0,1], independent of how the curve is sized. Drives opacity
        // and thickness so a quiet mode is still visible but visibly quiet.
        const float level = (loudest_env > 1e-9f) ? (snap.envelope[i] / loudest_env) : 0.0f;

        float height_gain = 0.0f;
        if (curve_scale == CurveScale::Normalised) {
            // Every mode draws at full height: the question here is "what shape is
            // this", and answering that is what makes the families comparable. The
            // sign is the mode's fixed strike phase, not the rotating displacement.
            height_gain = snap.phase_sign[i];
        } else {
            // Level mode: magnitude from the envelope, fixed sign.
            height_gain = snap.envelope[i] * snap.phase_sign[i];
        }

        // Skip only what is genuinely silent. In normalised mode a mode still
        // draws while it is audible, however far down the decay it is.
        if (level < 0.002f) continue;
        if (curve_scale == CurveScale::Amplitude && std::fabs(height_gain) < 0.004f) continue;

        sample_mode_shape(md.n, md.m, height_gain, kSamples, samples);

        // Opacity ramps with sqrt(level) so quiet modes stay legible rather than
        // fading out entirely.
        const float a = std::sqrt(std::clamp(level, 0.0f, 1.0f));
        const unsigned char alpha = static_cast<unsigned char>(70.0f + 175.0f * a);
        const float thickness = 1.2f + 1.5f * a;
        draw_polyline(plot, samples, kSamples,
                      with_alpha(unpack(mode_colour(md.n)), alpha), thickness);
    }

    DrawRectangleLinesEx(Rectangle{plot.x, plot.y, plot.w, plot.h}, 1.0f,
                         Color{150, 156, 168, 255});

    // Panel titles sit on their own row ABOVE the plot rect, so they cannot collide
    // with the toggles that float in the top-right corner.
    {
        const int size = static_cast<int>(11.0f * s);
        draw_text("radial profile  J_n(k r)", static_cast<int>(plot.x),
                 static_cast<int>(area.y + margin_top - 14.0f * s), size,
                 Color{96, 100, 112, 255});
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
        draw_text("top-down surface  J_n(k r) cos(n phi)", static_cast<int>(disc_area.x),
                 static_cast<int>(area.y + margin_top - 14.0f * s), size,
                 Color{96, 100, 112, 255});
    }

    draw_legend(plot, s);

    const float caption_y = plot.y + plot.h + axis_label_h + 4.0f * s;
    draw_wrapped_caption(plot.x, caption_y, area.w - margin_left - 8.0f * s, s,
                         bessel_tab_caption(), 3);
}

} // namespace bassel::gui
