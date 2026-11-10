#include "display/displayclass.h"

#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "object/objectclass.h"

DisplayClass DisplayClass::Instance;
MapClass & MapClass::Instance = DisplayClass::Instance;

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
	// of the list, reading past the end of a shorter one. Nothing reads the
	// buffer beyond the end marker, so the copy stops there here; a list
	// with no marker in its first 119 cells gets one in the last slot
	// (deliberate: the original's readers would run off the buffer).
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
	// the list, reading past the end of a shorter one. Nothing reads the
	// buffer beyond the end marker, so the copy stops there here; a list
	// with no marker in its first 49 cells gets one in the last slot
	// (deliberate, as in SetActiveFoundation: the original's readers would
	// run off the buffer).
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
			if (owner->ArrayIndex == houseIndex && neighbourType->BaseNormal) {
				passes = true;
			}
			if (Unsorted::BuildOffAlly && owner->IsAlliedWith(HouseClass::ArrayItems[houseIndex])
				&& neighbourType->EligibileForAllyBuilding) {
				passes = true;
			}
		}
	}
	return passes;
}

LayerClass LayerArray[5];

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
