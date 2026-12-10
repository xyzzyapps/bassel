#pragma once

#include "core/params.hpp"

namespace bassel::gui {

struct UiRect {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;

    bool contains(float px, float py) const
    {
        return px >= x && py >= y && px < x + w && py < y + h;
    }
};

inline constexpr int kPresetCapacity = 32;

inline constexpr int kWhiteKeyCount = 15;
inline constexpr int kOctavesShown = 2;
inline constexpr int kLowestNote = 24;

struct UiLayout {
    static constexpr int kSlots = static_cast<int>(core::ParamId::Count);

    UiRect plot;
    UiRect tabs;
    UiRect tab_button[2];
    UiRect panel;
    UiRect preset_bar;
    UiRect preset_field;
    UiRect preset_list;
    UiRect preset_item[kPresetCapacity];
    float preset_row_h = 0.0f;
    int preset_rows = 0;
    UiRect keybed;
    UiRect slot[kSlots];
    UiRect reset_view;
    UiRect disc_toggle;
    UiRect scale_toggle;
    UiRect white_key[kWhiteKeyCount];
    UiRect black_key[kWhiteKeyCount];
    float scale = 1.0f;

    // `visible` may be null (all slots). Hidden slots get a zero rectangle.
    void compute(float width, float height, const bool *visible = nullptr);
};

struct UiState {
    int active_slot = -1;
    int hover_slot = -1;
    double drag_start_norm = 0.0;
    float drag_start_y = 0.0f;
    bool reset_hovered = false;
    int hover_key = -1;
};

double ui_drag_to_normalised(double start_norm, float start_y, float current_y, float height);

int ui_slot_at(const UiLayout &layout, float x, float y);

int ui_key_at(const UiLayout &layout, float x, float y);

int ui_white_key_note(int index);

int ui_white_key_semitone(int index);

bool ui_white_key_has_sharp(int index, int *sharp_semitone);

int computer_key_offset(int key_code);

inline constexpr int kTabCount = 2;
inline constexpr const char *kTabTitles[kTabCount] = {"Membrane", "Bessel"};

int ui_tab_at(const UiLayout &layout, float x, float y);

int ui_layout_presets(UiLayout &layout, const char *const *names, int count, int capacity,
                      bool open);

bool ui_preset_field_at(const UiLayout &layout, float x, float y);

int ui_preset_at(const UiLayout &layout, int count, float x, float y);

}
