// raylib-only translation unit for tools. Kept separate because raylib.h and
// windows.h cannot coexist (see docs/probes.md).
#include <raylib.h>

// Captures the current framebuffer to a PNG. TakeScreenshot is broken in this
// raylib build, so read the framebuffer and export it explicitly.
int bassel_capture_frame_png(const char *path)
{
    if (!path || !IsWindowReady()) return 0;
    Image img = LoadImageFromScreen();
    if (!img.data) return 0;
    // LoadImageFromScreen already returns rows top-down, which is what PNG
    // wants, so no flip is needed here (probe P0.4 confirmed the orientation).
    const int ok = ExportImage(img, path);
    UnloadImage(img);
    return ok;
}
