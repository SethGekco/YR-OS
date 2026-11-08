#pragma once

#include "runtime/vectorclass.h"

// A shared 256 x 256 table mapping (intensity, alpha) to a palette shift
// for a lighting-table size (YRpp AlphaLightingRemapClass.h). Tables are
// reference counted and kept in Array (the DynamicVectorClass at 0x88A080),
// one per IntensityCount. FindOrAllocate carries an inlined copy of the
// constructor; the constructor itself exists as well (0x4202F0).
class AlphaLightingRemapClass
{
public:
	// The table for `intensityCount` levels with a reference count of 0:
	// entry [intensity][alpha] = alpha * intensity * (count - 1) / 32258,
	// capped at count - 1, its low byte in the word's high byte.
	explicit AlphaLightingRemapClass(int intensityCount);

	// The table for `intensityCount` lighting levels, made when none exists
	// yet; its reference count goes up by one. Null when out of memory.
	static AlphaLightingRemapClass * FindOrAllocate(int intensityCount);

	// Drops one reference; the last one frees the table and takes it out
	// of Array. Null is ignored.
	static void Release(AlphaLightingRemapClass * remap);

	unsigned short Table[256][256]; // +0x00000  [intensity][alpha], the level in the high byte
	int IntensityCount;             // +0x20000
	int RefCount;                   // +0x20004

	static DynamicVectorClass<AlphaLightingRemapClass *> Array; // 0x88A080
};
