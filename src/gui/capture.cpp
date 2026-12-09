#include <raylib.h>

int bassel_capture_frame_png(const char *path)
{
    if (!path || !IsWindowReady()) return 0;
    Image img = LoadImageFromScreen();
    if (!img.data) return 0;
    const int ok = ExportImage(img, path);
    UnloadImage(img);
    return ok;
}
