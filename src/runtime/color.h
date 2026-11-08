#pragma once

#include "runtime/structures.h"

// A hue/saturation/value colour, one byte each (hue: 0..255 is one turn).
// The executable gives it no name (?).
struct HsvColor
{
	unsigned char Hue;        // +0x00
	unsigned char Saturation; // +0x01
	unsigned char Value;      // +0x02

	// Converts to RGB into `result` and returns it.
	ColorStruct * ToRgb(ColorStruct * result) const;
};
