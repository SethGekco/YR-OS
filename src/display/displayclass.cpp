#include "platform/systemcall.h"
#include "display/displayclass.h"

#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma12.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "object/objectclass.h"
#include "platform/com.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "sidebar/sidebarclass.h"
#include "tactical/tacticalclass.h"

#include <cstring>

// gamemd 0x4A94F0 DisplayClass::FoundationBoundsSize(CellStruct &, CellStruct const * const)
void DisplayClass::FoundationBoundsSize(CellStruct * result, CellStruct const * foundation)
{
	// The extremes start at +/- 0x200 so that an empty list ends with a
	// negative extent, which the clamps below turn into 1.
	int minX = 0x200;
	int maxX = -0x200;
	int minY = 0x200;
	int maxY = -0x200;
	CellStruct size{0, 0};
	if (foundation != nullptr) {
		for (; foundation->X != 0x7FFF || foundation->Y != 0x7FFF; ++foundation) {
			int const x = foundation->X;
			int const y = foundation->Y;
			if (maxX <= x) {
				maxX = x;
			}
			if (x <= minX) {
				minX = x;
			}
			if (maxY <= y) {
				maxY = y;
			}
			if (y <= minY) {
				minY = y;
			}
		}
		size.X = 1;
		int const width = maxX - minX + 1;
		if (width > 0) {
			size.X = static_cast<short>(width);
		}
		size.Y = 1;
		int const height = maxY - minY + 1;
		if (height > 0) {
			size.Y = static_cast<short>(height);
		}
	}
	*result = size;
}

// gamemd 0x4AEBF0 DisplayClass::~DisplayClass() (deleting)
DisplayClass::~DisplayClass()
{
	// MapClass::~MapClass (0x5652C0) runs after this empty body; `delete`
	// frees the object (the flag's bit 0).
}

// gamemd 0x4A8730 DisplayClass::DisplayClass()
DisplayClass::DisplayClass()
{
	// The zero cell at 0x8A03F8 (storage nothing initializes).
	CellStruct const zero{InitialValues::g_8a03f8, InitialValues::g_8a03fa};
	CurrentFoundation_CenterCell = zero;              // +0x1174
	CurrentFoundation_TopLeftOffset = CellStruct{};   // +0x1178
	CurrentFoundation_Data = nullptr;                 // +0x117C
	PlacementNearBase = false;                        // +0x1180
	PlacementUnshrouded = false;                      // +0x1181
	CurrentFoundationCopy_CenterCell = zero;          // +0x1182
	CurrentFoundationCopy_TopLeftOffset = CellStruct{}; // +0x1186
	CurrentFoundationCopy_Data = nullptr;             // +0x118C
	CurrentBuildingCopy = nullptr;                    // +0x1190
	CurrentBuildingTypeCopy = nullptr;                // +0x1194
	CurrentBuildingOwnerArrayIndexCopy = -1;          // +0x1198
	FollowObject = false;                             // +0x119C
	ObjectToFollow = nullptr;                         // +0x11A0
	CurrentBuilding = nullptr;                        // +0x11A4
	CurrentBuildingType = nullptr;                    // +0x11A8
	CurrentBuildingOwnerArrayIndex = -1;              // +0x11AC
	RepairMode = false;                               // +0x11B0
	SellMode = false;                                 // +0x11B1
	PowerToggleMode = false;                          // +0x11B2
	PlanningMode = false;                             // +0x11B3
	PlaceBeaconMode = false;                          // +0x11B4
	CurrentSWTypeIndex = -1;                          // +0x11B8
	unknown_11BC = nullptr;                           // +0x11BC
	MovedWaypointStart = WaypointClass{};             // +0x11C0 .. +0x11CB
	SavedMouseColor = ColorStruct{};                  // +0x11CC .. +0x11CE
	DraggingRectangle = false;                        // +0x11CF
	unknown_bool_11D0 = false;                        // +0x11D0
	// +0x11D1 is a byte of padding the original zeroes as well.
	unknown_11D4 = Point2D{};                         // +0x11D4
	unknown_11DC = Point2D{};                         // +0x11DC
	ShadowShape = nullptr; // 0x8A072C
	PlaceShape = nullptr;  // 0x8A03FC
	// The word at 0x8A0418 is zeroed too; nothing reads it.
}

// gamemd 0x4A95A0 DisplayClass::MarkFoundation(CellStruct*, bool)
void DisplayClass::MarkFoundation(CellStruct const * center, bool mark)
{
	// The zero cell (the CellStruct at 0x8A03F8, storage nothing
	// initializes) marks "no placement".
	if (center->X == 0 && center->Y == 0) {
		return;
	}
	for (CellStruct const * offset = CurrentFoundation_Data; offset->X != 0x7FFF || offset->Y != 0x7FFF; ++offset) {
		CellStruct const cell = *center + *offset; // 16-bit sums
		if (!MapClass::Instance.CoordinatesLegal(cell)) {
			continue;
		}
		CellClass * const target = MapClass::Instance.GetCellAt(cell);
		if (mark) {
			target->AltFlags |= static_cast<unsigned>(AltCellFlag::ContainsBuilding);
		} else {
			target->AltFlags &= ~static_cast<unsigned>(AltCellFlag::ContainsBuilding);
		}
	}
}

// gamemd 0x4A8D40 DisplayClass::FoundationBuffer exit routine (?)
// (registered on SetActiveFoundation's first call; a lone `ret`)
CellStruct DisplayClass::FoundationBuffer[120];

// gamemd 0x4A8BF0 DisplayClass::SetActiveFoundation(const CellStruct*)
void DisplayClass::SetActiveFoundation(CellStruct const * foundation)
{
	if (CurrentFoundation_Data != nullptr) {
		CellStruct const old = CurrentFoundation_TopLeftOffset + CurrentFoundation_CenterCell; // 16-bit sums
		MarkFoundation(&old, false);
	}
	// The zero cell at 0x8A03F8.
	CurrentFoundation_TopLeftOffset = CellStruct{0, 0};
	if (foundation == nullptr) {
		CurrentFoundation_Data = nullptr;
		return;
	}
	// The original registers the buffer's (empty) destructor 0x4A8D40 with
	// atexit on the first call, then copies 120 cells whatever the length
	// of the list (rep movsd of 0x78 words), reading past the end of a
	// shorter one; a list with no marker in its 120 cells leaves the buffer
	// without one, and its readers run off it.
	if constexpr (Fixes::Enabled) {
		// FIX ActiveFoundationMarker: the executable copies 120 cells whatever the list's length (reading past a shorter one) and leaves a list without an end marker in them unmarked, so its readers run off the buffer; this stops the copy at the marker and puts one in the last slot of a longer list.
		int count = 0;
		for (; count < 119; ++count) {
			FoundationBuffer[count] = foundation[count];
			if (foundation[count].X == 0x7FFF && foundation[count].Y == 0x7FFF) {
				break;
			}
		}
		if (count == 119) {
			FoundationBuffer[119] = CellStruct{0x7FFF, 0x7FFF};
		}
	} else {
		std::memcpy(FoundationBuffer, foundation, sizeof(FoundationBuffer)); // 0x8A041C, 120 cells
	}
	CurrentFoundation_Data = FoundationBuffer;

	CellStruct size;
	FoundationBoundsSize(&size, FoundationBuffer);
	// Minus (size - 1), as a 16-bit value, halved toward zero.
	short const negWidth = static_cast<short>(-(size.X - 1));
	short const negHeight = static_cast<short>(-(size.Y - 1));
	CurrentFoundation_TopLeftOffset.X = static_cast<short>(negWidth / 2);
	CurrentFoundation_TopLeftOffset.Y = static_cast<short>(negHeight / 2);
	CellStruct const topLeft = CurrentFoundation_CenterCell + CurrentFoundation_TopLeftOffset;
	MarkFoundation(&topLeft, true);
}

// gamemd 0x4A9650 DisplayClass::MarkFoundationCopy(CellStruct*, bool) (?)
void DisplayClass::MarkFoundationCopy(CellStruct const * center, bool mark)
{
	// The zero cell at 0x8A03F8 marks "no placement", as in MarkFoundation.
	if (center->X == 0 && center->Y == 0) {
		return;
	}
	for (CellStruct const * offset = CurrentFoundationCopy_Data; offset->X != 0x7FFF || offset->Y != 0x7FFF; ++offset) {
		CellStruct const cell = *center + *offset; // 16-bit sums
		if (!MapClass::Instance.CoordinatesLegal(cell)) {
			continue;
		}
		CellClass * const target = MapClass::Instance.GetCellAt(cell);
		if (mark) {
			target->AltFlags |= static_cast<unsigned>(AltCellFlag::Unknown_4);
		} else {
			target->AltFlags &= ~static_cast<unsigned>(AltCellFlag::Unknown_4);
		}
	}
}

// gamemd 0x4A8EA0 DisplayClass::FoundationCopyBuffer exit routine (?)
// (registered on SetActiveFoundationCopy's first call; a lone `ret`)
CellStruct DisplayClass::FoundationCopyBuffer[50];

// gamemd 0x4A8D50 DisplayClass::SetActiveFoundationCopy(const CellStruct*) (?)
void DisplayClass::SetActiveFoundationCopy(CellStruct const * foundation)
{
	if (CurrentFoundationCopy_Data != nullptr) {
		CellStruct const old = CurrentFoundationCopy_TopLeftOffset + CurrentFoundationCopy_CenterCell; // 16-bit sums
		MarkFoundationCopy(&old, false);
	}
	// The zero cell at 0x8A03F8.
	CurrentFoundationCopy_TopLeftOffset = CellStruct{0, 0};
	if (foundation == nullptr) {
		CurrentFoundationCopy_Data = nullptr;
		return;
	}
	// The original registers the buffer's (empty) destructor 0x4A8EA0 with
	// atexit on the first call, then copies 50 cells whatever the length of
	// the list, reading past the end of a shorter one; a list with no
	// marker in its 50 cells leaves the buffer without one, as in
	// SetActiveFoundation.
	if constexpr (Fixes::Enabled) {
		// FIX ActiveFoundationCopyMarker: the executable copies 50 cells whatever the list's length (reading past a shorter one) and leaves a list without an end marker in them unmarked, so its readers run off the buffer; this stops the copy at the marker and puts one in the last slot of a longer list.
		int count = 0;
		for (; count < 49; ++count) {
			FoundationCopyBuffer[count] = foundation[count];
			if (foundation[count].X == 0x7FFF && foundation[count].Y == 0x7FFF) {
				break;
			}
		}
		if (count == 49) {
			FoundationCopyBuffer[49] = CellStruct{0x7FFF, 0x7FFF};
		}
	} else {
		std::memcpy(FoundationCopyBuffer, foundation, sizeof(FoundationCopyBuffer)); // 50 cells
	}
	CurrentFoundationCopy_Data = FoundationCopyBuffer;

	CellStruct size;
	FoundationBoundsSize(&size, FoundationCopyBuffer);
	// Minus (size - 1), as a 16-bit value, halved toward zero.
	short const negWidth = static_cast<short>(-(size.X - 1));
	short const negHeight = static_cast<short>(-(size.Y - 1));
	CurrentFoundationCopy_TopLeftOffset.X = static_cast<short>(negWidth / 2);
	CurrentFoundationCopy_TopLeftOffset.Y = static_cast<short>(negHeight / 2);
	CellStruct const topLeft = CurrentFoundationCopy_CenterCell + CurrentFoundationCopy_TopLeftOffset;
	MarkFoundationCopy(&topLeft, true);
}

// gamemd 0x4A8EB0 DisplayClass::PassesProximityCheck(ObjectTypeClass*, int, CellStruct*, CellStruct*)
bool DisplayClass::PassesProximityCheck(ObjectTypeClass * type, int houseIndex, CellStruct const * foundation,
	CellStruct const * center) const
{
	if (houseIndex != HouseClass::CurrentPlayer->ArrayIndex || Unsorted::ArmageddonMode || foundation == nullptr
		|| (center->X == 0 && center->Y == 0) || type == nullptr || type->WhatAmI() != AbstractType::BuildingType) {
		return true;
	}
	BuildingTypeClass const * const building = static_cast<BuildingTypeClass const *>(type);
	int const height = building->GetFoundationHeight(false);
	int const width = building->GetFoundationWidth();
	int const centerX = center->X;
	int const centerY = center->Y;
	int const reach = building->Adjacent + 1;
	int const firstX = centerX - reach;
	int const endX = firstX + width + 2 * reach;
	int const firstY = centerY - reach;
	int const endY = firstY + height + 2 * reach;
	bool passes = false;
	for (int x = firstX; x < endX; ++x) {
		for (int y = firstY; y < endY; ++y) {
			// The footprint itself is skipped; the tests use the cell's
			// 16-bit coordinates.
			CellStruct const cell{static_cast<short>(x), static_cast<short>(y)};
			if (cell.X >= centerX && cell.X < centerX + width && cell.Y >= centerY && cell.Y < centerY + height) {
				continue;
			}
			ObjectClass const * const neighbour = MapClass::Instance.GetCellAt(cell)->GetBuilding();
			if (neighbour == nullptr) {
				continue;
			}
			// The building's owner (+0x21C) and type (+0x520) are read as
			// fields in the original; the virtuals answer the same.
			HouseClass const * const owner = neighbour->GetOwningHouse();
			BuildingTypeClass const * const neighbourType = static_cast<BuildingTypeClass const *>(neighbour->GetType());
			// LIBRARY Gamma12 Deliver.BaseNormal= (Ares 3.0): a building such
			// a delivery placed gives no base space. Delta4 Adjacent.Allowed=,
			// .Disallowed=, NoBuildAreaOnBuildup= (Phobos 0.4).
			if (owner->ArrayIndex == houseIndex && neighbourType->BaseNormal
				&& (Library::Points ? Library::Gamma12::Base_Normal(neighbour) : true)
				&& !(Library::Points && !Library::Delta4::Gives_Build_Area(building, neighbour))) {
				passes = true;
			}
			if (Unsorted::BuildOffAlly && owner->IsAlliedWith(HouseClass::ArrayItems[houseIndex])
				&& neighbourType->EligibileForAllyBuilding
				&& (Library::Points ? Library::Gamma12::Base_Normal(neighbour) : true)
				&& !(Library::Points && !Library::Delta4::Gives_Build_Area(building, neighbour))) {
				passes = true;
			}
		}
	}
	// LIBRARY Delta6 Adjacent.Disallowed.Prohibit= (Phobos 0.5): a building
	// of a disallowed type within reach forbids the place.
	if (Library::Points && passes && Library::Delta4::Prohibits_Placement(building, houseIndex, center)) {
		passes = false;
	}
	return passes;
}

// gamemd 0x4A8630 LayerArray initializer (?)
// gamemd 0x4A8680 LayerArray exit routine (?)
// Each of the five an empty vector growing by 10 (the constructors in
// line, the vtable ending as LayerClass's); the exit routine 0x4A8680 runs
// the destructors, the last first.
LayerClass LayerArray[5]; // 0x8A0360

// gamemd 0x4A9770 DisplayClass::Remove(ObjectClass*)
void DisplayClass::Remove(ObjectClass * object)
{
	if (object == nullptr || object->LastLayer == Layer::None) {
		return;
	}
	// DynamicVectorClass::RemoveItem inlined, with the search through the
	// vector's FindItemIndex (slot 4).
	LayerClass & layer = LayerArray[static_cast<int>(object->LastLayer)];
	int const index = layer.FindItemIndex(object);
	if (index != -1 && index < layer.Count) {
		layer.RemoveItem(index);
		object->LastLayer = Layer::None;
	}
	if (object->LastLayer != Layer::None) {
		// Not found where it was expected: every layer sheds every
		// occurrence of it.
		for (LayerClass & each : LayerArray) {
			for (;;) {
				int const found = each.FindItemIndex(object);
				if (found == -1 || found >= each.Count) {
					break;
				}
				each.RemoveItem(found);
			}
		}
		object->LastLayer = Layer::None;
	}
}

// gamemd 0x4A9720 DisplayClass::Submit(ObjectClass*)
void DisplayClass::Submit(ObjectClass * object)
{
	if (object == nullptr) {
		return;
	}
	if (object->LastLayer != Layer::None) {
		Remove(object);
	}
	Layer const layer = object->InWhichLayer(); // slot 30
	if (layer != Layer::None) {
		// Only the ground layer (index 2) is kept in sort order.
		if (LayerArray[static_cast<int>(layer)].AddObject(object, static_cast<int>(layer) == 2)) { // slot 7
			object->LastLayer = layer;
		}
	}
}

// gamemd 0x4AEB10 DisplayClass::GetObjectToFollow() const (?)
ObjectClass * DisplayClass::GetObjectToFollow() const
{
	if (!FollowObject || ObjectToFollow == nullptr) {
		return nullptr;
	}
	return ObjectToFollow;
}

// gamemd 0x4AEB30 DisplayClass::SetObjectToFollow(ObjectClass*) (?)
void DisplayClass::SetObjectToFollow(ObjectClass * object)
{
	ObjectToFollow = object;
	FollowObject = object != nullptr;
}

// gamemd 0x4A9CA0 DisplayClass::RevealFogShroud(CellStruct *, HouseClass *, bool)
bool DisplayClass::RevealFogShroud(CellStruct const * cell, HouseClass * house, bool increase)
{
	CellClass * const target = GetCellAt(*cell);
	unsigned const before = target->Flags;
	// "Hidden before": not uncovered yet, or uncovered but not mapped.
	bool const wasHidden = (before & static_cast<unsigned>(CellFlag::EdgeRevealed)) == 0
		|| (target->AltFlags & static_cast<unsigned>(AltCellFlag::Mapped)) == 0;
	target->Flags = (before & ~static_cast<unsigned>(CellFlag::IsPlot)) | static_cast<unsigned>(CellFlag::EdgeRevealed);
	if (increase) {
		target->IncreaseShroudCounter();
	} else {
		target->ReduceShroudCounter();
	}
	bool changed = wasHidden;
	char const shroud = TacticalClass::Instance->GetOcclusion(*cell, false);
	if (shroud != target->Visibility) {
		changed = true;
		target->Visibility = shroud;
	}
	if (target->Visibility == -1) {
		target->AltFlags |= static_cast<unsigned>(AltCellFlag::NoFog);
	}
	char const fog = TacticalClass::Instance->GetOcclusion(*cell, true);
	if (fog != target->Foggedness) {
		changed = true;
		target->Foggedness = fog;
	}
	if (target->Foggedness == -1) {
		target->Flags |= static_cast<unsigned>(CellFlag::CenterRevealed);
	}
	if (changed) {
		TacticalClass::Instance->RegisterCellAsVisible(target);
		// (The map object by its address, 0x87F7E8, not `this`.)
		MapClass::Instance.RevealCheck(target, house, wasHidden);
	}
	if ((target->Flags & static_cast<unsigned>(CellFlag::EdgeRevealed)) != 0
		&& (before & static_cast<unsigned>(CellFlag::EdgeRevealed)) == 0
		&& (ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::FogOfWar)) != 0) {
		target->CleanFog();
	}
	return changed;
}

// gamemd 0x4A9DD0 DisplayClass::MapCellFoggedness(CellStruct *, HouseClass *)
bool DisplayClass::MapCellFoggedness(CellStruct const * cell, HouseClass * house)
{
	CellClass * const target = GetCellAt(*cell);
	bool const wasFogged = (target->Flags & static_cast<unsigned>(CellFlag::EdgeRevealed)) == 0;
	bool changed = wasFogged;
	target->Flags = (target->Flags & ~static_cast<unsigned>(CellFlag::IsPlot)) | static_cast<unsigned>(CellFlag::EdgeRevealed);
	char const fog = TacticalClass::Instance->GetOcclusion(*cell, true);
	if (fog != target->Foggedness) {
		changed = true;
		target->Foggedness = fog;
	}
	if (target->Foggedness == -1) {
		target->Flags |= static_cast<unsigned>(CellFlag::CenterRevealed);
	}
	if (changed) {
		TacticalClass::Instance->RegisterCellAsVisible(target);
	}
	for (int direction = 0; direction < 8; ++direction) {
		CellStruct const & step = Unsorted::AdjacentCell[direction & 7];
		CellStruct const beside{static_cast<short>(cell->X + step.X), static_cast<short>(cell->Y + step.Y)};
		CellClass * const neighbour = GetCellAt(beside);
		// (No offset is zero, so the first test never fails.)
		if ((beside.X == cell->X && beside.Y == cell->Y)
			|| (neighbour->Flags & static_cast<unsigned>(CellFlag::CenterRevealed)) != 0) {
			continue;
		}
		int const picture = TacticalClass::Instance->GetOcclusion(beside, true);
		if (picture == -1) {
			// Nothing fogged is left around the neighbour.
			if ((neighbour->Flags & static_cast<unsigned>(CellFlag::EdgeRevealed)) == 0) {
				// The original calls slot 38 of the map object: this
				// function for every class of the hierarchy.
				MapCellFoggedness(&beside, house);
			} else {
				neighbour->Flags |= static_cast<unsigned>(CellFlag::CenterRevealed);
				TacticalClass::Instance->RegisterCellAsVisible(neighbour);
				for (int second = 0; second < 8; ++second) {
					CellStruct const & further = Unsorted::AdjacentCell[second & 7];
					CellStruct const around{static_cast<short>(beside.X + further.X), static_cast<short>(beside.Y + further.Y)};
					CellClass * const outer = GetCellAt(around);
					char const outerFog = TacticalClass::Instance->GetOcclusion(around, true);
					if (outerFog != outer->Foggedness) {
						outer->Foggedness = outerFog;
						TacticalClass::Instance->RegisterCellAsVisible(outer);
					}
				}
			}
		} else if (picture == -2 || (neighbour->Flags & static_cast<unsigned>(CellFlag::EdgeRevealed)) != 0) {
			// A neighbour fogged completely keeps its picture (-2 is
			// never stored here); an uncovered one takes the new edge.
			if (picture >= 0 && picture != neighbour->Foggedness) {
				neighbour->Foggedness = static_cast<char>(picture);
				TacticalClass::Instance->RegisterCellAsVisible(neighbour);
			}
		} else {
			// An edge picture on a neighbour not uncovered yet: slot 38
			// again.
			MapCellFoggedness(&beside, house);
		}
	}
	if (changed) {
		// (The map object by its address, 0x87F7E8, not `this`.)
		MapClass::Instance.RevealCheck(target, house, wasFogged);
	}
	if ((target->Flags & static_cast<unsigned>(CellFlag::EdgeRevealed)) != 0 && wasFogged
		&& (ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::FogOfWar)) != 0) {
		target->CleanFog();
	}
	return changed;
}

// gamemd 0x4AA050 DisplayClass::MapCellVisibility(CellStruct *, HouseClass *)
bool DisplayClass::MapCellVisibility(CellStruct const * cell, HouseClass * house)
{
	CellClass * const target = GetCellAt(*cell); // 0x5657A0
	bool const wasHidden = (target->AltFlags & static_cast<unsigned>(AltCellFlag::Mapped)) == 0; // +0x12C
	bool changed = wasHidden;
	target->AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped);
	char const shroud = TacticalClass::Instance->GetOcclusion(*cell, false); // 0x887324; 0x6D8700
	if (shroud != target->Visibility) { // +0x120
		changed = true;
		target->Visibility = shroud;
	}
	if (target->Visibility == -1) {
		target->AltFlags |= static_cast<unsigned>(AltCellFlag::NoFog);
	}
	if (changed) {
		TacticalClass::Instance->RegisterCellAsVisible(target); // 0x6DA7D0
	}
	for (int direction = 0; direction < 8; ++direction) {
		CellStruct const & step = Unsorted::AdjacentCell[direction & 7]; // 0x89F688
		CellStruct const beside{static_cast<short>(cell->X + step.X), static_cast<short>(cell->Y + step.Y)};
		CellClass * const neighbour = GetCellAt(beside);
		// (No offset is zero, so the first test never fails.)
		if ((beside.X == cell->X && beside.Y == cell->Y)
			|| (neighbour->AltFlags & static_cast<unsigned>(AltCellFlag::NoFog)) != 0) {
			continue;
		}
		int const picture = TacticalClass::Instance->GetOcclusion(beside, false);
		if (picture == -1) {
			// Nothing covered is left around the neighbour.
			if ((neighbour->AltFlags & static_cast<unsigned>(AltCellFlag::Mapped)) == 0) {
				// The original calls slot 39 of the map object: this
				// function for every class of the hierarchy.
				MapCellVisibility(&beside, house);
			} else {
				neighbour->AltFlags |= static_cast<unsigned>(AltCellFlag::NoFog);
				TacticalClass::Instance->RegisterCellAsVisible(neighbour);
				for (int second = 0; second < 8; ++second) {
					CellStruct const & further = Unsorted::AdjacentCell[second & 7];
					CellStruct const around{static_cast<short>(beside.X + further.X), static_cast<short>(beside.Y + further.Y)};
					CellClass * const outer = GetCellAt(around);
					char const outerShroud = TacticalClass::Instance->GetOcclusion(around, false);
					if (outerShroud != outer->Visibility) {
						outer->Visibility = outerShroud;
						TacticalClass::Instance->RegisterCellAsVisible(outer);
					}
				}
			}
		} else if (picture == -2 || (neighbour->AltFlags & static_cast<unsigned>(AltCellFlag::Mapped)) != 0) {
			// A neighbour covered completely keeps its picture (-2 is
			// never stored here); a mapped one takes the new edge.
			if (picture >= 0 && picture != neighbour->Visibility) {
				neighbour->Visibility = static_cast<char>(picture);
				TacticalClass::Instance->RegisterCellAsVisible(neighbour);
			}
		} else {
			// An edge picture on a neighbour not mapped yet: slot 39 again.
			MapCellVisibility(&beside, house);
		}
	}
	if (changed) {
		// (The map object by its address, 0x87F7E8, not `this`.)
		MapClass::Instance.RevealCheck(target, house, wasHidden); // 0x5865F0
	}
	return changed;
}

// gamemd 0x4A9890 DisplayClass::MapCell(CellStruct *, HouseClass *)
bool DisplayClass::MapCell(CellStruct const * cell, HouseClass * house)
{
	CellClass * const target = GetCellAt(*cell);
	unsigned const before = target->Flags; // +0x140
	// "Hidden before": not uncovered yet, or uncovered but not mapped.
	bool const wasHidden = (before & static_cast<unsigned>(CellFlag::EdgeRevealed)) == 0
		|| (target->AltFlags & static_cast<unsigned>(AltCellFlag::Mapped)) == 0; // +0x12C
	bool changed = wasHidden;
	target->Flags = (before & ~static_cast<unsigned>(CellFlag::IsPlot)) | static_cast<unsigned>(CellFlag::EdgeRevealed);
	target->AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped);
	char const shroud = TacticalClass::Instance->GetOcclusion(*cell, false);
	if (shroud != target->Visibility) { // +0x120
		changed = true;
		target->Visibility = shroud;
	}
	if (target->Visibility == -1) {
		target->AltFlags |= static_cast<unsigned>(AltCellFlag::NoFog);
	}
	char const fog = TacticalClass::Instance->GetOcclusion(*cell, true);
	if (fog != target->Foggedness) { // +0x121
		changed = true;
		target->Foggedness = fog;
	}
	if (target->Foggedness == -1) {
		target->Flags |= static_cast<unsigned>(CellFlag::CenterRevealed);
	}
	if (changed) {
		TacticalClass::Instance->RegisterCellAsVisible(target);
	}
	for (int direction = 0; direction < 8; ++direction) {
		CellStruct const & step = Unsorted::AdjacentCell[direction & 7]; // 0x89F688
		CellStruct const beside{static_cast<short>(cell->X + step.X), static_cast<short>(cell->Y + step.Y)};
		CellClass * const neighbour = GetCellAt(beside);
		// (No offset is zero, so the first test of each half never fails.)
		bool const elsewhere = beside.X != cell->X || beside.Y != cell->Y;

		// The shroud.
		if (elsewhere && (neighbour->AltFlags & static_cast<unsigned>(AltCellFlag::NoFog)) == 0) {
			int const picture = TacticalClass::Instance->GetOcclusion(beside, false);
			if (picture == -1) {
				if ((neighbour->AltFlags & static_cast<unsigned>(AltCellFlag::Mapped)) == 0) {
					// The original calls slot 36 of the map object:
					// RadarClass::MapCell, which hands on to this body.
					MapCell(&beside, house);
				} else {
					neighbour->AltFlags |= static_cast<unsigned>(AltCellFlag::NoFog);
					TacticalClass::Instance->RegisterCellAsVisible(neighbour);
					for (int second = 0; second < 8; ++second) {
						CellStruct const & further = Unsorted::AdjacentCell[second & 7];
						CellStruct const around{static_cast<short>(beside.X + further.X), static_cast<short>(beside.Y + further.Y)};
						CellClass * const outer = GetCellAt(around);
						char const outerShroud = TacticalClass::Instance->GetOcclusion(around, false);
						if (outerShroud != outer->Visibility) {
							outer->Visibility = outerShroud;
							TacticalClass::Instance->RegisterCellAsVisible(outer);
						}
					}
				}
			} else if (picture == -2 || (neighbour->AltFlags & static_cast<unsigned>(AltCellFlag::Mapped)) != 0) {
				// A neighbour covered completely keeps its picture (-2 is
				// never stored here); a mapped one takes the new edge.
				if (picture >= 0 && picture != neighbour->Visibility) {
					neighbour->Visibility = static_cast<char>(picture);
					TacticalClass::Instance->RegisterCellAsVisible(neighbour);
				}
			} else {
				// An edge picture on a neighbour not mapped yet: slot 36.
				MapCell(&beside, house);
			}
		}

		// The fog, the same way.
		if (elsewhere && (neighbour->Flags & static_cast<unsigned>(CellFlag::CenterRevealed)) == 0) {
			int const picture = TacticalClass::Instance->GetOcclusion(beside, true);
			if (picture == -1) {
				if ((neighbour->Flags & static_cast<unsigned>(CellFlag::EdgeRevealed)) == 0) {
					MapCell(&beside, house); // slot 36
				} else {
					neighbour->Flags |= static_cast<unsigned>(CellFlag::CenterRevealed);
					TacticalClass::Instance->RegisterCellAsVisible(neighbour);
					for (int second = 0; second < 8; ++second) {
						CellStruct const & further = Unsorted::AdjacentCell[second & 7];
						CellStruct const around{static_cast<short>(beside.X + further.X), static_cast<short>(beside.Y + further.Y)};
						CellClass * const outer = GetCellAt(around);
						char const outerFog = TacticalClass::Instance->GetOcclusion(around, true);
						if (outerFog != outer->Foggedness) {
							outer->Foggedness = outerFog;
							TacticalClass::Instance->RegisterCellAsVisible(outer);
						}
					}
				}
			} else if (picture == -2 || (neighbour->Flags & static_cast<unsigned>(CellFlag::EdgeRevealed)) != 0) {
				if (picture >= 0 && picture != neighbour->Foggedness) {
					neighbour->Foggedness = static_cast<char>(picture);
					TacticalClass::Instance->RegisterCellAsVisible(neighbour);
				}
			} else {
				MapCell(&beside, house); // slot 36
			}
		}
	}
	if (changed) {
		// (The map object by its address, 0x87F7E8, not `this`.)
		MapClass::Instance.RevealCheck(target, house, wasHidden);
	}
	if ((target->Flags & static_cast<unsigned>(CellFlag::EdgeRevealed)) != 0
		&& (before & static_cast<unsigned>(CellFlag::EdgeRevealed)) == 0
		&& (ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::FogOfWar)) != 0) {
		target->CleanFog();
	}
	return changed;
}

// gamemd 0x4AA290 DisplayClass::GetObjectAt(CellStruct const &, CoordStruct const &) const (?)
ObjectClass * DisplayClass::GetObjectAt(CellStruct const & cell, CoordStruct const & coords) const
{
	return GetCellAt(cell)->GetSomeObject(coords, false);
}

#include "rules/rulesclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

// gamemd 0x4ADCD0 DisplayClass::UpdateAllSight(bool, bool) (?)
void DisplayClass::UpdateAllSight(bool skipBuildings, bool unused)
{
	int const count = TechnoClass::Array.Count; // read once
	for (int i = 0; i < count; ++i) {
		TechnoClass * const techno = TechnoClass::Array.Items[i];
		if (techno == nullptr || techno->InLimbo) {
			continue;
		}
		if (techno->WhatAmI() == AbstractType::Building && skipBuildings) {
			continue;
		}
		// The owner is read without a null check throughout.
		if (techno->Owner->IsControlledByCurrentPlayer()) {
			if (!techno->DiscoveredByCurrentPlayer) {
				continue;
			}
			techno->UpdateSight(false, false, false, nullptr, 0);
			CoordStruct const coords = techno->Location;
			// (The map object by its address, 0x87F7E8, not `this`.)
			MapClass::Instance.RevealArea3(&coords, 0, techno->LastSightRange + 3, false);
			if (techno->GetTechnoType()->GapGenerator) {
				techno->CreateGap(); // slot 261
			}
			continue;
		}
		if (techno->WhatAmI() == AbstractType::Building && RulesClass::Instance->AllyReveal
			&& techno->Owner->IsAlliedWith(HouseClass::CurrentPlayer)) {
			techno->UpdateSight(false, unused, false, nullptr, 0);
			CoordStruct const coords = techno->Location;
			MapClass::Instance.RevealArea3(&coords, 0, techno->LastSightRange + 3, false);
			continue;
		}
		if (techno->WhatAmI() == AbstractType::Building && techno->GetTechnoType()->RevealToAll
			&& !techno->Owner->IsControlledByCurrentPlayer()) {
			// LIBRARY Delta6 RevealToAll.Radius= (Phobos 0.5).
			int const radius = Library::Points ? Library::Delta6::Reveal_Radius(techno) : 0;
			techno->UpdateSight(false, false, true, HouseClass::CurrentPlayer, radius);
			CoordStruct const coords = techno->Location;
			MapClass::Instance.RevealArea3(&coords, 0, (radius > 0 ? radius : techno->LastSightRange) + 3, false);
			continue;
		}
		if (techno->GetTechnoType()->GapGenerator) {
			techno->CreateGap(); // slot 261
		}
	}
}

// gamemd 0x4ADEE0 DisplayClass::RemoveAllSight(bool, bool) (?)
void DisplayClass::RemoveAllSight(bool skipBuildings, bool unused)
{
	int const count = TechnoClass::Array.Count; // read once
	for (int i = 0; i < count; ++i) {
		TechnoClass * const techno = TechnoClass::Array.Items[i];
		if (techno == nullptr || techno->InLimbo) {
			continue;
		}
		if (techno->WhatAmI() == AbstractType::Building && skipBuildings) {
			continue;
		}
		if (techno->Owner->IsControlledByCurrentPlayer()) {
			if (techno->DiscoveredByCurrentPlayer) {
				techno->vt_entry_48C(false, false, false, nullptr);
				if (techno->GetTechnoType()->GapGenerator) {
					techno->DestroyGap(); // slot 262
				}
			}
			continue;
		}
		if (techno->WhatAmI() == AbstractType::Building && RulesClass::Instance->AllyReveal
			&& techno->Owner->IsAlliedWith(HouseClass::CurrentPlayer)) {
			techno->vt_entry_48C(false, unused, false, nullptr);
			continue;
		}
		if (techno->GetTechnoType()->GapGenerator) {
			techno->DestroyGap(); // slot 262
		}
	}
}

bool DisplayClass::BandJustEnded = false; // 0xA8ED9D

// gamemd 0x4AEAD0 DisplayClass::CancelBand() (?)
void DisplayClass::CancelBand()
{
	if (TacticalClass::Instance != nullptr) {
		TacticalClass::Instance->ClearBand();
	}
	DraggingRectangle = false;
	unknown_bool_11D0 = false;
	BandJustEnded = true;
	SetCursor(0, false); // slot 18
}

// gamemd 0x4AAD20 DisplayClass::RightMouseButtonClick(Point2D *)
void DisplayClass::RightMouseButtonClick(Point2D const * point)
{
	(void)point;
}

// gamemd 0x40D250 DisplayClass::vt_entry_AC(DWORD)
void DisplayClass::vt_entry_AC(int unknown)
{
	(void)unknown;
}

// gamemd 0x4AC310 DisplayClass::LeftMouseButtonClick(Point2D *)
void DisplayClass::LeftMouseButtonClick(Point2D const * point)
{
	if (RepairMode || PowerToggleMode || SellMode) { // +0x11B0, +0x11B2, +0x11B1 (that order)
		return;
	}
	if (CurrentSWTypeIndex != -1 || CurrentBuildingType != nullptr) { // +0x11B8, +0x11A8
		return;
	}
	unknown_bool_11D0 = true; // +0x11D0
	unknown_11D4 = *point;    // +0x11D4
	unknown_11DC = *point;    // +0x11DC
}

// gamemd 0x4AE6F0 DisplayClass::Load(IStream *)
long DisplayClass::Load(IStream * stream)
{
	// The answer is the register the loop leaves: the last layer's.
	long result = 0;
	for (LayerClass & layer : LayerArray) { // 0x8A0360, five of 0x18 bytes
		result = layer.Load(stream); // 0x551B90
	}
	return result;
}

#include "map/mouseclass.h"

// No marker: not a game function (display/displayclass.h).
long DisplayClass::Save_Mouse(IStream * stream)
{
	return MouseClass::Instance.Save(stream); // 0x5BE6D0 on 0x87F7E8
}

// gamemd 0x6AC840 DisplayClass::DisplayClass(NoInitClass const &) (?)
void DisplayClass::ConstructNoInit()
{
	MapClass::ConstructNoInit(); // 0x565190
	SavedMouseColor.R = 0;       // +0x11CC
	SavedMouseColor.G = 0;       // +0x11CD
	SavedMouseColor.B = 0;       // +0x11CE
	// The vtable (0x7E6114) is the language's part.
}

// gamemd 0x4AE720 DisplayClass::Save(IStream *)
long DisplayClass::Save(IStream * stream)
{
	long result = 0;
	for (LayerClass & layer : LayerArray) {
		result = layer.Save(stream); // 0x551B20
		if (static_cast<int>(result) < 0) { // a failed HRESULT (32-bit signed)
			break;
		}
	}
	return result;
}

void * DisplayClass::InfoWindow = nullptr; // 0xB73554

// gamemd 0x4AE6B0 DisplayClass::InitGUI()
void DisplayClass::InitGUI()
{
	if (InfoWindow != nullptr) {
		Platform_CloseWindow(InfoWindow); // user32 CloseWindow, 0x7E13C4
		InfoWindow = nullptr;
	}
}

#include "abstract/abstractclass.h"
#include "trigger/tagclass.h"

#include <cstdint>
#include "building/buildingclass.h"
#include "graphics/surface.h"

// gamemd 0x692300 DisplayClass::ProcessClickCoords(Point2D*, CellStruct*, CoordStruct*, ObjectClass**, BYTE*, BYTE*)
bool DisplayClass::ProcessClickCoords(Point2D const * pixel, CellStruct * cell, CoordStruct * coords, ObjectClass ** object,
	bool * fogged, bool * shrouded) const
{
	// The cell at 0xB05658 and the position at 0xB05678: zero, set only by
	// their initializers (0x6921F0, 0x692200).
	static CellStruct const NoCell{0, 0};
	static CoordStruct const NoCoords{0, 0, 0};
	*object = nullptr;
	*cell = NoCell;
	*coords = NoCoords;
	*fogged = false;
	*shrouded = false;
	if (pixel->X < 0 || pixel->Y < 0) {
		return false;
	}
	TacticalClass const * tactical = TacticalClass::Instance;
	if (tactical != nullptr) {
		Point2D const screen{pixel->X + DSurface::ViewBounds.X, pixel->Y + DSurface::ViewBounds.Y};
		CellStruct found;
		*cell = *tactical->CoordsToCell(&found, &screen);
	} else {
		*cell = NoCell;
	}
	// The tactical view is read again for each step.
	tactical = TacticalClass::Instance;
	if (tactical != nullptr) {
		Point2D const screen{pixel->X + DSurface::ViewBounds.X, pixel->Y + DSurface::ViewBounds.Y};
		CoordStruct found;
		*coords = *tactical->ClientToCoords(&found, screen);
	} else {
		*coords = NoCoords;
	}
	if (TacticalClass::Instance == nullptr) {
		return false;
	}
	// The map object by its address (0x87F7E8), not `this`, throughout.
	MapClass & map = MapClass::Instance;
	if (!map.CoordinatesLegal(*coords)) {
		return false;
	}
	CoordStruct center{cell->X * 256 + 128, cell->Y * 256 + 128, 0};
	center.Z = map.GetZPos(center);
	*shrouded = map.IsLocationShrouded(center) && Game::hWnd != nullptr;
	*fogged = false;
	if ((ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::FogOfWar)) != 0) {
		ObjectClass * const building = map.GetTargetCell(Point2D{center.X, center.Y})->GetBuilding();
		if (building != nullptr) {
			*fogged = static_cast<BuildingClass *>(building)->IsFogged; // +0x6E7
		} else {
			*fogged = map.IsLocationFogged(center) && Game::hWnd != nullptr;
		}
	}
	if (*shrouded || *fogged) {
		return true;
	}
	*object = TacticalClass::Instance->GetObjectAt(pixel);
	TechnoClass * const techno = AbstractClass::AsTechno(*object);
	// The current player is read without a null check (twice below).
	if (techno != nullptr && !techno->IsOwnedByCurrentPlayer) {
		bool hidden = false;
		if (techno->CloakState == 2) {
			int const player = HouseClass::CurrentPlayer->ArrayIndex;
			CoordStruct where;
			techno->GetCoords(&where); // slot 18
			if (!map.GetTargetCell(Point2D{where.X, where.Y})->IsSensedByHouse(player)) {
				hidden = true;
			}
		}
		if (!hidden && techno->GetTechnoType()->Invisible) { // slot 33
			hidden = true;
		}
		if (hidden) {
			*object = nullptr;
		}
	}
	if (*object == nullptr || (*object)->WhatAmI() != AbstractType::Building) {
		return true;
	}
	BuildingClass * const building = static_cast<BuildingClass *>(*object);
	if (building->IsOwnedByCurrentPlayer) {
		return true;
	}
	bool hidden = false;
	if (building->Translucency == 0xF) {
		// The cell is asked of the techno found above (the same object).
		int const player = HouseClass::CurrentPlayer->ArrayIndex;
		CoordStruct where;
		techno->GetCoords(&where);
		if (!map.GetTargetCell(Point2D{where.X, where.Y})->IsSensedByHouse(player)) {
			hidden = true;
		}
	}
	if (!hidden && building->Type->InvisibleInGame) { // +0x1701
		hidden = true;
	}
	if (hidden) {
		*object = nullptr;
	}
	return true;
}

#include "game/initialvalues.h"
#include "map/mapclass.h"
#include "radar/radarclass.h"
#include "ui/wwmouseclass.h"

namespace {

// The zero cell at 0x8A03F8 (storage nothing initializes): no placement.
bool IsZeroCell(CellStruct const & cell)
{
	return cell.X == InitialValues::g_8a03f8 && cell.Y == InitialValues::g_8a03fa;
}

} // namespace

// gamemd 0x4A9070 DisplayClass::PassesShroudCheck(ObjectTypeClass *, int, CellStruct const *, CellStruct const *) const (?)
bool DisplayClass::PassesShroudCheck(ObjectTypeClass * type, int houseIndex, CellStruct const * foundation,
	CellStruct const * center) const
{
	HouseClass const * const player = HouseClass::CurrentPlayer; // 0xA83D4C
	if constexpr (Fixes::Enabled) {
		// FIX ShroudCheckNoPlayer: the executable reads the current
		// player's ArrayIndex unchecked (none: a fault); this passes
		// then.
		if (player == nullptr) {
			return true;
		}
	}
	if (houseIndex != player->ArrayIndex) { // +0x30
		return true;
	}
	if (Unsorted::ArmageddonMode || foundation == nullptr || IsZeroCell(*center)) { // 0xA8ED6B
		return true;
	}
	if (type == nullptr || type->WhatAmI() != AbstractType::BuildingType) { // slot 11
		return true;
	}
	BuildingTypeClass const * const building = static_cast<BuildingTypeClass const *>(type);
	int const height = building->GetFoundationHeight(false); // 0x45ECA0
	int const width = building->GetFoundationWidth();        // 0x45EC90
	int const left = center->X;
	int const top = center->Y;
	for (int x = left; x < left + width; ++x) {
		for (int y = top; y < top + height; ++y) {
			CoordStruct coords{static_cast<short>(x) * 0x100 + 0x80, static_cast<short>(y) * 0x100 + 0x80, 0};
			coords.Z = MapClass::Instance.GetZPos(coords); // 0x578080
			if (MapClass::Instance.IsLocationShrouded(coords)) { // 0x586360
				return building->ToTile != nullptr; // +0xE58
			}
		}
	}
	return true;
}

// gamemd 0x4A91B0 DisplayClass::SetCursorPos(CellStruct *, CellStruct const *) (?)
CellStruct * DisplayClass::SetCursorPos(CellStruct * result, CellStruct const * cell)
{
	CellStruct where = *cell;
	if (IsZeroCell(where)) {
		Point2D mouse{};
		WWMouseClass::Instance->GetCoords(&mouse); // 0x887640, slot 13
		RectangleStruct const & view = DSurface::ViewBounds; // 0x886FA0
		if (mouse.X < view.X || mouse.X >= view.X + view.Width || mouse.Y < view.Y || mouse.Y >= view.Y + view.Height) {
			WWMouseClass::Instance->GetCoords(&mouse);
			Point2D const relative{mouse.X - view.X, mouse.Y - view.Y};
			CellStruct found{};
			where = *TacticalClass::Instance->CoordsToCell(&found, &relative); // 0x887324, 0x6D6590
		} else {
			WWMouseClass::Instance->GetCoords(&mouse);
			CellStruct found{};
			CellStruct const under = *RadarClass::Instance.CellAtPixel(&found, &mouse); // 0x653760 on 0x87F7E8
			if (!IsZeroCell(under)) {
				where = under;
			}
		}
	}

	if (CurrentFoundation_Data == nullptr) { // +0x117C
		*result = CurrentFoundation_CenterCell; // +0x1174
		CurrentFoundation_CenterCell = where;
		return result;
	}
	if (!Unsorted::ArmageddonMode) { // 0xA8ED6B
		CellStruct const corner = where + CurrentFoundation_TopLeftOffset; // +0x1178, 16-bit sums
		CellStruct adjusted{};
		CellStruct const * const answer =
			TacticalClass::Instance->GetPlacementCell(&adjusted, &corner, CurrentFoundation_Data); // 0x6DA360
		where = CellStruct{static_cast<short>(answer->X - CurrentFoundation_TopLeftOffset.X),
			static_cast<short>(answer->Y - CurrentFoundation_TopLeftOffset.Y)};
	}
	if (where.X == CurrentFoundation_CenterCell.X && where.Y == CurrentFoundation_CenterCell.Y) {
		*result = where;
		return result;
	}

	CellStruct const old = CurrentFoundation_CenterCell;
	if (CurrentFoundation_Data != nullptr) {
		if (!IsZeroCell(CurrentFoundation_CenterCell)) {
			CellStruct const corner = CurrentFoundation_CenterCell + CurrentFoundation_TopLeftOffset;
			MarkFoundation(&corner, false); // 0x4A95A0
		}
		if (!IsZeroCell(where)) {
			CellStruct const corner = where + CurrentFoundation_TopLeftOffset;
			MarkFoundation(&corner, true);
		}
	}
	CurrentFoundation_CenterCell = where;
	CellStruct const corner = CurrentFoundation_CenterCell + CurrentFoundation_TopLeftOffset;
	PlacementNearBase = PassesProximityCheck(CurrentBuildingType, CurrentBuildingOwnerArrayIndex, // +0x11A8, +0x11AC
		CurrentFoundation_Data, &corner); // 0x4A8EB0; +0x1180
	PlacementUnshrouded = PassesShroudCheck(CurrentBuildingType, CurrentBuildingOwnerArrayIndex,
		CurrentFoundation_Data, &corner); // 0x4A9070; +0x1181
	*result = old;
	return result;
}

// gamemd 0x6D1800 DisplayClass::GetToolTip(unsigned int)
WideChar const * DisplayClass::GetToolTip(unsigned id)
{
	// The executable passes its own `this` on: the map object is the
	// sidebar too, whose layer is TabClass::Instance here.
	return TabClass::Instance.GetToolTip(id); // 0x6AC210
}

#include "platform/wprintf.h"
#include "text/stringtable.h"
#include "ui/tooltipmanager.h"

#include <cstdarg>

WideChar DisplayClass::CellTipBuffer[100] = {}; // 0x8A0630

namespace {

// swprintf (0x7CA564) into CellTipBuffer; unbounded in the original, cut
// at the buffer's end here.
void FormatCellTip(WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(DisplayClass::CellTipBuffer, 100, format, args);
	va_end(args);
}

} // namespace

// gamemd 0x4AE4F0 DisplayClass::GetCellToolTip(unsigned int) (?)
WideChar const * DisplayClass::GetCellToolTip(unsigned id)
{
	int const which = static_cast<int>(id); // compared as signed
	if (which < 500 || which > 900) {
		return nullptr;
	}
	// Slot 26 (+0x68) of `this`: ScrollClass's entry (0x693060), reached
	// through the scroll layer's Instance, the one map object (no virtuals
	// in this tree; map/mouseclass.h).
	if (ScrollClass::Instance.DraggingInProgress()) {
		return nullptr;
	}
	Point2D mouse;
	WWMouseClass::Instance->GetCoords(&mouse); // 0x887640; slot 13
	Point2D const pixel{mouse.X - DSurface::ViewBounds.X, mouse.Y - DSurface::ViewBounds.Y}; // 0x886FA0, 0x886FA4
	CellStruct cell;
	CoordStruct coords;
	ObjectClass * object;
	bool fogged;
	bool shrouded; // the original writes it over its own argument
	Instance.ProcessClickCoords(&pixel, &cell, &coords, &object, &fogged, &shrouded); // 0x692300 on 0x87F7E8
	if (ToolTipManager::DebugCellTips) { // 0xA8F7D8
		FormatCellTip(u"(%d,%d)", coords.X / 256, coords.Y / 256); // 0x8201C4
		return CellTipBuffer;
	}
	CellClass const * const here = MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y}); // 0x565730
	if ((here->AltFlags & static_cast<unsigned>(AltCellFlag::Mapped)) == 0 && Game::hWnd != nullptr) { // +0x12C; 0xB73550
		return StringTable::LoadString("TXT_SHADOW", nullptr, "D:\\ra2mdpost\\Display.CPP", 0x13B8); // 0x82019C, 0x8201A8
	}
	if (object == nullptr) {
		return nullptr;
	}
	if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) { // +0x14
		object->GetUIName(); // slot 36, the answer dropped
		return GetCellAt(cell)->GetUIName(); // 0x5657A0; 0x484FF0
	}
	TechnoClass * const techno = static_cast<TechnoClass *>(object);
	if (!techno->IsOwnedByCurrentPlayer) { // +0x41A
		if (techno->CloakState == 2) { // +0x220
			CoordStruct where;
			techno->GetCoords(&where); // slot 18
			CellClass const * const at = MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y}); // 0x565730
			if (!at->IsSensedByHouse(HouseClass::CurrentPlayer->ArrayIndex)) { // 0x4870D0; 0xA83D4C +0x30
				return nullptr;
			}
		}
		if (techno->GetTechnoType()->Invisible) { // slot 33; +0xC9A
			return nullptr;
		}
	}
	// LIBRARY Gamma7 EnemyUIName= (Ares 0.B); Delta3 for every TechnoType (Phobos 0.3).
	return Library::Points ? Library::Delta3::Enemy_Name(techno, Library::Gamma7::Shown_Name(techno, techno->GetUIName()))
		: techno->GetUIName(); // slot 36
}

// gamemd 0x4AE6D0 Default_Window_Proc(HWND, UINT, WPARAM, LPARAM) (?)
long OPENYR_CALLBACK Default_Window_Proc(void * window, unsigned message, unsigned long wParam, long lParam)
{
	return Platform_DefWindowProc(window, message, wParam, lParam); // 0x7E1394
}

namespace {

// Little-endian stores and loads at any byte address of a packed buffer.
template<class T>
void Put(unsigned char * where, T value)
{
	std::memcpy(where, &value, sizeof(T));
}

template<class T>
T Get(unsigned char const * where)
{
	T value;
	std::memcpy(&value, where, sizeof(T));
	return value;
}

} // namespace

// gamemd 0x4ADA30 DisplayClass::Pack_State(void *) const (?)
int DisplayClass::Pack_State(void * buffer) const
{
	unsigned char * const start = static_cast<unsigned char *>(buffer);
	Put<int>(start + 0x00, ScenarioClass::Instance->Theater); // 0xA8B230, +0x1258
	Put<RectangleStruct>(start + 0x04, MapRect);              // +0xEC
	Put<RectangleStruct>(start + 0x14, VisibleRect);          // +0xFC
	unsigned char * out = start + 0x28;
	int waypoints = 0;
	for (int index = 0; index < 0x2BE; ++index) {
		if (ScenarioClass::Instance->IsDefinedWaypoint(index)) { // 0x68BD80
			Put<int>(out, index);
			CellStruct cell{};
			ScenarioClass::Instance->GetWaypointCoords(&cell, index); // 0x68BCC0
			short const y = cell.Y;
			ScenarioClass::Instance->GetWaypointCoords(&cell, index);
			Put<int>(out + 4, cell.X + y * 1000);
			out += 8;
			++waypoints;
		}
	}
	Put<int>(start + 0x24, waypoints);
	unsigned char * const cellCount = out;
	out += 4;
	int cells = 0;
	DisplayClass & self = const_cast<DisplayClass &>(*this); // the walk's state is the map's
	self.CellIteratorReset();                                 // 0x578350
	for (CellClass * cell = self.CellIteratorNext(); cell != nullptr; cell = self.CellIteratorNext()) { // 0x578290
		Put<CellStruct>(out + 0x00, cell->MapCoords);         // +0x24
		Put<int>(out + 0x04, cell->IsoTileTypeIndex);         // +0x38
		out[0x08] = static_cast<unsigned char>(cell->SubTileIndex); // +0x11A
		out[0x09] = static_cast<unsigned char>(cell->Level);        // +0x11B
		out[0x0A] = cell->SlopeIndex;                               // +0x11C
		Put<int>(out + 0x0B, cell->OverlayTypeIndex);         // +0x44
		out[0x0F] = cell->OverlayData;                        // +0x11E
		out[0x10] = static_cast<unsigned char>(cell->IsIceGrowthAllowed); // +0x119
		std::uint32_t type = 0;
		if (cell->AttachedTag != nullptr && cell->AttachedTag->Type != nullptr) { // +0x3C, +0x24
			// Modelling: the pointer's low 32 bits (the whole pointer in
			// the executable).
			type = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(cell->AttachedTag->Type));
		}
		Put<std::uint32_t>(out + 0x11, type);
		out += 0x15;
		++cells;
	}
	Put<int>(cellCount, cells);
	return static_cast<int>(out - start);
}

// gamemd 0x4ADBA0 DisplayClass::Unpack_State(void const *) (?)
void DisplayClass::Unpack_State(void const * buffer)
{
	unsigned char const * const start = static_cast<unsigned char const *>(buffer);
	ScenarioClass::Instance->Theater = Get<int>(start + 0x00); // 0xA8B230, +0x1258
	MapRect = Get<RectangleStruct>(start + 0x04);              // +0xEC
	VisibleRect = Get<RectangleStruct>(start + 0x14);          // +0xFC
	unsigned char const * in = start + 0x28;
	for (int left = Get<int>(start + 0x24); left > 0; --left) {
		int const index = Get<int>(in);
		int const packed = Get<int>(in + 4);
		in += 8;
		CellStruct cell{};
		cell.X = static_cast<short>(packed % 1000);
		cell.Y = static_cast<short>(packed / 1000);
		ScenarioClass::Instance->SetWaypoint(index, cell); // 0x68BF50
	}
	in += 4; // the cell count, not read
	CellIteratorReset(); // 0x578350
	for (CellClass * cell = CellIteratorNext(); cell != nullptr; cell = CellIteratorNext()) { // 0x578290
		cell->IsoTileTypeIndex = Get<int>(in + 0x04);                   // +0x38
		cell->SubTileIndex = static_cast<char>(in[0x08]);               // +0x11A
		cell->Level = static_cast<char>(in[0x09]);                      // +0x11B
		cell->SlopeIndex = in[0x0A];                                    // +0x11C
		cell->OverlayTypeIndex = Get<int>(in + 0x0B);                   // +0x44
		cell->OverlayData = in[0x0F];                                   // +0x11E
		cell->IsIceGrowthAllowed = in[0x10] != 0;                       // +0x119 (a byte copy)
		in += 0x15;
	}
}
