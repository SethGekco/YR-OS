#pragma once

#include "core/basicstructures.h"

// Strips leading and trailing whitespace (any byte <= 0x20) from `text` in
// place. Game utility, not the C runtime; YRpp lists it as CRT::strtrim.
// Converted from gamemd 0x727CF0.
void strtrim(char * text);

// The same for a 16-bit string (any unit <= 0x20 is whitespace), with the
// same trailing-trim quirk. YRpp lists it as CRT::wcstrim. Converted from
// gamemd 0x727D60.
void wcstrim(WideChar * text);
