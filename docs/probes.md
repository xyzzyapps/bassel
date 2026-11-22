# Feasibility probe results

Environment: Windows, `C:/msys64/ucrt64` (MinGW-w64 gcc 16.1.0), raylib 5.5.0
(`libraylib.a`), `libglfw3.a` (static GLFW 3.x), CLAP 1.x headers to be vendored.

## P0.1 Static linking of raylib

**Blocked then solved.** `libraylib.a` on MSYS2 is compiled against the *import
library* `libglfw3.dll.a`, so every GLFW call it makes is an indirect call through
the IAT slot `__imp_glfwXxx` (73 distinct symbols). Linking against the static
`libglfw3.a` cannot satisfy those IAT slots, and the failure is reported only as
`collect2.exe: error: ld returned 5 exit status` with no diagnostic, because the
UCRT build of `collect2` crashes while formatting the error.

Verified: linking with `-lglfw3` (import lib) succeeds but makes `glfw3.dll` a
hard runtime dependency, which violates the "self-contained CLAP plugin" rule.

Solution: a generated shim translation unit that defines all 73
`__imp_glfwXxx` data symbols as pointers to the real static GLFW functions:

```c
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>
void *__imp_glfwCreateWindow = (void *)glfwCreateWindow;   // x73
```

Result: `link=0`, and the binary imports only `GDI32`, `KERNEL32`,
`USER32`, `SHELL32`, `WINMM` and the UCRT api-set DLLs. No `glfw3.dll`.
The shim must be generated at configure time from `nm` output so it stays in
sync if raylib is upgraded. Note `glfwGetWin32Window` needs
`GLFW_EXPOSE_NATIVE_WIN32` + `glfw3native.h`.

## P0.2 Embedding raylib in a host window

Works. `InitWindow` with `FLAG_WINDOW_HIDDEN`, then
`SetParent(GetWindowHandle(), host)`, strip `WS_POPUP | WS_CAPTION |
WS_THICKFRAME | WS_DLGFRAME | WS_BORDER | WS_SYSMENU`, add `WS_CHILD`.

Measured with a real parent window, pumping messages between frames:

```
embed: child=...0AD2 parent_now=...0AD2 style=0x56030000
client=600x420  window=600x420  valid=1
after-resize client=400x300  render=400x300
```

`GetRenderWidth/Height` follow `SetWindowPos`, so the GL viewport tracks host
resizes. 200 frames ran with no GLFW or GL errors.

## P0.3 raylib / windows.h header collision

Both declare `Rectangle`, `CloseWindow`, `ShowCursor`, and `DrawText` collides
with `DrawTextA`. They cannot share a translation unit. Enforced by
architecture: `gui/w32_host.c` includes `windows.h` only, `gui/render.c` and
friends include `raylib.h` only, and the two communicate through a small
`gui/platform.h` of opaque `void *` handles.

## P0.4 Screenshot capture

`TakeScreenshot` fails silently (returns void, no file, no log). `LoadImageFromScreen`
+ `ExportImage` works and gives exact pixels (`px0=f5f5f5ff`, centre
`px_c=7896ebff`). All screenshot paths in tests/tools must use the latter.

## P0.5 Process-global constraint (accepted)

raylib keeps window/context/font/batch state in file-scope statics. One GUI per
processed confirmed as a design constraint: the plugin takes a process-wide
mutex; a second instance that requests a GUI reports "no GUI" and the host logs
one warning. DSP is unaffected.

## Consequence for the build

CMake must generate `shim_glfw_iat.c` at configure time, and add it to the
plugin and standalone targets. Toolchain: MinGW-w64 UCRT gcc, C11, no
`-static` (it breaks against the MSYS2 raylib; the runtime only needs UCRT
api-sets, which every supported Windows 10+ has).