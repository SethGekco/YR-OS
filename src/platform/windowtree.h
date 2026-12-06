#pragma once

// Platform shim, not a conversion: GetParent and IsWindowVisible, which the
// owner-drawn dialog code calls through the import table (wave 14b,
// upper). There are no Windows windows on the host: each call goes to the
// handler a test installs; without one it answers what Windows answers for
// a window that does not exist (null / false).
// Wave 28b: on Windows (_WIN32), without a handler, each call is the real
// one with the executable's arguments; what is said below of no handler
// is the host's.
namespace Platform {

// GetParent (0x7E14EC): `window`'s parent (or owner) window; null without
// a handler.
void * Get_Parent(void * window);
extern void * (*ParentHandler)(void * window);

// IsWindowVisible (0x7E14E0): nonzero when `window` and its parents are
// shown; 0 without a handler.
int Is_Window_Visible(void * window);
extern int (*WindowVisibleHandler)(void * window);

} // namespace Platform
