#pragma once

#include "runtime/structures.h"

// A beacon a player placed on the map (YRpp BeaconClass.h), 0x114 bytes:
// where, which house and the text shown with it. Only the three setters
// are converted (MERGE: Draw, the vtable-less rest).
class BeaconClass
{
public:
	// Bits of Bitfield (?), named by behavior.
	enum : unsigned char
	{
		HasHouse = 0x1,  // SetCoordAndHouse set a house
		Flag2 = 0x2,     // selected: BeaconManagerClass::SelectBeaconAt sets it, DeselectAll clears it
	};

	// No position (the zero coordinates), the two flag bits cleared and an
	// empty text. The house is left as the memory held it.
	BeaconClass();

	// Stores the position unless it is the zero coordinates, and the house
	// when its index is below 8 (which also sets HasHouse).
	void SetCoordAndHouse(CoordStruct coords, int houseIndex);

	// Up to 127 characters of `text` (null: an empty text).
	void SetText(WideChar const * text);

	// Whether the player at this computer sees the beacon: it has a house,
	// the two are allied both ways and that house is not defeated.
	bool VisibleToPlayer() const;

	CoordStruct Coord{};            // +0x00
	unsigned char Bitfield = 0;     // +0x0C
	unsigned char gapD = 0;         // +0x0D
	WideChar Text[128] = {};        // +0x0E
	unsigned char field_10E = 0;    // +0x10E
	unsigned char field_10F = 0;    // +0x10F
	int HouseID = 0;                // +0x110
};
