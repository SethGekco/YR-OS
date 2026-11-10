#pragma once

// ColorStruct itself (an 8-bit-per-channel color, YRpp BasicStructures.h) is
// the shared definition in runtime/structures.h; this file holds the
// executable's own operations on it, converted from gamemd 0x661020 /
// 0x661190 / 0x6612C0. They are __thiscall members in the original; free
// functions here because the shared aggregate takes its operations as free
// functions.
#include "runtime/structures.h"

// Moves `color` ratio/256 of the way toward `toward`, each channel rounded
// toward zero; only the low byte of `ratio` counts. (?) Named by behavior.
void AdjustColor(ColorStruct & color, int ratio, ColorStruct const & toward);

// (?) Sets `result` to `from` * (1 - amount) + `to` * amount, each channel
// held to 0..255 and truncated. Returns `result`. Named by behavior.
ColorStruct * BlendColors(ColorStruct * result, ColorStruct const * from, ColorStruct const * to, float amount);

// (?) Sets `result` to `color` * `factor`, each channel held to 0..255 and
// truncated. Returns `result`. Named by behavior.
ColorStruct * ScaleColor(ColorStruct * result, ColorStruct const * color, float factor);
