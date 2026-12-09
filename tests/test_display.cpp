#include "gui/display.hpp"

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
constexpr float kDt = 1.0f / 60.0f;
}

int main()
{
    std::printf("blend targets\n");
    {
        DisplayBlend b;
        for (int i = 0; i < 200; ++i) b.update(0.5f, kDt);
        check(b.live > 0.99f, "loud energy is fully live", b.live);

        DisplayBlend c;
        for (int i = 0; i < 400; ++i) c.update(0.0f, kDt);
        check(c.live < 0.01f, "silence is fully idle", c.live);
    }

    std::printf("hysteresis band\n");
    {
        DisplayBlend b;
        const float mid = 0.5f * (kLiveEnergyHigh + kLiveEnergyLow);
        for (int i = 0; i < 400; ++i) b.update(mid, kDt);
        check(b.live > 0.2f && b.live < 0.8f, "mid-band energy is a partial blend", b.live);

        DisplayBlend hi;
        for (int i = 0; i < 400; ++i) hi.update(kLiveEnergyHigh * 0.999f, kDt);
        check(hi.live > b.live, "higher energy blends further toward live", hi.live - b.live);
    }

    std::printf("no snapping\n");
    {
        DisplayBlend b;
        b.update(1.0f, kDt);
        check(b.live < 0.5f, "one frame moves only part way", b.live);

        for (int i = 0; i < 60; ++i) b.update(1.0f, kDt);
        check(b.live > 0.95f, "settles within one second", b.live);
    }

    std::printf("degenerate input\n");
    {
        DisplayBlend b;
        b.update(-1.0f, kDt);
        check(std::isfinite(b.live), "negative energy is handled", b.live);
        b.update(1e9f, kDt);
        check(b.live <= 1.0f, "huge energy stays clamped", b.live);
        b.update(0.5f, 0.0f);
        check(std::isfinite(b.live), "zero timestep is safe", b.live);
    }

    std::printf("\n%s (%d failures)\n", g_fails == 0 ? "ALL PASS" : "FAILURES", g_fails);
    return g_fails == 0 ? 0 : 1;
}
