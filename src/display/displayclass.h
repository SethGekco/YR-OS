#pragma once

#include "layer/layerclass.h"
#include "map/mapclass.h"

class ObjectClass;
class ObjectTypeClass;

// The five drawing layers in Layer order (YRpp LayerClass::Array, the
// LayerClass array at 0x8A0360); declared here until
// src/layer/layerclass.h (the middle range's) declares it (MERGE).
extern LayerClass LayerArray[5];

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

	// Takes `object` out of the drawing layers: out of its LastLayer when
	// it has one, then, if that failed to drop the layer, out of every
	// layer; LastLayer becomes None.
	void Remove(ObjectClass * object);

	// The base-proximity rule for placing a building of `type` for house
	// `houseIndex` with its foundation centred on `center`: some building
	// of that house with BaseNormal (or, with the build-off-ally option, an
	// ally's with EligibileForAllyBuilding) must stand within Adjacent + 1
	// cells of the footprint. Always passed for other houses than the
	// player's, in Armageddon mode, without a foundation, at the zero cell
	// or for a type that is not a building type.
	bool PassesProximityCheck(ObjectTypeClass * type, int houseIndex, CellStruct const * foundation,
		CellStruct const * center) const;

	// Makes `foundation` (a list of cell offsets ended by (0x7FFF, 0x7FFF),
	// or null for none) the foundation being placed: the cells of the old
	// one are unmarked, the list is copied into FoundationBuffer, the
	// top-left offset becomes minus half of (size - 1) in each direction and
	// the cells of the new one are marked around the current centre cell.
	void SetActiveFoundation(CellStruct const * foundation);

	// The copy SetActiveFoundation keeps of the list it was given (the 120
	// cells at 0x8A041C; YRpp: "limited to 120 cells").
	static CellStruct FoundationBuffer[120];

	CellStruct CurrentFoundation_CenterCell{};          // +0x1174
	CellStruct CurrentFoundation_TopLeftOffset{};       // +0x1178
	CellStruct * CurrentFoundation_Data = nullptr;      // +0x117C  offsets ended by (0x7FFF, 0x7FFF)

	// The width and height in cells of a building foundation: a list of
	// cell offsets ended by (0x7FFF, 0x7FFF). An empty list gives 1 x 1, a
	// null list 0 x 0.
	static void FoundationBoundsSize(CellStruct * result, CellStruct const * foundation);
};
