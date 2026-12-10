#include "gui/ui.hpp"

#include <algorithm>
#include <cstring>

namespace bassel::gui {
namespace {

constexpr int kWhiteSemitones[7] = {0, 2, 4, 5, 7, 9, 11};
constexpr int kSharpAfter[7] = {1, 3, -1, 6, 8, 10, -1};

}

void UiLayout::compute(float width, float height, const bool *visible)
{
    // Every fixed metric scales with the window, so a maximised window does not
    // leave a tiny piano and tab strip around a huge plot.
    scale = std::clamp(height / 700.0f, 0.68f, 1.5f);
    const float margin = 10.0f * scale;
    int shown = 0;
    for (int i = 0; i < kSlots; ++i)
        if (!visible || visible[i]) ++shown;
    if (shown < 1) shown = 1;
    const float keybed_h = std::clamp(height * 0.15f, 58.0f * scale, 96.0f * scale);
    // More parameters need more rows, and each row needs room for a label, a
    // slider track and a value at the current text scale. The panel grows to
    // fit them rather than squeezing the text.
    const int rows = (shown > 16) ? 3 : ((shown > 12) ? 2 : 1);
    const float needed = static_cast<float>(rows) * (30.0f * scale + 16.0f) +
                         static_cast<float>(rows + 1) * 6.0f;
    const float base_h = (rows == 3) ? std::clamp(height * 0.24f, 120.0f, 170.0f)
                                    : std::clamp(height * 0.17f, 84.0f, 120.0f);
    const float panel_h = std::max(base_h, std::min(needed, height * 0.45f));
    const float preset_h = 28.0f * scale;

    keybed = UiRect{margin, height - keybed_h - margin, width - 2.0f * margin, keybed_h};
    preset_bar = UiRect{margin, keybed.y - preset_h - margin, width - 2.0f * margin, preset_h};
    panel = UiRect{margin, preset_bar.y - panel_h - margin, width - 2.0f * margin, panel_h};

    const float tab_h = 26.0f * scale;
    tabs = UiRect{margin, margin, width - 2.0f * margin, tab_h};
    plot = UiRect{margin, tabs.y + tabs.h + 6.0f, width - 2.0f * margin,
                  std::max(40.0f, panel.y - tabs.y - tabs.h - 2.0f * margin - 6.0f)};

    float tab_x = tabs.x;
    for (int i = 0; i < kTabCount; ++i) {
        const float w = 110.0f * scale;
        tab_button[i] = UiRect{tab_x, tabs.y, w, tab_h};
        tab_x += w + 4.0f * scale;
    }

    const float pad = 6.0f * scale;
    const int per_row = (shown + rows - 1) / rows;
    const float usable = panel.w - 2.0f * pad;
    const float slot_w = usable / static_cast<float>(per_row);
    const float slot_h = (panel.h - static_cast<float>(rows + 1) * pad) / static_cast<float>(rows);
    int placed = 0;
    for (int i = 0; i < kSlots; ++i) {
        if (visible && !visible[i]) {
            slot[i] = UiRect{};
            continue;
        }
        const int row = placed / per_row;
        const int col = placed % per_row;
        slot[i] = UiRect{panel.x + pad + slot_w * static_cast<float>(col),
                         panel.y + pad + (slot_h + pad) * static_cast<float>(row), slot_w - 4.0f,
                         slot_h};
        ++placed;
    }

    reset_view = UiRect{plot.x + plot.w - 92.0f * scale, plot.y + 10.0f * scale, 82.0f * scale,
                        26.0f * scale};

    disc_toggle = UiRect{plot.x + plot.w - 150.0f * scale, plot.y + 4.0f * scale, 140.0f * scale,
                         20.0f * scale};
    scale_toggle = UiRect{plot.x + plot.w - 292.0f * scale, plot.y + 4.0f * scale,
                           138.0f * scale, 20.0f * scale};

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

}

int ui_layout_presets(UiLayout &layout, const char *const *names, int count, int capacity,
                      bool open)
{
    (void)names;
    if (count <= 0 || capacity <= 0) return 0;
    const int n = std::min(count, capacity);

    constexpr float kPad = 3.0f;
    const float field_w = std::clamp(layout.preset_bar.w * 0.32f, 150.0f, 280.0f);

    layout.preset_field = UiRect{layout.preset_bar.x + kPad,
                                 layout.preset_bar.y + kPad,
                                 field_w,
                                 layout.preset_bar.h - 2.0f * kPad};

    layout.preset_rows = n;

    if (!open) {
        layout.preset_row_h = 22.0f * layout.scale;
        layout.preset_list = UiRect{layout.preset_field.x, layout.preset_field.y, field_w, 0.0f};
        for (int i = 0; i < capacity; ++i) layout.preset_item[i] = UiRect{};
        return 0;
    }

    const float avail = std::max(24.0f, layout.preset_field.y - layout.plot.y - 4.0f);
    layout.preset_row_h = std::clamp(avail / static_cast<float>(n), 12.0f * layout.scale,
                                     22.0f * layout.scale);
    const float list_h = layout.preset_row_h * static_cast<float>(n);
    const float list_y = layout.preset_field.y - list_h - 2.0f;
    layout.preset_list = UiRect{layout.preset_field.x, list_y, field_w, list_h};

    for (int i = 0; i < n; ++i) {
        layout.preset_item[i] = UiRect{layout.preset_list.x,
                                       layout.preset_list.y + layout.preset_row_h * static_cast<float>(i),
                                       field_w, layout.preset_row_h};
    }
    return n;
}

bool ui_preset_field_at(const UiLayout &layout, float x, float y)
{
    return layout.preset_field.w > 0.0f && layout.preset_field.contains(x, y);
}

int ui_preset_at(const UiLayout &layout, int count, float x, float y)
{
    if (layout.preset_list.h <= 0.0f) return -1;
    const int n = std::min(count, kPresetCapacity);
    for (int i = 0; i < n; ++i)
        if (layout.preset_item[i].w > 0.0f && layout.preset_item[i].contains(x, y)) return i;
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
        if (layout.slot[i].w > 0.0f && layout.slot[i].contains(x, y)) return i;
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

}
