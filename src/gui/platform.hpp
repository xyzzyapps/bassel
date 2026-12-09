#pragma once

namespace bassel::gui::platform {

struct HostWindow;

HostWindow *adopt_parent(void *hwnd);

HostWindow *create_top_level(const char *title, int width, int height);

bool embed_child(HostWindow *parent, void *raylib_window, int x, int y, int w, int h);

void set_child_rect(void *raylib_window, int x, int y, int w, int h);

void client_size(HostWindow *w, int *out_w, int *out_h);

void pump_messages();

bool host_alive(HostWindow *w);

void destroy(HostWindow *w);

void set_resizable(void *raylib_window, bool resizable);

void set_visible(void *raylib_window, bool visible);

}
