#pragma once

// Platform shim, not a conversion: RedrawWindow (0x7E142C), for the game
// window's code (wave 25a). There are no Windows windows on the host: the
// call goes to the handler a test installs; without one it answers what
// Windows answers for a window that does not exist (0), and records
// nothing.
// Wave 28b: on Windows (_WIN32), without a handler, each call is the real
// one with the executable's arguments; what is said below of no handler
// is the host's.
namespace Platform {

// RedrawWindow: redraws `rect` (a RECT; the whole client area for null) or
// `region` (an HRGN) of `window` as `flags` (RDW_*) ask.
int Redraw_Window(void * window, void const * rect, void * region, unsigned flags);
extern int (*RedrawWindowHandler)(void * window, void const * rect, void * region, unsigned flags);

} // namespace Platform
