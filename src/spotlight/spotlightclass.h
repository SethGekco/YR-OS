#pragma once

#include "runtime/structures.h"
#include "runtime/vectorclass.h"

class Surface;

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

	// (?) Update for every spotlight, the last first (the count is read
	// once; a spotlight that goes leaves the ones before it in place).
	// Update's body is inlined in the executable. Deliberate guard: a
	// null entry (whose radius the original reads and writes before its
	// null test) is passed over. Named by behavior.
	static void UpdateAll();

	// (?) Frees the drawing cache: the buffer DrawBuffer (plain operator
	// delete) and each of the 74 pictures of SurfaceCache (through its
	// deleting destructor); all become null. Quirk kept: CacheBuilt
	// (0xAC1834) is left as it is. Named by behavior.
	static void FreeCache();

	static DynamicVectorClass<SpotlightClass *> Array; // 0xAC1678

	// (?) The pictures of the circles, one per size, made by 0x5FF420
	// (not converted) when CacheBuilt is clear: BSurfaces of 256 x 128.
	// Named by behavior.
	static Surface * SurfaceCache[74]; // 0xAC1698
	// (?) Whether 0x5FF420 has made SurfaceCache. Named by behavior.
	static bool CacheBuilt;            // 0xAC1834
	// (?) A work buffer of Draw (0x5FF850, not converted). Named by
	// behavior.
	static void * DrawBuffer;          // 0xAC1838

	CoordStruct Coords;       // +0x00
	int MovementRadius = 0;   // +0x0C
	int Size = 0;             // +0x10
	unsigned DisableFlags = 0; // +0x14  YRpp SpotlightFlags
};
