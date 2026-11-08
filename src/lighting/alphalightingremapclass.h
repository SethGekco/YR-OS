#pragma once

#include "runtime/vectorclass.h"

// A shared 256 x 256 table mapping (intensity, alpha) to a palette shift
// for a lighting-table size (YRpp AlphaLightingRemapClass.h). Tables are
// reference counted and kept in Array (the DynamicVectorClass at 0x88A080),
// one per IntensityCount. The constructor the executable inlines into
// FindOrAllocate has no address of its own.
class AlphaLightingRemapClass
{
public:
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
