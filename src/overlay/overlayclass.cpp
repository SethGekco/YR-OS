#include "overlay/overlayclass.h"

#include "cell/cellclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/fixes.h"
#include "saveload/classids.h"
#include "types/tiberiumclass.h"
#include "types/technotypeclass.h"

// gamemd 0x5FDD20 OverlayClass::GetTiberiumType(int)
int OverlayClass::GetTiberiumType(int overlayIndex)
{
	if (overlayIndex == -1) {
		return -1;
	}
	OverlayTypeClass const * const overlay = OverlayTypeClass::Array.Items[overlayIndex];
	if (!overlay->Tiberium) {
		return -1;
	}
	int const count = TiberiumClass::Array.Count;
	for (int i = 0; i < count; ++i) {
		TiberiumClass const * const tiberium = TiberiumClass::Array.Items[i];
		int const first = tiberium->Image->ArrayIndex;
		int const slopes = first + tiberium->NumImages;
		if ((first <= overlayIndex && overlayIndex < slopes)
			|| (slopes <= overlayIndex && overlayIndex < slopes + tiberium->NumSlopes)) {
			return tiberium->ArrayIndex;
		}
	}
	// The debug log "Overlay %s not really tiberium" (the type's ID copied
	// to the stack) goes through the logging thunk at 0x4068E0; nothing to
	// keep.
	return 0;
}

// gamemd 0x5FDCC0 OverlayClass::GetDrawOffset(Point2D *, int) (?)
Point2D * OverlayClass::GetDrawOffset(Point2D * result, int overlayIndex)
{
	OverlayTypeClass const * const type = OverlayTypeClass::Array.Items[overlayIndex]; // 0xA83D84
	int y = 0;
	// The type's own index (+0x294) is compared here, the argument below:
	// type 0x7E listed at its own place is moved by both.
	if (type->Tiberium || type->Wall || type->ArrayIndex == 0x7E || type->Crate) { // +0x2A9, +0x2A8, +0x294, +0x2AA
		y = -12;
	}
	if (type->Land == LandType::Railroad) { // +0x298 == 9
		--y;
	}
	if (overlayIndex == 0x7E) {
		--y;
	}
	result->X = 0;
	result->Y = y;
	return result;
}

// gamemd 0x5FDF10 OverlayClass::GetClassID(CLSID *) const
long OPENYR_SYSTEM_CALL OverlayClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 0E272DC7, 11D19C0F, A00009B7, D1AFDD24.
	*id = ClassIds::Overlay;
	return 0;
}

// gamemd 0x5FDDE0 OverlayClass::GetType() const
ObjectTypeClass * OverlayClass::GetType() const
{
	return Type;
}

#include "game/initialvalues.h"
#include "map/mapclass.h"

DynamicVectorClass<OverlayClass *> & OverlayClass::Array = InitialValues::OverlayClass_Array;
int OverlayClass::PlacingOwnerIndex = -1; // 0x8333BC

// gamemd 0x5FC380 OverlayClass::OverlayClass(OverlayTypeClass *, CellStruct const &, int)
OverlayClass::OverlayClass(OverlayTypeClass * type, CellStruct const & mapCoords, int ownerIndex)
	: Type(type)
{
	Create_ID();
	Array.AddItem(this);
	if (mapCoords.X != 0 || mapCoords.Y != 0) {
		PlacingOwnerIndex = ownerIndex;
		CoordStruct const coords{mapCoords.X * 256 + 128, mapCoords.Y * 256 + 128, 0};
		// OverlayClass::Unlimbo, inlined in the executable (the cell's
		// terrain check, then ObjectClass's body with facing 0); the
		// answer is dropped.
		OverlayClass::Unlimbo(coords, DirType::North);
		PlacingOwnerIndex = -1;
	}
}

#include "game/globals.h"
#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

// gamemd 0x5FC4D0 OverlayClass::~OverlayClass()
// gamemd 0x5FDF70 OverlayClass::~OverlayClass() (deleting)
OverlayClass::~OverlayClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	OverlayClass * const self = this;
	int const index = Array.FindItemIndex(self); // 0xA8EC50
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	if (Game::IsActive) { // 0xA8E9A0
		ObjectClass::Limbo(); // 0x5F4D30, a direct call
	}
	Type = nullptr; // +0xAC
	// ObjectClass::~ObjectClass (0x5F3B80) follows.
}

// gamemd 0x5FD8F0 OverlayClass::Load(IStream *)
long OPENYR_SYSTEM_CALL OverlayClass::Load(IStream * stream)
{
	long const result = ObjectClass::Load(stream); // 0x5F5E80
	if (static_cast<int>(result) >= 0) {
		// The no-init constructor (0x5F3B50) and the four vtable words
		// come first in the original: nothing to do here.
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Type)); // 0x6CF240 on 0xB0C110; +0xAC
	}
	return result;
}

// gamemd 0x5FD950 OverlayClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL OverlayClass::Save(IStream * stream, int clearDirty)
{
	return Internal_Save(stream, clearDirty); // 0x410320
}

void OverlayClass::Pack_Image(unsigned char * image) const
{
	ObjectClass::Pack_Image(image);
	if (Size() < 0xB0) {
		return;
	}
	TriggerImage::Put32(image, 0xAC, TriggerImage::IdOf(Type));
}

void OverlayClass::Unpack_Image(unsigned char const * image)
{
	ObjectClass::Unpack_Image(image);
	if (Size() < 0xB0) {
		return;
	}
	// The saved game's id; Load hands it to the swizzle manager.
	Type = TriggerImage::FromId<OverlayTypeClass>(TriggerImage::Get32(image, 0xAC));
}

// gamemd 0x5FD270 OverlayClass::Unlimbo(CoordStruct const &, DirType)
bool OverlayClass::Unlimbo(CoordStruct const & coords, DirType facing)
{
	CellStruct const cell{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
	if (MapClass::Instance.GetCellAt(cell)->GetTerrain(false) != nullptr) {
		return false;
	}
	return ObjectClass::Unlimbo(coords, facing);
}

#include "animtype/animtypeclass.h"
#include "convert/colorscheme.h"
#include "drawing/shapedraw.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "lighting/lightconvertclass.h"
#include "tactical/tacticalclass.h"

// gamemd 0x5FD970 OverlayClass::DrawAgain(Point2D const &, RectangleStruct const &) const
void OverlayClass::DrawAgain(Point2D const & location, RectangleStruct const & bounds) const
{
	SHPStruct * const image = Type->GetImage(); // slot 39
	int const lift = TacticalClass::AdjustForZ(MapClass::Instance.GetZPos(Location)); // +0x9C; 0x578080, 0x6D20E0
	// The type's place in OverlayTypeClass::Array, searched inline (twice
	// in the executable, the second time for GetTiberiumType: the same
	// answer); a type not in the array gives -1.
	int const index = OverlayTypeClass::Array.FindItemIndex(Type); // 0xA83D84, count 0xA83D90
	if constexpr (Fixes::Enabled) {
		// FIX OverlayDrawNotInArray: for a type not in the array the
		// executable reads Items[-1] (and, for ore, TiberiumClass's
		// Items[-1]), words that are no type; this draws nothing.
		if (index < 0) {
			return;
		}
	}
	// GetDrawOffset (0x5FDCC0) inlined; X is always 0.
	Point2D offset;
	GetDrawOffset(&offset, index);
	Point2D point{location.X, location.Y + offset.Y + DSurface::ViewBounds.Y}; // 0x886FA4
	int const zAdjust = -2 - lift;

	if (Type->Tiberium) { // +0x2A9
		TiberiumClass const * const ore = TiberiumClass::Array.Items[GetTiberiumType(index)]; // 0x5FDD20; 0xB0F4EC
		ConvertClass * const convert = ColorScheme::Array.Items[ore->Color]->LightConvert; // +0xC0; 0xB054D4, +0x30C
		SHPStruct * shape = OverlayTypeClass::Array.Items[ore->Image->ArrayIndex]->GetImage(); // +0xE0, +0x294; slot 39
		if (shape == nullptr && Type->CellAnim != nullptr) { // +0x29C
			shape = Type->CellAnim->GetImage(); // slot 39
		}
		CC_Draw_Shape(DSurface::Temp, convert, shape, 0, &point, &bounds, 0xE00, nullptr, zAdjust, 0, 1000, 0, // 0x4AED70
			nullptr, 0, 0, 0);
		return;
	}

	if (Type->IsVeins) { // +0x2AE
		if (Type->ArrayIndex == 0xA7) { // +0x294
			point.Y -= 0x26;
		}
		ConvertClass * const convert = ColorScheme::Array.Items[HouseClass::CurrentPlayer->ColorSchemeIndex]->LightConvert; // 0xA83D4C, +0x16054
		CellClass const * const cell = MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y}); // 0x565730
		CC_Draw_Shape(DSurface::Temp, convert, image, 0, &point, &bounds, 0xE00, nullptr, zAdjust, 0, // 0x4AED70
			static_cast<short>(cell->Intensity_Terrain), 0, nullptr, 0, 0, 0); // +0x10C
		return;
	}

	CellClass * cell;
	CellStruct under{static_cast<short>(Location.X / 256), static_cast<short>(Location.Y / 256)};
	if (MapClass::Instance.CoordinatesLegal(under)) { // 0x568300
		cell = MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y}); // 0x565730
	} else {
		// The cell under the screen point. The executable asks CoordsToCell
		// (0x6D6590) a second time for GetCellAt; the answer is the same.
		CellStruct const & onScreen = *TacticalClass::Instance->CoordsToCell(&under, &point); // 0x887324
		if (MapClass::Instance.CoordinatesLegal(onScreen)) {
			cell = MapClass::Instance.GetCellAt(onScreen); // 0x5657A0
		} else {
			// The executable's fallback: X 1, Y the map's width (MapRect at
			// +0xEC, Width at 0x87F8DC).
			cell = MapClass::Instance.GetCellAt(CellStruct{1, static_cast<short>(MapClass::Instance.MapRect.Width)});
		}
	}
	CC_Draw_Shape(DSurface::Temp, cell->LightConvert, image, 0, &point, &bounds, 0xE00, nullptr, zAdjust, 0, // +0x34; 0x4AED70
		static_cast<short>(cell->Intensity_Terrain), 0, nullptr, 0, 0, 0); // +0x10C
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for OverlayClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4EFCB0 VectorClass<OverlayClass *>::~VectorClass() (deleting)
// gamemd 0x4EFD00 DynamicVectorClass<OverlayClass *>::~DynamicVectorClass() (deleting)
template VectorClass<OverlayClass *>::~VectorClass();
// gamemd 0x4EB000 VectorClass<OverlayClass *>::operator==(VectorClass<OverlayClass *> const &) const
template bool VectorClass<OverlayClass *>::operator==(VectorClass<OverlayClass *> const &) const;
// gamemd 0x4EB040 VectorClass<OverlayClass *>::SetCapacity(int, OverlayClass * *)
template bool VectorClass<OverlayClass *>::SetCapacity(int, OverlayClass * *);
// gamemd 0x4EB180 DynamicVectorClass<OverlayClass *>::SetCapacity(int, OverlayClass * *)
template bool DynamicVectorClass<OverlayClass *>::SetCapacity(int, OverlayClass * *);
// gamemd 0x4EB0F0 VectorClass<OverlayClass *>::Clear()
template void VectorClass<OverlayClass *>::Clear();
// gamemd 0x4E8720 DynamicVectorClass<OverlayClass *>::Clear()
template void DynamicVectorClass<OverlayClass *>::Clear();
// gamemd 0x4EB120 VectorClass<OverlayClass *>::FindItemIndex(OverlayClass * const &) const
template int VectorClass<OverlayClass *>::FindItemIndex(OverlayClass * const &) const;
// gamemd 0x4EB230 DynamicVectorClass<OverlayClass *>::FindItemIndex(OverlayClass * const &) const
template int DynamicVectorClass<OverlayClass *>::FindItemIndex(OverlayClass * const &) const;
// gamemd 0x4EB160 VectorClass<OverlayClass *>::GetItemIndex(OverlayClass * const *) const
// gamemd 0x4E8750 VectorClass<OverlayClass *>::GetItemIndex(OverlayClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<OverlayClass *>::GetItemIndex(OverlayClass * const *) const;
// gamemd 0x4E8770 VectorClass<OverlayClass *>::GetItem(int) const
template OverlayClass * VectorClass<OverlayClass *>::GetItem(int) const;

#include "anim/animclass.h"
#include "display/displayclass.h"
#include "library/alpha2.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "terrain/veinholemonsterclass.h"

#include <cstdlib>
#include <vector>

namespace {

// `cell` moved by `offset`, each word on its own (16-bit sums, as the
// original adds them).
CellStruct Moved(CellStruct const & cell, CellStruct const & offset)
{
	return CellStruct{static_cast<short>(cell.X + offset.X), static_cast<short>(cell.Y + offset.Y)};
}

// Function-local statics of Mark, built on first use under the guard bits
// at 0xAC1548 (and given atexit no-ops): where the first of the three head
// cells lies from a bridge head of each of the four kinds (0xAC154C
// concrete, 0xAC155C wood, the same values), and the three cells across a
// span for each axis (0xAC1588 concrete, 0xAC15A0 wood, the same values).
// They never change once built: constants here.
CellStruct const HeadOffsets[4] = {{0, -1}, {0, -1}, {-1, 0}, {-1, 0}};
CellStruct const SpanOffsets[2][3] = {{{-1, 0}, {0, 0}, {1, 0}}, {{0, -1}, {0, 0}, {0, 1}}};

// The tables of one kind of bridge head, by the head's kind (its type
// index less the first head's).
struct BridgeHeadTables
{
	int Along[4];      // the direction the three head cells run
	int HeadPiece[4];  // the overlay the head cells get
	int Toward[4];     // the direction the other head lies in
	int SpanPiece[2];  // the first of the axis's four span overlays
	int OtherHead[4];  // by Toward / 2: the other head's overlay
};

BridgeHeadTables const ConcreteHeads{
	{4, 4, 2, 2},       // 0x8333C0
	{92, 94, 96, 98},   // 0x8333D0
	{6, 2, 4, 0},       // 0x8333E0
	{83, 74},           // 0x8333F0
	{96, 92, 98, 94}};  // 0x8333F8

BridgeHeadTables const WoodHeads{
	{4, 4, 2, 2},          // 0x833408
	{223, 225, 227, 229},  // 0x833418
	{6, 2, 4, 0},          // 0x833428
	{214, 205},            // 0x833438
	{227, 223, 229, 225}}; // 0x833440

// A bridge head of kind `kind` at `cell`: when the three cells from the
// head (HeadOffsets, along Along) are all without overlay, they get the
// head's pieces (data 0, 1, 2; attributes redone). Then the cells from
// the head toward the other one (Toward) are walked while legal until one
// holds the other head's overlay with data 1; from the cell before it back
// to the first head, max(|dx|, |dy|) steps, three cells across get random
// span pieces of the axis (the scenario's generator, & 3) with data 0, 1,
// 2. Inline in Mark (twice, once per table) in the original.
void LayBridgeHead(CellStruct const & cell, int kind, BridgeHeadTables const & tables)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	CellStruct const start = Moved(cell, HeadOffsets[kind]);
	CellStruct const & along = Unsorted::AdjacentCell[tables.Along[kind] & 7]; // 0x89F688
	bool empty = true;
	CellStruct position = start;
	for (int i = 0; i < 3; ++i) {
		if (map.GetCellAt(position)->OverlayTypeIndex != -1) { // +0x44
			empty = false;
		}
		position = Moved(position, along);
	}
	if (!empty) {
		return;
	}
	position = start;
	for (int i = 0; i < 3; ++i) {
		CellClass * const piece = map.GetCellAt(position);
		piece->OverlayTypeIndex = tables.HeadPiece[kind];
		piece->OverlayData = static_cast<unsigned char>(i); // +0x11E
		piece->RecalcAttributes(-1); // 0x47D2B0
		position = Moved(position, along);
	}
	int const toward = tables.Toward[kind];
	CellStruct const & ahead = Unsorted::AdjacentCell[toward & 7];
	position = Moved(cell, ahead);
	int const otherHead = tables.OtherHead[toward / 2];
	bool found = false;
	if (!map.CoordinatesLegal(position)) { // 0x568300
		return;
	}
	while (!found) {
		CellClass const * const there = map.GetCellAt(position);
		if (there->OverlayTypeIndex == otherHead && there->OverlayData == 1) {
			found = true;
		} else {
			position = Moved(position, ahead);
		}
		if (!map.CoordinatesLegal(position)) {
			break;
		}
	}
	if (!found) {
		return;
	}
	int const back = (toward - 4) & 7;
	CellStruct const & step = Unsorted::AdjacentCell[back];
	position = Moved(position, step);
	int count = std::abs(position.Y - start.Y);
	int const dx = std::abs(position.X - start.X);
	if (dx > count) {
		count = dx;
	}
	if (count <= 0) {
		return;
	}
	int const axis = (back & 3) / 2;
	do {
		for (int i = 0; i < 3; ++i) {
			CellClass * const span = map.GetCellAt(Moved(position, SpanOffsets[axis][i]));
			span->OverlayTypeIndex = (ScenarioClass::Instance->Random.Random() & 3) + tables.SpanPiece[axis]; // 0xA8B230; +0x218; 0x65C780
			span->OverlayData = static_cast<unsigned char>(i);
			span->RecalcAttributes(-1);
		}
		position = Moved(position, step);
	} while (--count != 0);
}

} // namespace

// gamemd 0x5FC570 OverlayClass::Mark(MarkType)
// From the disassembly (the pseudocode loses the cells on the stack and
// the head cells' stepping).
bool OverlayClass::Mark(MarkType mark)
{
	if (!ObjectClass::Mark(mark)) { // 0x5F5850
		return false;
	}
	if (mark != MarkType::Down && mark != MarkType::ChangeRedraw) {
		return false;
	}
	CellStruct where;
	CellStruct const coords = *GetMapCoords(&where); // slot 110
	MapClass & map = MapClass::Instance;
	CellClass * const cell = map.GetCellAt(coords); // 0x5657A0
	OverlayTypeClass * const type = Type; // +0xAC
	int const index = type->ArrayIndex;   // +0x294
	if (cell->SlopeIndex > 4 && index != 0xB2) { // +0x11C
		return false;
	}
	bool placeGeneral = true;
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 TrainBridgeSet (1.05): a rail bridge overlay is
		// laid as the concrete ones (RAILBRDG1 along X, RAILBRDG2 along
		// Y), then placed as they are.
		if (Library::Alpha2::Is_Rail_Overlay(index)) {
			cell->LayBridge(index == 0x3B ? 0 : 6, true); // 0x47E040
		}
	}
	if (index == 0x18) {
		cell->LayBridge(0, true); // 0x47E040
	} else if (index == 0x19) {
		cell->LayBridge(6, true);
	} else if (index == 0xED) {
		cell->LayWoodBridge(0, true); // 0x47E470
	} else if (index == 0xEE) {
		cell->LayWoodBridge(6, true);
	} else if (index == 0xA7) {
		placeGeneral = false;
		if (VeinholeMonsterClass::IsCellEligibleForVeinHole(cell->MapCoords)) { // 0x74D670; +0x24
			for (int facing = 0; facing < 8; ++facing) {
				CellClass * const around = cell->GetNeighbourCell(static_cast<FacingType>(facing)); // 0x481810
				around->OverlayTypeIndex = 0xB2;
				around->OverlayData = 0;
			}
			cell->OverlayTypeIndex = 0xA7;
			cell->OverlayData = 0;
			GameNew<VeinholeMonsterClass>(&cell->MapCoords); // 0x74C5B0
		}
	} else if (index == 0x7E && Unsorted::ScenarioInit == 0) { // 0xA8E7AC
		placeGeneral = false;
		cell->GrowVeins(); // 0x485AF0
	}
	if (placeGeneral) {
		if (type->Land == LandType::Railroad) { // +0x298
			cell->OverlayData = 0;
			cell->OverlayTypeIndex = type->ArrayIndex;
		} else if (type->Wall) { // +0x2A8
			if (!cell->CanThisExistHere(1, nullptr, nullptr)) { // 0x47C620
				UnInit(); // slot 62
				return false;
			}
			cell->OverlayData = 0;
			cell->OverlayTypeIndex = type->ArrayIndex;
			cell->UpdateWallConnections(true); // 0x480630
			if (Unsorted::ScenarioInit == 0) {
				map.RecalculateZones(cell->MapCoords);    // 0x56D5A0
				map.RecalculateSubZones(cell->MapCoords); // 0x584550
			}
			if (PlacingOwnerIndex != -1) { // 0x8333BC
				cell->WallOwnerIndex = DisplayClass::Instance.CurrentBuildingOwnerArrayIndex; // +0x50; 0x880994
			}
			for (int facing = 0; facing < 8; ++facing) {
				++cell->GetNeighbourCell(static_cast<FacingType>(facing))->BlockedNeighbours; // +0x122
			}
		} else if (index >= 0x7A && index <= 0x7D) {
			LayBridgeHead(coords, index - 0x7A, ConcreteHeads);
		} else if (index >= 0xE9 && index <= 0xEC) {
			LayBridgeHead(coords, index - 0xE9, WoodHeads);
		} else {
			bool clear = true;
			bool bridge = index == 0x18 || index == 0x19 || index == 0xED || index == 0xEE;
			if constexpr (Library::Points) {
				bridge = bridge || Library::Alpha2::Is_Rail_Overlay(index);
			}
			if (Unsorted::ScenarioInit == 0) {
				RulesClass const * const rules = RulesClass::Instance; // 0x8871E0
				if (type == rules->WaterCrateImg) { // +0x100
					clear = cell->IsClearToMove(5, false, false, -1, MovementZone(0), -1, true); // 0x4834A0
				} else if (type == rules->CrateImg || type == rules->WoodCrateImg) { // +0xFC, +0xF8
					clear = cell->IsClearToMove(1, false, false, -1, MovementZone(0), -1, true);
				} else if (!bridge) {
					clear = cell->IsClearToMove(1, true, true, -1, MovementZone(0), -1, true);
					if (index == 0x66 && cell->SlopeIndex > 4) {
						clear = false;
					}
				}
			}
			bool overridden = false;
			if (Unsorted::ScenarioInit == 0 && cell->OverlayTypeIndex != -1) {
				overridden = OverlayTypeClass::Array.Items[cell->OverlayTypeIndex]->Overrides; // 0xA83D84; +0x2B2
			}
			if (!overridden && clear) {
				cell->OverlayTypeIndex = type->ArrayIndex;
				if (!bridge) {
					cell->OverlayData = 0;
				}
				if (type->Land == LandType::Tiberium) {
					cell->OverlayData = 1;
					cell->AdjustTiberium(false); // 0x4818E0
				}
				if (type->Crate) { // +0x2AA
					cell->OverlayData = 0xFF;
				}
			}
			if (type->CellAnim != nullptr) { // +0x29C
				CoordStruct const location = Location; // +0x9C
				int const z = map.GetZPos(location); // 0x578080
				CoordStruct const middle{location.X + 0x180, location.Y + 0x180, z};
				AnimClass * const anim = GameNew<AnimClass>(type->CellAnim, middle, 0, 1, 0x600u, 0, false); // 0x421EA0
				int const ore = cell->GetContainedTiberiumIndex(); // 0x485010
				bool made = true;
				if constexpr (Fixes::Enabled) {
					// FIX OverlayCellAnimAllocNull: the executable writes the
					// animation's colours unchecked, through null when its
					// allocation failed (a fault); this writes nothing then.
					made = anim != nullptr;
				}
				if (ore != -1 && made) {
					TiberiumClass const * const tiberium = TiberiumClass::Array.Items[ore]; // 0xB0F4EC
					if (tiberium != nullptr) {
						anim->LightConvert = ColorScheme::Array.Items[tiberium->Color]->LightConvert; // +0xC0; 0xB054D4; +0x30C; +0xD4
						anim->TintColor = static_cast<short>(cell->Intensity_Normal); // +0x10A, sign-extended; +0xFC
					}
				}
			}
		}
	}
	cell->RecalcAttributes(-1); // 0x47D2B0
	IsOnMap = false; // +0x74
	InLimbo = true;  // +0x81
	UnInit();        // slot 62
	return true;
}

// gamemd 0x5FDDF0 OverlayClass::Rebuild_Veins() (?)
void OverlayClass::Rebuild_Veins()
{
	// The executable gathers the centres in a local
	// DynamicVectorClass<CellClass *> (vtable 0x7ED9BC, growth 1000,
	// AddItem in line); a std::vector keeps the same order.
	std::vector<CellClass *> centres;
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		if (cell->OverlayTypeIndex != 0x7E) { // +0x44
			continue;
		}
		if (cell->OverlayData >= 0x30) { // +0x11E
			centres.push_back(cell);
		}
		cell->OverlayTypeIndex = -1;
		cell->OverlayData = 0;
	}
	for (int i = static_cast<int>(centres.size()) - 1; i >= 0; --i) {
		CellClass * const cell = centres[static_cast<std::size_t>(i)];
		if (cell->CanVeinsGrowHere()) { // 0x485460
			cell->GrowVeins(); // 0x485AF0
		}
	}
}
