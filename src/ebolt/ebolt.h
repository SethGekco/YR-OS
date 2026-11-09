#pragma once

#include "runtime/structures.h"

class UnitClass;

// A Tesla bolt being drawn between two points (YRpp EBolt.h), 0x30 bytes.
// Converted: the constructor, SetOwner and ClearOwner (MERGE: Fire, Draw,
// GetSourceCoords and the destructor).
class EBolt
{
public:
	// Everything zero but the lifetime, which starts at 0x10000 and is
	// halved every draw.
	EBolt();

	// Forgets the owner, which forgets this bolt.
	~EBolt();

	// Where the bolt starts: the owner's firing position for WeaponSlot,
	// or, without an owner, the no-position value (0, 0, 0).
	CoordStruct * GetSourceCoords(CoordStruct * result) const;

	// Takes `unit` as the owner, firing from its weapon `weaponSlot`, when
	// it is a live vehicle on the map; anything else is ignored.
	void SetOwner(UnitClass * unit, int weaponSlot);

	// Forgets the owner and clears its ElectricBolt back-pointer.
	void ClearOwner();

	CoordStruct Point1{};          // +0x00
	CoordStruct Point2{};          // +0x0C
	int unknown_18 = 0;            // +0x18  YRpp: unknown_18 (duration?)
	int Random = 0;                // +0x1C
	UnitClass * Owner = nullptr;   // +0x20  YRpp types it TechnoClass; the game stores a UnitClass
	int WeaponSlot = 0;            // +0x24
	int Lifetime = 0;              // +0x28
	bool AlternateColor = false;   // +0x2C
};
