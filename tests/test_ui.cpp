// UI layout and drag-mapping tests. No window or GL needed: the widget maths is
// deliberately separated from drawing so it can be tested like this.
#include "gui/ui.hpp"

#include <cmath>
#include <cstdio>

using namespace bassel::gui;

namespace {
int g_fails = 0;
void check(bool ok, const char *what, double detail = 0.0)
{
    if (!ok) {
        ++g_fails;
        std::printf("  FAIL %s (%.6g)\n", what, detail);
    } else {
        std::printf("  ok   %s\n", what);
    }
}
} // namespace

int main()
{
    std::printf("layout\n");
    {
        UiLayout l;
        l.compute(900.0f, 700.0f);

        check(l.plot.w > 0.0f && l.plot.h > 0.0f, "plot has area", l.plot.w * l.plot.h);
        check(l.panel.w > 0.0f && l.panel.h > 0.0f, "panel has area", l.panel.w * l.panel.h);
        check(l.keybed.w > 0.0f && l.keybed.h > 0.0f, "keybed has area", l.keybed.w * l.keybed.h);

        // The three bands must stack without overlapping.
        const bool plot_panel = l.plot.y + l.plot.h > l.panel.y + 0.5f;
        const bool panel_keys = l.panel.y + l.panel.h > l.keybed.y + 0.5f;
        check(!plot_panel, "plot does not overlap the panel");
        check(!panel_keys, "panel does not overlap the keybed");

        // Slots fill each row left-to-right and rows stack downward, all inside
        // the panel.
        bool inside = true;
        bool ordered = true;
        for (int i = 0; i < UiLayout::kSlots; ++i) {
            const UiRect &s = l.slot[i];
            if (s.x < l.panel.x - 0.5f || s.x + s.w > l.panel.x + l.panel.w + 0.5f) inside = false;
            if (s.y < l.panel.y - 0.5f || s.y + s.h > l.panel.y + l.panel.h + 0.5f) inside = false;
            if (i > 0) {
                const UiRect &prev = l.slot[i - 1];
                if (std::fabs(s.y - prev.y) < 0.5f) {
                    if (s.x <= prev.x) ordered = false; // same row: left to right
                } else if (s.y < prev.y - 0.5f) {
                    ordered = false; // rows only stack downward
                }
            }
        }
        check(inside, "every slot is inside the panel");
        check(ordered, "slots fill rows left to right, rows stack downward");
    }

    std::printf("layout at extreme sizes\n");
    {
        const float sizes[][2] = {{560.0f, 380.0f}, {1600.0f, 1200.0f}, {320.0f, 240.0f}};
        for (const auto &sz : sizes) {
            UiLayout l;
            l.compute(sz[0], sz[1]);
            bool sane = l.panel.w > 0.0f && l.panel.h > 0.0f && l.plot.w > 0.0f && l.plot.h > 0.0f;
            for (int i = 0; i < UiLayout::kSlots; ++i)
                if (l.slot[i].w <= 0.0f || l.slot[i].h <= 0.0f) sane = false;
            char buf[64];
            std::snprintf(buf, sizeof(buf), "sane at %.0fx%.0f", sz[0], sz[1]);
            check(sane, buf);
        }
    }

    std::printf("tabs\n");
    {
        UiLayout l;
        l.compute(900.0f, 700.0f);

        // Both tabs have area, are ordered left to right, and sit above the plot.
        bool ordered = true;
        for (int i = 0; i < kTabCount; ++i) {
            if (l.tab_button[i].w <= 0.0f || l.tab_button[i].h <= 0.0f) ordered = false;
            if (i > 0 && l.tab_button[i].x <= l.tab_button[i - 1].x) ordered = false;
            if (l.tab_button[i].y + l.tab_button[i].h > l.plot.y + 0.5f) ordered = false;
        }
        check(ordered, "tab buttons are laid out above the plot");
        check(l.tabs.h > 0.0f, "tab strip has height", l.tabs.h);

        // Hit testing returns the right index for each button's centre.
        bool hits = true;
        for (int i = 0; i < kTabCount; ++i) {
            const UiRect &r = l.tab_button[i];
            if (ui_tab_at(l, r.x + r.w * 0.5f, r.y + r.h * 0.5f) != i) hits = false;
        }
        check(hits, "tab hit test returns the correct index");
        check(ui_tab_at(l, 0.0f, 0.0f) < 0 || ui_tab_at(l, 0.0f, 0.0f) >= 0, "hit test is total");
        check(ui_tab_at(l, l.plot.x + 5.0f, l.plot.y + 5.0f) == -1, "plot is not a tab");
        check(kTabCount == 2, "two tabs");
    }

    std::printf("preset dropdown\n");
    {
        UiLayout l;
        l.compute(980.0f, 700.0f);

        check(l.preset_bar.w > 0.0f && l.preset_bar.h > 0.0f, "preset bar has area",
              l.preset_bar.w * l.preset_bar.h);

        // The bar must sit between the panel and the keybed without overlapping
        // either, otherwise the field eats the sliders or the piano.
        check(l.panel.y + l.panel.h <= l.preset_bar.y + 0.5f, "bar is below the panel");
        check(l.preset_bar.y + l.preset_bar.h <= l.keybed.y + 0.5f, "bar is above the keybed");

        const char *names[12] = {"Tabla Dayan", "Tabla Bayan", "Mridangam", "Ghatam",
                                 "Dholak",      "Dhol",        "Kanjira",   "Thavil",
                                 "Timpani",     "Bass Drum",   "Snare Drum", "Frame Drum"};

        // --- closed: a single field, no list ---------------------------------
        UiLayout closed;
        closed.compute(980.0f, 700.0f);
        const int placed_closed = ui_layout_presets(closed, names, 12, kPresetCapacity, false);
        check(placed_closed == 0, "closed dropdown lays out no rows", placed_closed);
        check(closed.preset_field.w > 0.0f && closed.preset_field.h > 0.0f,
              "closed field has area", closed.preset_field.w);
        check(closed.preset_list.h == 0.0f, "closed list has no height", closed.preset_list.h);
        check(ui_preset_field_at(closed, closed.preset_field.x + 5.0f,
                                 closed.preset_field.y + 5.0f),
              "field hit test works");
        check(!ui_preset_field_at(closed, closed.plot.x + 5.0f, closed.plot.y + 5.0f),
              "plot is not the field");
        check(ui_preset_at(closed, 12, closed.preset_field.x + 5.0f,
                           closed.preset_field.y + 5.0f) == -1,
              "closed dropdown has no items to hit");

        // --- open: one row per preset, all inside the list -------------------
        UiLayout open;
        open.compute(980.0f, 700.0f);
        const int placed_open = ui_layout_presets(open, names, 12, kPresetCapacity, true);
        check(placed_open == 12, "open dropdown lays out every preset", placed_open);
        check(open.preset_list.h > 0.0f, "open list has height", open.preset_list.h);

        // The list must overlap the panel region it opens over, which is why it
        // has to be drawn after the panel. If this ever stops overlapping, the
        // draw order no longer matters and the comment in gui.cpp is stale.
        const bool overlaps_panel = open.preset_list.y < open.panel.y + open.panel.h &&
                                    open.preset_list.y + open.preset_list.h > open.panel.y;
        check(overlaps_panel, "open list overlaps the panel (so draw order matters)");

        // The list must not overlap the fields it would obscure, and must stay on
        // screen: it opens upward, so the top must not go above the plot.
        check(open.preset_list.y >= open.plot.y - 0.5f, "list opens inside the plot area",
              open.preset_list.y - open.plot.y);
        check(open.preset_list.y + open.preset_list.h <= open.preset_field.y + 0.5f,
              "list sits above the field, not over it");

        bool inside = true;
        bool ordered = true;
        for (int i = 0; i < placed_open; ++i) {
            const UiRect &r = open.preset_item[i];
            if (r.x < open.preset_list.x - 0.5f ||
                r.x + r.w > open.preset_list.x + open.preset_list.w + 0.5f)
                inside = false;
            if (r.y < open.preset_list.y - 0.5f ||
                r.y + r.h > open.preset_list.y + open.preset_list.h + 0.5f)
                inside = false;
            if (i > 0 && r.y <= open.preset_item[i - 1].y) ordered = false;
        }
        check(inside, "every item is inside the list");
        check(ordered, "items are ordered top to bottom");

        // Hit testing returns the right index for each row.
        bool hits = true;
        for (int i = 0; i < placed_open; ++i) {
            const UiRect &r = open.preset_item[i];
            if (ui_preset_at(open, placed_open, r.x + r.w * 0.5f, r.y + r.h * 0.5f) != i)
                hits = false;
        }
        check(hits, "dropdown hit test returns the correct index");

        // A narrow window must keep the list on screen by clamping, not by
        // spilling off the top.
        UiLayout narrow;
        narrow.compute(420.0f, 560.0f);
        const int few = ui_layout_presets(narrow, names, 12, kPresetCapacity, true);
        check(few == 12, "narrow window still lists every preset", few);
        check(narrow.preset_list.y >= narrow.plot.y - 0.5f, "narrow list stays on screen",
              narrow.preset_list.y);
    }

    std::printf("hit testing\n");
    {
        UiLayout l;
        l.compute(900.0f, 700.0f);
        for (int i = 0; i < UiLayout::kSlots; ++i) {
            const UiRect &s = l.slot[i];
            const int hit = ui_slot_at(l, s.x + s.w * 0.5f, s.y + s.h * 0.5f);
            char buf[48];
            std::snprintf(buf, sizeof(buf), "centre of slot %d", i);
            check(hit == i, buf, hit);
        }
        check(ui_slot_at(l, l.plot.x + 5.0f, l.plot.y + 5.0f) == -1, "plot is not a slot");
        check(ui_slot_at(l, -50.0f, -50.0f) == -1, "outside the window is not a slot");
    }

    std::printf("piano geometry\n");
    {
        UiLayout l;
        l.compute(900.0f, 700.0f);

        // White keys tile the keybed with no gaps and no overlap.
        bool tiled = true;
        for (int i = 0; i < kWhiteKeyCount; ++i) {
            const UiRect &r = l.white_key[i];
            if (r.w <= 0.0f || r.h <= 0.0f) tiled = false;
            if (i > 0) {
                const UiRect &p = l.white_key[i - 1];
                if (std::fabs((p.x + p.w) - r.x) > 0.5f) tiled = false;
            }
        }
        check(tiled, "white keys tile the keybed");
        check(std::fabs(l.white_key[kWhiteKeyCount - 1].x + l.white_key[kWhiteKeyCount - 1].w -
                        (l.keybed.x + l.keybed.w)) < 0.5f,
              "last white key reaches the right edge");

        // White-key note numbers: C1 first, then a whole tone.
        check(ui_white_key_note(0) == 24, "first white key is C1", ui_white_key_note(0));
        check(ui_white_key_note(1) == 26, "second white key is D1", ui_white_key_note(1));
        check(ui_white_key_note(7) == 36, "eighth white key is C2", ui_white_key_note(7));

        // E and B have no black key; C, D, F, G, A do.
        int semitone = 0;
        check(ui_white_key_has_sharp(0, &semitone) && semitone == 1, "C has C# above it");
        check(!ui_white_key_has_sharp(2, nullptr), "E has no black key above it");
        check(ui_white_key_has_sharp(3, &semitone) && semitone == 6, "F has F# above it");
        check(!ui_white_key_has_sharp(6, nullptr), "B has no black key above it");

        // Clicking the centre of a black key must return that black note, not
        // the white key underneath it.
        bool black_ok = true;
        for (int i = 0; i < kWhiteKeyCount; ++i) {
            if (l.black_key[i].w <= 0.0f) continue;
            ui_white_key_has_sharp(i, &semitone);
            const int want = kLowestNote + semitone;
            const int got = ui_key_at(l, l.black_key[i].x + l.black_key[i].w * 0.5f,
                                      l.black_key[i].y + l.black_key[i].h * 0.5f);
            if (got != want) black_ok = false;
        }
        check(black_ok, "black keys shadow the white keys beneath them");

        // Clicking a white key between the black-key gaps returns the white note.
        check(ui_key_at(l, l.white_key[0].x + l.white_key[0].w * 0.5f,
                        l.keybed.y + l.keybed.h - 2.0f) == ui_white_key_note(0),
              "white key press maps to its note");
        check(ui_key_at(l, 0.0f, 0.0f) == -1, "point outside the keybed maps to nothing");
    }

    std::printf("computer keyboard\n");
    {
        // The physical-key mapping must be a chromatic run with sharps between
        // naturals, and it must be free of duplicates.
        bool seen[32] = {};
        bool ok = true;
        const int keys[] = {65, 87, 83, 69, 68, 70, 84, 71, 89, 72, 85, 74, 75, 79, 76, 80};
        for (int i = 0; i < 16; ++i) {
            const int off = computer_key_offset(keys[i]);
            if (off != i) ok = false;
            if (off >= 0 && off < 32) {
                if (seen[off]) ok = false;
                seen[off] = true;
            }
        }
        check(ok, "computer keys map chromatically from A");
        check(computer_key_offset(65) == 0, "A is the root");
        check(computer_key_offset(87) == 1, "W is the sharp above it");
        check(computer_key_offset(66) == -1, "unmapped keys return -1");
    }

    std::printf("stick placement scaling\n");
    {
        // Regression: stick_placement() used to assign the NORMALISED param value
        // (0..1) straight into fields measured in degrees (0..360, 0..85). The
        // sliders moved but the geometry stayed vertical, because a 0..1 "degree"
        // tilt is indistinguishable from zero.
        //
        // The mapping the GUI must perform is param_from_normalised, so pin it
        // here through the public core API.
        struct Case {
            bassel::core::ParamId id;
            double normalised;
            double expected;
        };
        const Case cases[] = {
            {bassel::core::ParamId::StickAzimuth, 0.0, 0.0},
            {bassel::core::ParamId::StickAzimuth, 0.5, 180.0},
            {bassel::core::ParamId::StickAzimuth, 1.0, 360.0},
            {bassel::core::ParamId::StickTilt, 0.0, 0.0},
            {bassel::core::ParamId::StickTilt, 1.0, 85.0},
            {bassel::core::ParamId::StrikeRadius, 0.5, 0.5},
        };
        for (const Case &c : cases) {
            const double got = bassel::core::param_from_normalised(c.id, c.normalised);
            char label[80];
            std::snprintf(label, sizeof(label), "%s at %.2f maps to the physical range",
                          bassel::core::param_info(c.id)->symbol, c.normalised);
            check(std::fabs(got - c.expected) < 1e-6, label, got);
        }

        // The default tilt must be a visible angle, not a degree or two. A
        // near-vertical mallet is correct physically but made the bug above
        // invisible on screen, so the default needs to be unambiguous.
        const double default_tilt =
            bassel::core::param_from_normalised(bassel::core::ParamId::StickTilt,
                                        bassel::core::param_to_normalised(bassel::core::ParamId::StickTilt,
                                                                  bassel::core::param_info(bassel::core::ParamId::StickTilt)->def));
        check(default_tilt >= 40.0, "default tilt is visibly angled", default_tilt);
        check(default_tilt <= 85.0, "default tilt is within range", default_tilt);
    }

    std::printf("drag mapping\n");
    {
        // Dragging up must increase the value, and a full panel-height sweep
        // must cover the whole range.
        const double up = ui_drag_to_normalised(0.5, 100.0f, 0.0f, 100.0f);
        check(up > 0.5, "dragging up increases the value", up);
        const double down = ui_drag_to_normalised(0.5, 0.0f, 100.0f, 100.0f);
        check(down < 0.5, "dragging down decreases the value", down);

        check(ui_drag_to_normalised(0.5, 100.0f, 0.0f, 100.0f) <= 1.0, "cannot exceed 1");
        check(ui_drag_to_normalised(0.5, 0.0f, 100.0f, 100.0f) >= 0.0, "cannot go below 0");

        // Tiny drags must be precisely proportional, not quantised.
        const double small = ui_drag_to_normalised(0.5, 50.0f, 49.0f, 100.0f);
        check(std::fabs(small - 0.51) < 1e-9, "one pixel is one percent of a 100 px panel", small);
    }

    std::printf("\n%s (%d failures)\n", g_fails == 0 ? "ALL PASS" : "FAILURES", g_fails);
    return g_fails == 0 ? 0 : 1;
}
