#pragma once

class HouseTypeClass;
class ObjectClass;

// MERGE: SessionClass::Instance.GameMode (0xA8B238) belongs to src/session/,
// whose functions are in the other conversion's range. Until that header
// carries the field, the one value the house functions read is declared
// here. 0 is GameMode::Campaign (YRpp GeneralDefinitions.h).
namespace Session {

extern int GameMode;

} // namespace Session

// A player (YRpp HouseClass). Only the fields the converted functions touch
// are declared, with their original offsets.
class HouseClass
{
public:
	int ArrayIndex = -1;             // +0x30   index in HouseClass::Array
	HouseTypeClass * Type = nullptr; // +0x34
	bool IsHumanPlayer = false;      // +0x1EC  controlled by a human (any computer)
	bool IsInPlayerControl = false;  // +0x1ED  controlled by the player at this computer
	unsigned Allies = 0;             // +0x5788 one bit per house ArrayIndex (YRpp IndexBitfield)

	// The house of the player at this computer.
	static HouseClass * CurrentPlayer; // 0xA83D4C

	// All houses: Items and Count of the DynamicVectorClass<HouseClass*>
	// HouseClass::Array at 0xA80228 (MERGE when the vector exists).
	static HouseClass ** ArrayItems; // 0xA8022C
	static int ArrayCount;           // 0xA80238

	// Whether the player at this computer may give this house orders.
	bool IsControlledByCurrentPlayer() const;

	// Whether any human controls this house.
	bool IsControlledByHuman() const;

	// Allied with the house, or with the house owning the object. A house
	// is allied with itself.
	bool IsAlliedWith(HouseClass const * house) const;
	bool IsAlliedWith(ObjectClass const * object) const;

	// The first house whose country has the given ArrayIndex, or null.
	static HouseClass * FindByCountryIndex(int countryIndex);

	// Whether a house index names one of the eight multiplayer slots
	// (YRpp PlayerAtA .. PlayerAtH, 4475 .. 4482).
	static bool Index_IsMP(int index);
};
