#pragma once

#include "runtime/structures.h"
#include "runtime/vectorclass.h"

// A searchlight circle drawn on the map (YRpp SpotlightClass.h), 0x18
// bytes. Converted from gamemd 0x5FF250 / 0x5FF2D0 / 0x5FF320; Draw and
// DrawAll are later conversions.
class SpotlightClass
{
public:
	// A spotlight of `size` at `coords`, appended to Array (when the
	// vector takes it).
	SpotlightClass(CoordStruct coords, int size);

	// Leaves Array.
	~SpotlightClass();

	// Widens the movement radius by 8; at 80 the spotlight deletes itself
	// (it must have been made with `new`, and is gone when this returns).
	void Update();

	static DynamicVectorClass<SpotlightClass *> Array; // 0xAC1678

	CoordStruct Coords;       // +0x00
	int MovementRadius = 0;   // +0x0C
	int Size = 0;             // +0x10
	unsigned DisableFlags = 0; // +0x14  YRpp SpotlightFlags
};
