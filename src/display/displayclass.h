#pragma once

#include "layer/layerclass.h"
#include "map/mapclass.h"

class HouseClass;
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
	// The one map object (YRpp: MapClass::Instance, a MouseClass; this tree
	// declares the hierarchy as far as DisplayClass). MapClass::Instance is
	// a reference to it, so the cells and the placement state are one
	// object as in the executable.
	static DisplayClass Instance; // 0x87F7E8

	// Marks (or unmarks) the cells of the foundation being placed, centred
	// on `center`, as holding a building; cells off the map are skipped and
	// the zero cell means no placement.
	void MarkFoundation(CellStruct const * center, bool mark);

	// Takes `object` out of the drawing layers: out of its LastLayer when
	// it has one, then, if that failed to drop the layer, out of every
	// layer; LastLayer becomes None.
	void Remove(ObjectClass * object);

	// Puts `object` into the drawing layer its InWhichLayer slot names
	// (after taking it out of the one it was in); the ground layer (2) is
	// kept sorted. LastLayer is set only when the layer took it. A null
	// object and Layer::None do nothing.
	void Submit(ObjectClass * object);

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

	// (?) SetActiveFoundation for the second placement state (YRpp: "All
	// the Copies are used in the time between clicking and actual
	// execution"): the cells of the old copy are unmarked, the list is
	// copied into FoundationCopyBuffer, the top-left offset is recomputed
	// and the cells of the new one marked around the copy's centre cell.
	// Named by behavior.
	void SetActiveFoundationCopy(CellStruct const * foundation);

	// (?) MarkFoundation for the copy: sets or clears AltCellFlag::Unknown_4
	// on the cells of CurrentFoundationCopy_Data around `center`. Named by
	// behavior.
	void MarkFoundationCopy(CellStruct const * center, bool mark);

	// (?) What a click or a shot at `coords` means on the cell `cell`:
	// CellClass::GetSomeObject of that cell, on the ground (`alt` false).
	// Named by behavior.
	ObjectClass * GetObjectAt(CellStruct const & cell, CoordStruct const & coords) const;

	// (?) The object the view follows: ObjectToFollow while FollowObject is
	// set, else null. Named by behavior.
	ObjectClass * GetObjectToFollow() const;

	// (?) Makes the view follow `object`; null stops following. Named by
	// behavior.
	void SetObjectToFollow(ObjectClass * object);

	// Slot 37 of the map object's vtable as DisplayClass has it (the
	// layers above answer through RadarClass::RevealFogShroud, which
	// forwards here; the hierarchy has no virtuals in this tree): the
	// cell at `cell` is uncovered for `house`. It loses IsPlot and gains
	// EdgeRevealed, its gap-generator count goes up (`increase`) or down,
	// and its shroud and fog pictures are worked out again; a clear shroud
	// picture sets AltFlags NoFog and a clear fog picture CenterRevealed.
	// When anything changed, or the cell was not uncovered and mapped
	// before, it is noted for drawing and MapClass::RevealCheck runs.
	// With fog of war on, a cell uncovered for the first time loses its
	// fog (CellClass::CleanFog). Answers whether anything changed.
	bool RevealFogShroud(CellStruct const * cell, HouseClass * house, bool increase);

	// Slot 38: the fog lifts from the cell at `cell`. The cell gains
	// EdgeRevealed (and loses IsPlot), its fog picture is worked out
	// again, and so are those of the eight cells around it; see the
	// definition for what happens to each neighbour. Answers whether the
	// cell's own picture changed or it was fogged before.
	bool MapCellFoggedness(CellStruct const * cell, HouseClass * house);

	// The copy SetActiveFoundationCopy keeps (the 50 cells at 0x8A0298;
	// YRpp: "limited to 50 [!] cells").
	static CellStruct FoundationCopyBuffer[50];

	CellStruct CurrentFoundation_CenterCell{};          // +0x1174
	CellStruct CurrentFoundation_TopLeftOffset{};       // +0x1178
	CellStruct * CurrentFoundation_Data = nullptr;      // +0x117C  offsets ended by (0x7FFF, 0x7FFF)
	CellStruct CurrentFoundationCopy_CenterCell{};      // +0x1182
	CellStruct CurrentFoundationCopy_TopLeftOffset{};   // +0x1186
	CellStruct * CurrentFoundationCopy_Data = nullptr;  // +0x118C  offsets ended by (0x7FFF, 0x7FFF)
	ObjectClass * CurrentBuildingCopy = nullptr;        // +0x1190
	ObjectTypeClass * CurrentBuildingTypeCopy = nullptr; // +0x1194
	int CurrentBuildingOwnerArrayIndexCopy = 0;         // +0x1198
	bool FollowObject = false;                          // +0x119C
	ObjectClass * ObjectToFollow = nullptr;             // +0x11A0
	ObjectClass * CurrentBuilding = nullptr;            // +0x11A4  the building being placed
	ObjectTypeClass * CurrentBuildingType = nullptr;    // +0x11A8  and its type

	// The width and height in cells of a building foundation: a list of
	// cell offsets ended by (0x7FFF, 0x7FFF). An empty list gives 1 x 1, a
	// null list 0 x 0.
	static void FoundationBoundsSize(CellStruct * result, CellStruct const * foundation);
};
