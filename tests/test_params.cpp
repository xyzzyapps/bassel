// Parameter model tests: range mapping, text formatting and note naming.
#include "core/params.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>

using namespace bassel::core;

namespace {
int g_fails = 0;

void check(bool ok, const char *what, const char *detail = "")
{
    if (!ok) {
        ++g_fails;
        std::printf("  FAIL %s %s\n", what, detail);
    } else {
        std::printf("  ok   %s %s\n", what, detail);
    }
}
} // namespace

int main()
{
    std::printf("tables\n");
    for (int i = 0; i < kParamCount; ++i) {
        const ParamInfo *p = param_info(static_cast<ParamId>(i));
        check(p != nullptr, "param_info returns an entry");
        if (!p) continue;
        check(p->min < p->max, p->name);
        check(p->def >= p->min && p->def <= p->max, p->name);
        check(param_info_by_symbol(p->symbol) == p, "symbol lookup round-trips", p->symbol);
    }

    std::printf("normalised round-trip\n");
    for (int i = 0; i < kParamCount; ++i) {
        const auto id = static_cast<ParamId>(i);
        bool ok = true;
        for (int k = 0; k <= 20; ++k) {
            const double n = k / 20.0;
            const double v = param_from_normalised(id, n);
            const double back = param_to_normalised(id, v);
            if (std::fabs(back - n) > 1e-9) ok = false;
        }
        check(ok, "round-trip", param_info(id)->name);
    }

    std::printf("clamping\n");
    check(param_from_normalised(ParamId::Gain, -1.0) == param_info(ParamId::Gain)->min,
          "below-range clamps to min");
    check(param_from_normalised(ParamId::Gain, 2.0) == param_info(ParamId::Gain)->max,
          "above-range clamps to max");

    std::printf("text\n");
    {
        char buf[96];
        param_text(ParamId::Tune, 55.0, buf, sizeof(buf));
        check(std::strstr(buf, "A1") != nullptr, "55 Hz shows as A1", buf);
        check(std::strstr(buf, "55.0") != nullptr, "55 Hz shows the frequency", buf);

        param_text(ParamId::Decay, 2.2, buf, sizeof(buf));
        check(std::strstr(buf, "2.20") != nullptr, "decay shows seconds", buf);

        param_text(ParamId::Beater, 0.45, buf, sizeof(buf));
        check(std::strstr(buf, "45%") != nullptr, "beater shows percent", buf);

        param_text(ParamId::Gain, -3.0, buf, sizeof(buf));
        check(std::strstr(buf, "-3.0") != nullptr, "gain shows dB", buf);
    }

    std::printf("note names\n");
    {
        struct Case { double hz; const char *name; };
        const Case cases[] = {
            {440.0, "A4"},   {220.0, "A3"},   {110.0, "A2"},  {55.0, "A1"},
            {41.203, "E1"},  {82.407, "E2"},  {261.626, "C4"}, {30.868, "B0"},
            {440.0 * std::pow(2.0, 1.0 / 12.0), "A#4"},
        };
        for (const Case &c : cases) {
            char buf[16];
            hz_to_note_name(c.hz, buf, sizeof(buf));
            check(std::strcmp(buf, c.name) == 0, c.name, buf);
        }
    }

    std::printf("cents\n");
    {
        check(std::fabs(hz_to_cents_off(440.0)) < 1e-9, "A4 is 0 cents off");
        // Deliberately not 50 cents: that is exactly halfway between two
        // semitones, where the nearest-note mapping is ambiguous by definition.
        const double sharp = 440.0 * std::pow(2.0, 25.0 / 1200.0);
        check(std::fabs(hz_to_cents_off(sharp) - 25.0) < 0.01, "quarter-semitone up is +25 cents");
        const double flat = 440.0 * std::pow(2.0, -25.0 / 1200.0);
        check(std::fabs(hz_to_cents_off(flat) + 25.0) < 0.01, "quarter-semitone down is -25 cents");
    }

    std::printf("midi\n");
    {
        check(std::fabs(midi_note_to_hz(69.0) - 440.0) < 1e-9, "note 69 is 440 Hz");
        check(std::fabs(midi_note_to_hz(57.0) - 220.0) < 1e-9, "note 57 is 220 Hz");
        check(std::fabs(midi_note_to_hz(36.0) - 65.4064) < 1e-3, "note 36 is C2");
    }

    std::printf("\n%s (%d failures)\n", g_fails == 0 ? "ALL PASS" : "FAILURES", g_fails);
    return g_fails == 0 ? 0 : 1;
}
