#include "gui/font.hpp"

#include "core/log.hpp"

#include <cmath>
#include <cstddef>

// Definitions live in the generated translation units (tools/embed_font.cmake).
namespace bassel::gui::font_data {
extern const unsigned char jetbrains_mono_regular[];
extern const std::size_t jetbrains_mono_regular_len;
extern const unsigned char jetbrains_mono_bold[];
extern const std::size_t jetbrains_mono_bold_len;
} // namespace bassel::gui::font_data

namespace bassel::gui {
namespace {

// Rasterise at a generous size and scale down with bilinear filtering. raylib
// builds one atlas per face at this size; the UI draws between 9 and 18 px.
constexpr int kFontBaseSize = 48;
constexpr float kFontSpacing = 0.0f;

Font g_regular{};
Font g_bold{};
bool g_font_ready = false;

const Font &face(FontStyle style)
{
    if (style == FontStyle::Bold && g_bold.texture.id != 0) return g_bold;
    return g_regular;
}

Font load_face(const unsigned char *data, std::size_t len, const char *name)
{
    Font f = LoadFontFromMemory(".ttf", data, static_cast<int>(len), kFontBaseSize, nullptr, 0);
    if (!IsFontValid(f)) {
        core::log::error("font: failed to load %s", name);
        return Font{};
    }
    // The atlas is rendered at 48 px and sampled at UI sizes; bilinear avoids
    // the hard edges a point filter gives when scaling a large glyph down.
    SetTextureFilter(f.texture, TEXTURE_FILTER_BILINEAR);
    return f;
}

} // namespace

bool font_load()
{
    if (g_font_ready) return true;

    g_regular = load_face(font_data::jetbrains_mono_regular, font_data::jetbrains_mono_regular_len,
                          "JetBrains Mono Regular");
    g_bold = load_face(font_data::jetbrains_mono_bold, font_data::jetbrains_mono_bold_len,
                       "JetBrains Mono Bold");

    g_font_ready = (g_regular.texture.id != 0);
    if (g_font_ready) {
        core::log::info("font: JetBrains Mono loaded (base %d px, bold=%d)", kFontBaseSize,
                        g_bold.texture.id != 0 ? 1 : 0);
    } else {
        core::log::warn("font: falling back to raylib's built-in text");
        g_bold = Font{};
    }
    return g_font_ready;
}

void font_unload()
{
    if (g_regular.texture.id != 0) UnloadFont(g_regular);
    if (g_bold.texture.id != 0) UnloadFont(g_bold);
    g_regular = Font{};
    g_bold = Font{};
    g_font_ready = false;
}

void draw_text(const char *s, float x, float y, float size, Color colour, FontStyle style)
{
    if (!s || !*s || size <= 0.0f) return;

    if (!g_font_ready) {
        DrawText(s, static_cast<int>(std::lround(x)), static_cast<int>(std::lround(y)),
                 static_cast<int>(std::lround(size)), colour);
        return;
    }
    DrawTextEx(face(style), s, Vector2{x, y}, size, kFontSpacing, colour);
}

float measure_text(const char *s, float size, FontStyle style)
{
    if (!s || !*s || size <= 0.0f) return 0.0f;

    if (!g_font_ready) return static_cast<float>(MeasureText(s, static_cast<int>(std::lround(size))));
    return MeasureTextEx(face(style), s, size, kFontSpacing).x;
}

} // namespace bassel::gui
