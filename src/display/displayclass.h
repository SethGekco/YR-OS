#pragma once

#include "map/mapclass.h"

class ObjectTypeClass;

// The map as displayed: the layer above MapClass in the GScreen /
// Display / Radar / ... hierarchy (YRpp DisplayClass.h). Only the fields
// the converted functions touch are declared, with their original offsets
// (MERGE: the rest; MapClass's own layout is partial, so the offsets here
// are documentation).
class DisplayClass : public MapClass
{
public:
	// Marks (or unmarks) the cells of the foundation being placed, centred
	// on `center`, as holding a building; cells off the map are skipped and
	// the zero cell means no placement.
	void MarkFoundation(CellStruct const * center, bool mark);

	// The base-proximity rule for placing a building of `type` for house
	// `houseIndex` with its foundation centred on `center`: some building
	// of that house with BaseNormal (or, with the build-off-ally option, an
	// ally's with EligibileForAllyBuilding) must stand within Adjacent + 1
	// cells of the footprint. Always passed for other houses than the
	// player's, in Armageddon mode, without a foundation, at the zero cell
	// or for a type that is not a building type.
	bool PassesProximityCheck(ObjectTypeClass * type, int houseIndex, CellStruct const * foundation,
		CellStruct const * center) const;

	CellStruct CurrentFoundation_CenterCell{};          // +0x1174
	CellStruct CurrentFoundation_TopLeftOffset{};       // +0x1178
	CellStruct * CurrentFoundation_Data = nullptr;      // +0x117C  offsets ended by (0x7FFF, 0x7FFF)

	// The width and height in cells of a building foundation: a list of
	// cell offsets ended by (0x7FFF, 0x7FFF). An empty list gives 1 x 1, a
	// null list 0 x 0.
	static void FoundationBoundsSize(CellStruct * result, CellStruct const * foundation);
};
