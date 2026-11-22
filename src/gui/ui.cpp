#include "gui/ui.hpp"

#include <algorithm>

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
    // Three fixed bands from the bottom up: keybed, control panel, plot. The
    // plot absorbs all remaining space, so the instrument stays playable at any
    // window size.
    const float margin = 10.0f;
    const float keybed_h = std::clamp(height * 0.16f, 64.0f, 104.0f);
    const float panel_h = std::clamp(height * 0.18f, 88.0f, 128.0f);

    keybed = UiRect{margin, height - keybed_h - margin, width - 2.0f * margin, keybed_h};
    panel = UiRect{margin, keybed.y - panel_h - margin, width - 2.0f * margin, panel_h};

    // Tab strip sits directly above the plot area.
    const float tab_h = 26.0f;
    tabs = UiRect{margin, margin, width - 2.0f * margin, tab_h};
    plot = UiRect{margin, tabs.y + tabs.h + 6.0f, width - 2.0f * margin,
                  panel.y - tabs.y - tabs.h - 2.0f * margin - 6.0f};

    // Each tab button is sized to its label plus padding, laid left to right.
    float tab_x = tabs.x;
    for (int i = 0; i < kTabCount; ++i) {
        const float w = 110.0f;
        tab_button[i] = UiRect{tab_x, tabs.y, w, tabs.h};
        tab_x += w + 4.0f;
    }

    // Distribute the parameter slots evenly across the panel.
    const float pad = 6.0f;
    const float usable = panel.w - 2.0f * pad;
    const float slot_w = usable / static_cast<float>(kSlots);
    for (int i = 0; i < kSlots; ++i) {
        slot[i] = UiRect{panel.x + pad + slot_w * static_cast<float>(i), panel.y + pad,
                         slot_w - 4.0f, panel.h - 2.0f * pad};
    }

    // Camera reset lives in the top-right of the plot.
    reset_view = UiRect{plot.x + plot.w - 92.0f, plot.y + 10.0f, 82.0f, 26.0f};

    // Piano: white keys split the keybed evenly, black keys are two thirds the
    // width and about 62% of the height, overlapping their neighbours.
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

    scale = std::clamp(height / 700.0f, 0.72f, 1.5f);
}

double ui_drag_to_normalised(double start_norm, float start_y, float current_y, float height)
{
    // A full sweep of the control area is a full parameter range, so the feel is
    // independent of window size.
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
    // Black keys sit on top, so test them first.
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
    // raylib key codes for the physical keys, mapped like a piano so the
    // instrument is playable on a normal PC keyboard:
    //   A W S E D F T G Y H U J K O L P  ->  C C# D D# E F F# G G# A A# B C D E
    switch (key_code) {
    case 65: return 0;   // A
    case 87: return 1;   // W
    case 83: return 2;   // S
    case 69: return 3;   // E
    case 68: return 4;   // D
    case 70: return 5;   // F
    case 84: return 6;   // T
    case 71: return 7;   // G
    case 89: return 8;   // Y
    case 72: return 9;   // H
    case 85: return 10;  // U
    case 74: return 11;  // J
    case 75: return 12;  // K
    case 79: return 13;  // O
    case 76: return 14;  // L
    case 80: return 15;  // P
    default: return -1;
    }
}

} // namespace bassel::gui
