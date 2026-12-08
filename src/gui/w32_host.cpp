#include "gui/platform.hpp"

// The only translation unit allowed to include windows.h in the GUI layer.
#include <windows.h>

#include <cstdio>
#include <cstring>

namespace bassel::gui::platform {
namespace {

struct HostWindowImpl {
    HWND hwnd = nullptr;
    bool owned = false;
};

// Convert the opaque handle to the real struct.
HostWindowImpl *impl(HostWindow *w) { return reinterpret_cast<HostWindowImpl *>(w); }

const char *kFloatingClass = "BasselFloatingWindow";

LRESULT CALLBACK floating_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CLOSE:
        // Hiding rather than destroying keeps the HWND valid for a reopen.
        ShowWindow(hwnd, SW_HIDE);
        return 0;
    case WM_ERASEBKGND:
        return 1; // the GL surface paints everything
    default:
        break;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

void register_floating_class()
{
    static bool registered = false;
    if (registered) return;
    WNDCLASSEXA wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = floating_proc;
    wc.hInstance = GetModuleHandleA(nullptr);
    wc.hCursor = LoadCursorA(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kFloatingClass;
    RegisterClassExA(&wc);
    registered = true;
}

} // namespace

HostWindow *adopt_parent(void *hwnd)
{
    if (!hwnd) return nullptr;
    auto *w = new HostWindowImpl{};
    w->hwnd = static_cast<HWND>(hwnd);
    w->owned = false;
    return reinterpret_cast<HostWindow *>(w);
}

HostWindow *create_top_level(const char *title, int width, int height)
{
    register_floating_class();
    HWND hwnd = CreateWindowExA(WS_EX_APPWINDOW, kFloatingClass, title ? title : "bassel",
                                WS_OVERLAPPEDWINDOW | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT,
                                width, height, nullptr, nullptr, GetModuleHandleA(nullptr), nullptr);
    if (!hwnd) return nullptr;
    auto *w = new HostWindowImpl{};
    w->hwnd = hwnd;
    w->owned = true;
    return reinterpret_cast<HostWindow *>(w);
}

bool embed_child(HostWindow *parent, void *raylib_window, int x, int y, int w, int h)
{
    if (!parent || !raylib_window) return false;
    HWND child = static_cast<HWND>(raylib_window);
    HWND host = impl(parent)->hwnd;
    if (!host) return false;

    if (!SetParent(child, host)) return false;

    LONG style = GetWindowLongA(child, GWL_STYLE);
    style &= ~(WS_POPUP | WS_CAPTION | WS_THICKFRAME | WS_DLGFRAME | WS_BORDER | WS_SYSMENU |
               WS_MINIMIZEBOX | WS_MAXIMIZEBOX);
    style |= WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS;
    SetWindowLongA(child, GWL_STYLE, style);

    SetWindowPos(child, HWND_TOP, x, y, w, h,
                 SWP_NOACTIVATE | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    return true;
}

void set_child_rect(void *raylib_window, int x, int y, int w, int h)
{
    if (!raylib_window) return;
    HWND child = static_cast<HWND>(raylib_window);
    if (!IsWindow(child)) return;
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    SetWindowPos(child, HWND_TOP, x, y, w, h, SWP_NOACTIVATE);
}

void client_size(HostWindow *w, int *out_w, int *out_h)
{
    if (out_w) *out_w = 0;
    if (out_h) *out_h = 0;
    if (!w) return;
    RECT r{};
    if (!GetClientRect(impl(w)->hwnd, &r)) return;
    if (out_w) *out_w = r.right - r.left;
    if (out_h) *out_h = r.bottom - r.top;
}

void pump_messages()
{
    MSG msg;
    while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
}

bool host_alive(HostWindow *w)
{
    if (!w) return false;
    HWND h = impl(w)->hwnd;
    return h && IsWindow(h) && IsWindowVisible(h);
}

void destroy(HostWindow *w)
{
    if (!w) return;
    auto *i = impl(w);
    if (i->owned && i->hwnd && IsWindow(i->hwnd)) DestroyWindow(i->hwnd);
    i->hwnd = nullptr;
    delete i;
}

void set_resizable(void *raylib_window, bool resizable)
{
    if (!raylib_window) return;
    HWND h = static_cast<HWND>(raylib_window);
    LONG style = GetWindowLongA(h, GWL_STYLE);
    if (resizable)
        style |= WS_THICKFRAME;
    else
        style &= ~WS_THICKFRAME;
    SetWindowLongA(h, GWL_STYLE, style);
    SetWindowPos(h, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
}

void set_visible(void *raylib_window, bool visible)
{
    if (!raylib_window) return;
    ShowWindow(static_cast<HWND>(raylib_window), visible ? SW_SHOW : SW_HIDE);
}

} // namespace bassel::gui::platform
