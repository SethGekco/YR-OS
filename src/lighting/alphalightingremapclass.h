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

	// (?) The object FindOrAllocate is called on in the executable (ECX
	// 0x87E8A8, thiscall); it reads nothing of it, so it has no data.
	// Named by behavior.
	struct Allocator
	{
		// (?) Answers the object and does nothing else.
		Allocator();
		// (?) The empty destructor (0x420130) the exit routine 0x40AD80
		// runs on TheAllocator.
		~Allocator();
	};
	// (?) Made at start-up by the initializer 0x40AD60, which registers
	// the empty destructor 0x420130 (through 0x40AD80) with atexit.
	// Modelling: FindOrAllocate is static here, so nothing uses it.
	static Allocator TheAllocator; // 0x87E8A8
};
