// Opaque boundary between the Win32 world and the raylib world.
//
// raylib.h and windows.h cannot be included in the same translation unit: both
// declare Rectangle, CloseWindow and ShowCursor, and DrawText collides with
// DrawTextA. Every function here therefore deals only in void* and plain
// integers, and the implementations live in separate .cpp files.
#pragma once

namespace bassel::gui::platform {

// A native window we can parent a raylib window into.
struct HostWindow;

// Adopts an existing HWND (owned by the DAW) as our embedding target.
// Does not take ownership: destroy() will not close the parent.
HostWindow *adopt_parent(void *hwnd);

// Creates our own top-level window for floating mode / the standalone tool.
// We own it and destroy() closes it.
HostWindow *create_top_level(const char *title, int width, int height);

// Turns a raylib window handle into a borderless child of `parent` and shows it.
bool embed_child(HostWindow *parent, void *raylib_window, int x, int y, int w, int h);

// Repositions the embedded child (or resizes a top-level window).
void set_child_rect(void *raylib_window, int x, int y, int w, int h);

// Client size of the host area, so the GUI can lay itself out.
void client_size(HostWindow *w, int *out_w, int *out_h);

// Pumps the Win32 message queue for our own windows. The DAW pumps its own
// messages; a floating window needs this to stay responsive.
void pump_messages();

// True while the host window still exists. The GUI stops drawing when the DAW
// has closed the plugin window.
bool host_alive(HostWindow *w);

// Releases a HostWindow. Destroys the window only if we created it.
void destroy(HostWindow *w);

// Drag-resize notification for floating mode.
void set_resizable(void *raylib_window, bool resizable);

// Shows or hides a top-level window without touching its GL context.
void set_visible(void *raylib_window, bool visible);

} // namespace bassel::gui::platform
