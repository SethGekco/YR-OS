#pragma once

// Platform shim, not a conversion: the Win32 timeGetTime() the executable
// imports (WINMM, 0x7E1530). On Windows the real call (milliseconds since
// the system started); on the host milliseconds from a monotonic clock,
// wrapping at 2^32 like the original.
unsigned Platform_TimeGetTime();

// A test's clock: when set, Platform_TimeGetTime answers it instead.
extern unsigned (*TimeGetTimeHandler)();
