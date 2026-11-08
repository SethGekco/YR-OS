#pragma once

#include "core/basicstructures.h"

// Conversions between the game's 8-bit and 16-bit strings. All four widen or
// narrow one code unit at a time (no code page); converted from gamemd
// 0x735060 / 0x735090 / 0x7350C0 / 0x735120. The YRpp name WideToCharString
// is attested at 0x735090; the others are named to match.

// Widens up to `capacity` characters of `text` into `buffer` and terminates
// it; `capacity` -1 means no limit. The terminator lands at buffer[capacity]
// when the text is long enough, so the buffer needs capacity + 1 units.
void CharToWideString(WideChar * buffer, char const * text, int capacity);

// Narrows up to `capacity` characters of `text` into `buffer`, as above.
void WideToCharString(char * buffer, WideChar const * text, int capacity);

// Narrows `text` into one of eight rotating static buffers of 1,024 bytes
// (truncating) and returns it; null for null. (?) The name is by behavior.
char * WideToCharRing(WideChar const * text);

// Widens `text` into one of eight rotating static buffers of 1,024 units
// (truncating) and returns it; null for null. (?) The name is by behavior.
WideChar * CharToWideRing(char const * text);
