#pragma once

#include "runtime/structures.h"

class TechnoClass;

// A Tesla bolt being drawn between two points (YRpp EBolt.h), 0x30 bytes.
// Only the constructor is converted (MERGE: Fire, Draw, SetOwner,
// ClearOwner and the destructor, which reach into UnitClass).
class EBolt
{
public:
	// Everything zero but the lifetime, which starts at 0x10000 and is
	// halved every draw.
	EBolt();

	CoordStruct Point1{};          // +0x00
	CoordStruct Point2{};          // +0x0C
	int unknown_18 = 0;            // +0x18  YRpp: unknown_18 (duration?)
	int Random = 0;                // +0x1C
	TechnoClass * Owner = nullptr; // +0x20  a UnitClass in the game
	int WeaponSlot = 0;            // +0x24
	int Lifetime = 0;              // +0x28
	bool AlternateColor = false;   // +0x2C
};
