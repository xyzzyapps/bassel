// Immediate-mode widget geometry and hit testing. Kept raylib-free so it can be
// unit tested with synthetic input rather than a real window.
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

// A dropdown for the instrument presets. Replaces the button row: twelve buttons
// were cramped and clipped the long names, and the list will grow as more drums
// are modelled.
inline constexpr int kPresetCapacity = 32;

// On-screen piano. Two octaves starting at the drum's lowest useful note.
inline constexpr int kWhiteKeyCount = 15;  // C .. C over two octaves
inline constexpr int kOctavesShown = 2;
inline constexpr int kLowestNote = 24;     // C1

// Layout geometry for the whole editor, computed from the window size. Kept
// separate from drawing so hit tests and visuals cannot drift apart.
struct UiLayout {
    static constexpr int kSlots = static_cast<int>(core::ParamId::Count);

    UiRect plot;                 // the 3D viewport or 2D plot
    UiRect tabs;                 // tab strip above the plot
    UiRect tab_button[2];        // Membrane, Bessel
    UiRect panel;                // control strip in the middle
    UiRect preset_bar;           // instrument selector above the panel
    UiRect preset_field;         // the closed dropdown (always visible)
    UiRect preset_list;          // the open list, zero-height when closed
    UiRect preset_item[kPresetCapacity]; // one row per preset when open
    float preset_row_h = 0.0f;
    int preset_rows = 0;
    UiRect keybed;               // the piano along the bottom
    UiRect slot[kSlots];         // one per parameter, left to right
    UiRect reset_view;           // small "reset camera" button
    UiRect disc_toggle;          // "show sum / strongest mode" on the Bessel tab
    UiRect scale_toggle;         // "full shape / real level" for the radial curves
    UiRect white_key[kWhiteKeyCount];
    UiRect black_key[kWhiteKeyCount]; // .w == 0 when the slot has no black key
    float scale = 1.0f;

    void compute(float width, float height);
};

// Which control is under the pointer, and whether a drag is in progress.
struct UiState {
    int active_slot = -1;      // parameter being dragged, or -1
    int hover_slot = -1;
    double drag_start_norm = 0.0;
    float drag_start_y = 0.0f;
    bool reset_hovered = false;
    int hover_key = -1;       // MIDI note under the pointer, or -1
};

// Maps a vertical drag to a normalised value change. Sensitivity is in
// normalised units per pixel; up increases. Shared by the GUI and tests.
double ui_drag_to_normalised(double start_norm, float start_y, float current_y, float height);

// Hit test: returns the slot index under (x, y), or -1.
int ui_slot_at(const UiLayout &layout, float x, float y);

// MIDI note under (x, y) on the keybed, or -1. Black keys win over white ones
// because they are drawn on top.
int ui_key_at(const UiLayout &layout, float x, float y);

// MIDI note for the index-th white key.
int ui_white_key_note(int index);

// Semitone offset of the index-th white key from C.
int ui_white_key_semitone(int index);

// True when the index-th white-key position is followed by a black key, and the
// semitone offset of that black key.
bool ui_white_key_has_sharp(int index, int *sharp_semitone);

// Computer-keyboard mapping: the note offset from the current base note for a
// raylib key code, or -1 when the key is not part of the layout. The layout
// follows a piano: A W S E D F T G Y H U J K O L P.
int computer_key_offset(int key_code);

// Number of tabs in the view area.
inline constexpr int kTabCount = 2;
inline constexpr const char *kTabTitles[kTabCount] = {"Membrane", "Bessel"};

// Hit test for the tab strip: returns the tab index under (x, y), or -1.
int ui_tab_at(const UiLayout &layout, float x, float y);

// Lays out the preset dropdown. `open` controls whether the list has height.
// The list opens *upward* because the field sits directly above the piano, so a
// downward list would be clipped by the bottom of the window.
int ui_layout_presets(UiLayout &layout, const char *const *names, int count, int capacity,
                      bool open);

// Hit test for the closed dropdown field. Returns true when (x,y) is on it.
bool ui_preset_field_at(const UiLayout &layout, float x, float y);

// Hit test for the open list: returns the preset index under (x, y), or -1.
int ui_preset_at(const UiLayout &layout, int count, float x, float y);

} // namespace bassel::gui
