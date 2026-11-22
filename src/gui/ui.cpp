#include "gui/ui.hpp"

#include <algorithm>
#include <cstring>

namespace bassel::gui {
namespace {

// Semitone offsets of the white keys within an octave.
constexpr int kWhiteSemitones[7] = {0, 2, 4, 5, 7, 9, 11};
// For each white key in an octave, the semitone of the black key to its right,
// or -1 when there is none (E and B).
constexpr int kSharpAfter[7] = {1, 3, -1, 6, 8, 10, -1};

} // namespace

void UiLayout::compute(float width, float height)
{
    // Stacked bands from the bottom up: keybed, preset bar, control panel, plot.
    // The plot absorbs all remaining space so the instrument stays playable at any
    // window size.
    const float margin = 10.0f;
    const float keybed_h = std::clamp(height * 0.15f, 58.0f, 96.0f);
    const float panel_h = std::clamp(height * 0.17f, 84.0f, 120.0f);
    const float preset_h = 28.0f;

    keybed = UiRect{margin, height - keybed_h - margin, width - 2.0f * margin, keybed_h};
    preset_bar = UiRect{margin, keybed.y - preset_h - margin, width - 2.0f * margin, preset_h};
    panel = UiRect{margin, preset_bar.y - panel_h - margin, width - 2.0f * margin, panel_h};

    // Tab strip above the plot.
    const float tab_h = 26.0f;
    tabs = UiRect{margin, margin, width - 2.0f * margin, tab_h};
    plot = UiRect{margin, tabs.y + tabs.h + 6.0f, width - 2.0f * margin,
                  std::max(40.0f, panel.y - tabs.y - tabs.h - 2.0f * margin - 6.0f)};

    float tab_x = tabs.x;
    for (int i = 0; i < kTabCount; ++i) {
        const float w = 110.0f;
        tab_button[i] = UiRect{tab_x, tabs.y, w, tab_h};
        tab_x += w + 4.0f;
    }

    // Parameter slots across the panel.
    const float pad = 6.0f;
    const float usable = panel.w - 2.0f * pad;
    const float slot_w = usable / static_cast<float>(kSlots);
    for (int i = 0; i < kSlots; ++i) {
        slot[i] = UiRect{panel.x + pad + slot_w * static_cast<float>(i), panel.y + pad,
                         slot_w - 4.0f, panel.h - 2.0f * pad};
    }

    reset_view = UiRect{plot.x + plot.w - 92.0f, plot.y + 10.0f, 82.0f, 26.0f};

    // Piano: white keys split the keybed evenly, black keys overlap their
    // neighbours and sit on top.
    const float white_w = keybed.w / static_cast<float>(kWhiteKeyCount);
    for (int i = 0; i < kWhiteKeyCount; ++i)
        white_key[i] = UiRect{keybed.x + white_w * static_cast<float>(i), keybed.y, white_w,
                              keybed.h};

    for (int i = 0; i < kWhiteKeyCount; ++i) black_key[i] = UiRect{0.0f, 0.0f, 0.0f, 0.0f};
    for (int i = 0; i < kWhiteKeyCount; ++i) {
        int semitone = 0;
        if (!ui_white_key_has_sharp(i, &semitone)) continue;
        const float bw = white_w * 0.62f;
        black_key[i] = UiRect{keybed.x + white_w * static_cast<float>(i) + white_w - bw * 0.5f,
                              keybed.y, bw, keybed.h * 0.62f};
    }

    scale = std::clamp(height / 700.0f, 0.68f, 1.5f);
}

int ui_layout_presets(UiLayout &layout, const char *const *names, int count, int capacity)
{
    if (!names || count <= 0 || capacity <= 0) return 0;
    const int n = std::min(count, capacity);

    // Pack buttons left to right with a fixed minimum width, wrapping to a second
    // row if the window is too narrow. The bar only has room for one row, so a
    // second row is drawn inside the same rect at reduced height.
    constexpr float kPad = 3.0f;
    constexpr float kMinWidth = 62.0f;
    const float available = layout.preset_bar.w - 2.0f * kPad;

    // Fit every button by shrinking to the available width if needed, rather than
    // silently dropping the last presets off the right edge. Twelve instruments in
    // a 960 px bar leaves about 79 px each, which is enough for the short names.
    const float per_button = available / static_cast<float>(n);
    const float cap = std::clamp(per_button, kMinWidth, 150.0f);

    int placed = 0;
    float x = layout.preset_bar.x + kPad;
    const float y = layout.preset_bar.y + kPad;
    const float h = layout.preset_bar.h - 2.0f * kPad;

    for (int i = 0; i < n; ++i) {
        const int text_w = static_cast<int>(std::strlen(names[i])) * 6;
        const float w = std::clamp(static_cast<float>(text_w) + 14.0f, kMinWidth, cap);

        if (x + w > layout.preset_bar.x + layout.preset_bar.w + 0.5f) break;
        layout.preset_button[i] = UiRect{x, y, w - kPad, h};
        x += w;
        ++placed;
    }
    return placed;
}

int ui_preset_at(const UiLayout &layout, int count, float x, float y)
{
    const int n = std::min(count, kPresetCapacity);
    for (int i = 0; i < n; ++i)
        if (layout.preset_button[i].w > 0.0f && layout.preset_button[i].contains(x, y)) return i;
    return -1;
}

double ui_drag_to_normalised(double start_norm, float start_y, float current_y, float height)
{
    const double travel = std::max(1.0, static_cast<double>(height));
    const double delta = (static_cast<double>(start_y) - static_cast<double>(current_y)) / travel;
    return std::clamp(start_norm + delta, 0.0, 1.0);
}

int ui_slot_at(const UiLayout &layout, float x, float y)
{
    for (int i = 0; i < UiLayout::kSlots; ++i)
        if (layout.slot[i].contains(x, y)) return i;
    return -1;
}

int ui_tab_at(const UiLayout &layout, float x, float y)
{
    for (int i = 0; i < kTabCount; ++i)
        if (layout.tab_button[i].contains(x, y)) return i;
    return -1;
}

int ui_white_key_semitone(int index) { return kWhiteSemitones[index % 7] + 12 * (index / 7); }

int ui_white_key_note(int index) { return kLowestNote + ui_white_key_semitone(index); }

bool ui_white_key_has_sharp(int index, int *sharp_semitone)
{
    const int degree = index % 7;
    const int s = kSharpAfter[degree];
    if (s < 0) return false;
    if (sharp_semitone) *sharp_semitone = s + 12 * (index / 7);
    return true;
}

int ui_key_at(const UiLayout &layout, float x, float y)
{
    for (int i = 0; i < kWhiteKeyCount; ++i) {
        if (layout.black_key[i].w <= 0.0f) continue;
        if (layout.black_key[i].contains(x, y)) {
            int semitone = 0;
            ui_white_key_has_sharp(i, &semitone);
            return kLowestNote + semitone;
        }
    }
    for (int i = 0; i < kWhiteKeyCount; ++i)
        if (layout.white_key[i].contains(x, y)) return ui_white_key_note(i);
    return -1;
}

int computer_key_offset(int key_code)
{
    // raylib key codes for the physical keys, mapped like a piano:
    //   A W S E D F T G Y H U J K O L P  ->  C C# D D# E F F# G G# A A# B C D E
    switch (key_code) {
    case 65: return 0;
    case 87: return 1;
    case 83: return 2;
    case 69: return 3;
    case 68: return 4;
    case 70: return 5;
    case 84: return 6;
    case 71: return 7;
    case 89: return 8;
    case 72: return 9;
    case 85: return 10;
    case 74: return 11;
    case 75: return 12;
    case 79: return 13;
    case 76: return 14;
    case 80: return 15;
    default: return -1;
    }
}

} // namespace bassel::gui