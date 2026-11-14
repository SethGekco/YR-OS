#include "overlay/overlayclass.h"

#include "cell/cellclass.h"
#include "overlaytype/overlaytypeclass.h"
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
long OverlayClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 0E272DC7, 11D19C0F, A00009B7, D1AFDD24.
	*id = ClassID{0x0E272DC7u, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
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
long OverlayClass::Load(IStream * stream)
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
long OverlayClass::Save(IStream * stream, int clearDirty)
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
	// answer). Deliberate change: a type not in the array gives -1 there and
	// the executable reads Items[-1] (and, for ore, TiberiumClass Items[-1]);
	// here nothing is drawn.
	int const index = OverlayTypeClass::Array.FindItemIndex(Type); // 0xA83D84, count 0xA83D90
	if (index < 0) {
		return;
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
