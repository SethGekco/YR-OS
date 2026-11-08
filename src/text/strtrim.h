#pragma once

// Strips leading and trailing whitespace (any byte <= 0x20) from `text` in
// place. Game utility, not the C runtime; YRpp lists it as CRT::strtrim.
// Converted from gamemd 0x727CF0.
void strtrim(char * text);
