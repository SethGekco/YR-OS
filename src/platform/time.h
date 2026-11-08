#pragma once

// Platform shim, not a conversion: stands in for the Win32 timeGetTime() the
// executable imports. Milliseconds from a monotonic clock, wrapping at 2^32
// like the original.
unsigned Platform_TimeGetTime();
