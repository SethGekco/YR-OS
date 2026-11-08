#pragma once

// ColorStruct itself (an 8-bit-per-channel color, YRpp BasicStructures.h) is
// the shared definition in runtime/structures.h; this file holds the
// executable's own operation on it, converted from gamemd 0x6612C0. It is a
// __thiscall member in the original; a free function here because the shared
// aggregate takes its operations as free functions.
#include "runtime/structures.h"

// Moves `color` ratio/256 of the way toward `toward`, each channel rounded
// toward zero; only the low byte of `ratio` counts. (?) Named by behavior.
void AdjustColor(ColorStruct & color, int ratio, ColorStruct const & toward);
