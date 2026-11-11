#pragma once

#include "core/basicstructures.h"

#include <cstdarg>
#include <cstddef>

// Platform shim, not a conversion: stands in for the C runtime's wide
// formatted output (vswprintf 0x7CA858, swprintf 0x7CA564) on the game's
// 16-bit characters. Formats into `out`, at most `capacity` characters
// with the NUL (the originals are unbounded), and answers the number of
// characters written without the NUL. As in the Microsoft runtime a plain
// %s and %c take wide arguments (WideChar const *, a character), %hs, %S,
// %hc and %C narrow ones; %ls and %lc are wide. The integer conversions
// (d i u x X o), %p and %% are supported with flags, width and precision
// (also `*`), and the size prefixes h, l, ll and I64; floating-point
// conversions go through the host's formatter.
int Platform_Vswprintf(WideChar * out, std::size_t capacity, WideChar const * format, std::va_list args);
