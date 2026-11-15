#pragma once

// Platform shims, not conversions: stand in for the Win32 calls the
// owner-drawn dialog code imports that no platform shim covers yet (wave
// 17a, shell pass). MERGE: kept with the dialog code until the platform
// shims take them.
namespace Platform {

// GetTickCount (0x7E1138): milliseconds from a monotonic clock, wrapping
// at 2^32 like the original; a test installs TickCountHandler to answer
// instead.
unsigned Get_Tick_Count();
extern unsigned (*TickCountHandler)();

// IsWindowEnabled (0x7E14E8): nonzero when `window` takes input. There is
// no window here: the handler a test installs answers; without one every
// window is enabled (1).
int Is_Window_Enabled(void * window);
extern int (*WindowEnabledHandler)(void * window);

// ValidateRect (0x7E1478): takes `rect` (null: the whole client area) of
// `window` out of its update region; nonzero on success. There is no
// window here: the handler a test installs answers; without one it is 1.
int Validate_Rect(void * window, void const * rect);
extern int (*ValidateRectHandler)(void * window, void const * rect);

// GetClassNameA (0x7E14DC): `window`'s class name into `buffer` (at most
// `size` bytes with the terminator); the length copied, 0 on failure.
// There is no window here: the handler a test installs answers; without
// one 0 and an empty name (for a buffer of at least a byte).
int Get_Class_Name(void * window, char * buffer, int size);
extern int (*ClassNameHandler)(void * window, char * buffer, int size);

} // namespace Platform
