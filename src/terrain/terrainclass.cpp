#include "terrain/terrainclass.h"

#include "types/technotypeclass.h"

#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "scenario/scenarioclass.h"

// gamemd 0x71C070 TerrainClass::UnmarkAllOccupationBits(CoordStruct const &)
void TerrainClass::UnmarkAllOccupationBits(CoordStruct const & coords)
{
	// Theater 1 is snow (YRpp TheaterType); the type is read unchecked.
	unsigned const bits = ScenarioClass::Instance->Theater == 1
		? static_cast<unsigned>(Type->SnowOccupationBits)
		: static_cast<unsigned>(Type->TemperateOccupationBits);
	// Leptons to cells, divided by 256 toward zero, then MapClass::GetCellAt.
	CellStruct const cell{
		static_cast<short>((coords.X + ((coords.X >> 31) & 0xFF)) >> 8),
		static_cast<short>((coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8)};
	CellClass * const found = MapClass::Instance.GetCellAt(cell);
	if ((bits & 1) != 0) {
		found->OccupationFlags &= ~0x4u;
	}
	if ((bits & 2) != 0) {
		found->OccupationFlags &= ~0x8u;
	}
	if ((bits & 4) != 0) {
		found->OccupationFlags &= ~0x10u;
	}
}

// gamemd 0x71D310 TerrainClass::GetClassID(ClassID *) const
long TerrainClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x0E272DCE, 0x11D19C0F, 0xA00009B7, 0xD1AFDD24.
	*id = ClassID{0x0E272DCE, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	return 0;
}

// gamemd 0x71CFD0 TerrainClass::PointerExpired(AbstractClass *, bool)
void TerrainClass::PointerExpired(AbstractClass * object, bool removed)
{
	ObjectClass::PointerExpired(object, removed);
	if (reinterpret_cast<AbstractClass *>(Type) == object) {
		Type = nullptr;
	}
}

#include "runtime/crc.h"

// gamemd 0x71CF50 TerrainClass::ComputeCRC(CRCEngine &) const
// The type is read without a check: a terrain object without a type
// faults in the original; here its kind and id are left out.
void TerrainClass::ComputeCRC(CRCEngine & crc) const
{
	ObjectClass::ComputeCRC(crc);
	if (Type != nullptr) {
		crc(static_cast<int>(Type->WhatAmI()));
		crc(Type->Fetch_ID());
	}
	crc(IsBurning);
	crc(IsCrumbling);
	crc(unknown_rect_D0.X);
	crc(unknown_rect_D0.Y);
}

#include "overlaytype/overlaytypeclass.h"
#include "tactical/tacticalclass.h"

// gamemd 0x71D000 TerrainClass::Unlimbo(CoordStruct const &, DirType)
bool TerrainClass::Unlimbo(CoordStruct const & coords, DirType facing)
{
	if (!ObjectClass::Unlimbo(coords, facing)) {
		return false;
	}
	// The cell under `coords`: each coordinate divided by 256 toward zero,
	// read once.
	short const cellX = static_cast<short>(coords.X / 256);
	short const cellY = static_cast<short>(coords.Y / 256);
	for (int i = 0; i < 8; ++i) {
		CellStruct cell;
		cell.X = static_cast<short>(Unsorted::AdjacentCell[i & 7].X + cellX);
		cell.Y = static_cast<short>(Unsorted::AdjacentCell[i & 7].Y + cellY);
		// A byte: it wraps.
		++MapClass::Instance.GetCellAt(cell)->BlockedNeighbours;
	}
	// CoordsToClient writes straight into the object (+0xD8), then the
	// view's corner is added.
	CoordStruct buffer;
	Point2D point{unknown_rect_D0.Width, unknown_rect_D0.Height};
	TacticalClass::Instance->CoordsToClient(GetRenderCoords(&buffer), &point);
	unknown_rect_D0.Width = point.X + TacticalClass::Instance->TacticalPos.X;
	unknown_rect_D0.Height = point.Y + TacticalClass::Instance->TacticalPos.Y;
	// The cell is looked up again for every read and write.
	Point2D const leptons{coords.X, coords.Y};
	CellClass * const under = MapClass::Instance.GetTargetCell(leptons);
	if (under->OverlayTypeIndex != -1 && OverlayTypeClass::ArrayItems[under->OverlayTypeIndex]->Tiberium) {
		under->OverlayTypeIndex = -1;
		under->OverlayData = 0;
	}
	return true;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for TerrainClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4EFDF0 VectorClass<TerrainClass *>::~VectorClass() (deleting)
// gamemd 0x4EFE40 DynamicVectorClass<TerrainClass *>::~DynamicVectorClass() (deleting)
template VectorClass<TerrainClass *>::~VectorClass();
// gamemd 0x4EB4C0 VectorClass<TerrainClass *>::operator==(VectorClass<TerrainClass *> const &) const
template bool VectorClass<TerrainClass *>::operator==(VectorClass<TerrainClass *> const &) const;
// gamemd 0x4EB500 VectorClass<TerrainClass *>::SetCapacity(int, TerrainClass * *)
template bool VectorClass<TerrainClass *>::SetCapacity(int, TerrainClass * *);
// gamemd 0x4EB640 DynamicVectorClass<TerrainClass *>::SetCapacity(int, TerrainClass * *)
template bool DynamicVectorClass<TerrainClass *>::SetCapacity(int, TerrainClass * *);
// gamemd 0x4EB5B0 VectorClass<TerrainClass *>::Clear()
template void VectorClass<TerrainClass *>::Clear();
// gamemd 0x4E87E0 DynamicVectorClass<TerrainClass *>::Clear()
template void DynamicVectorClass<TerrainClass *>::Clear();
// gamemd 0x4EB5E0 VectorClass<TerrainClass *>::FindItemIndex(TerrainClass * const &) const
template int VectorClass<TerrainClass *>::FindItemIndex(TerrainClass * const &) const;
// gamemd 0x4EB6F0 DynamicVectorClass<TerrainClass *>::FindItemIndex(TerrainClass * const &) const
template int DynamicVectorClass<TerrainClass *>::FindItemIndex(TerrainClass * const &) const;
// gamemd 0x4EB620 VectorClass<TerrainClass *>::GetItemIndex(TerrainClass * const *) const
// gamemd 0x4E8810 VectorClass<TerrainClass *>::GetItemIndex(TerrainClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<TerrainClass *>::GetItemIndex(TerrainClass * const *) const;
// gamemd 0x4E8830 VectorClass<TerrainClass *>::GetItem(int) const
template TerrainClass * VectorClass<TerrainClass *>::GetItem(int) const;

#include "drawing/drawing.h"
#include "graphics/shpstruct.h"
#include "tactical/tacticalclass.h"

// gamemd 0x71D160 TerrainClass::GetRenderDimensions(RectangleStruct *)
RectangleStruct * TerrainClass::GetRenderDimensions(RectangleStruct * result)
{
	// The view's corner (TacticalClass::Instance +0xB0, read unchecked in
	// the original) off the noted point (+0xD8, +0xDC).
	Point2D corner{0, 0};
	if (TacticalClass::Instance != nullptr) { // 0x887324
		corner = TacticalClass::Instance->TacticalPos;
	}
	int const x = unknown_rect_D0.Width - corner.X;
	int const y = unknown_rect_D0.Height - corner.Y;
	SHPStruct * const image = ObjectClass::GetImage(); // a direct call of 0x5F3E30
	if (image == nullptr) {
		*result = RectangleStruct{0, 0, 0, 0}; // 0xB0ECE0
		return result;
	}
	RectangleStruct start;
	image->GetFrameBounds(&start, 0);
	RectangleStruct middle;
	image->GetFrameBounds(&middle, image->Frames / 2); // +0x06, halved toward zero
	int const width = image->Width;   // +0x02
	int const height = image->Height; // +0x04
	// Drawing::Union inlined, with its extra pixel when the middle frame
	// reaches further right or down.
	RectangleStruct both;
	Drawing::Union(&both, start, middle);
	result->X = both.X - width / 2 + x;
	result->Y = both.Y - height / 2 + y;
	result->Width = both.Width;
	result->Height = both.Height;
	return result;
}

#include "game/globals.h"
#include "graphics/surface.h"

// gamemd 0x71CC50 TerrainClass::DrawIfVisible(RectangleStruct *, bool, DWORD)
bool TerrainClass::DrawIfVisible(RectangleStruct * bounds, bool force, unsigned unknown)
{
	(void)unknown; // never read
	if (!Unsorted::ArmageddonMode && Game::hWnd != nullptr) { // 0xA8ED6B, 0xB73550
		if (!force && !NeedsRedraw) { // +0x80
			return false;
		}
		if (!IsOnMap || InLimbo) { // +0x74, +0x81
			return false;
		}
	}
	NeedsRedraw = false;
	RectangleStruct cut;
	Drawing::Intersect(&cut, *bounds, DSurface::ViewBounds, nullptr, nullptr); // 0x421B60; 0x886FA0
	*bounds = cut;
	int const viewX = DSurface::ViewBounds.X;
	int const viewY = DSurface::ViewBounds.Y;
	RectangleStruct size;
	GetRenderDimensions(&size); // slot 75
	int const left = size.X + viewX;
	int const top = size.Y + viewY;
	if (!(bounds->X < size.Width + left && bounds->Y < size.Height + top
			&& left < bounds->Width + bounds->X && top < bounds->Height + bounds->Y)) {
		return false;
	}
	CoordStruct where;
	Point2D point;
	// The view is read unchecked, as in the original.
	TacticalClass::Instance->CoordsToClient(GetRenderCoords(&where), &point); // slot 43; 0x6D2140
	if (bounds->X > DSurface::ViewBounds.X) {
		point.X += DSurface::ViewBounds.X - bounds->X;
	}
	if (bounds->Y > DSurface::ViewBounds.Y) {
		point.Y += DSurface::ViewBounds.Y - bounds->Y;
	}
	DrawIt(&point, bounds); // slot 69
	return true;
}

// gamemd 0x71CF30 TerrainClass::Save(IStream *, BOOL)
long TerrainClass::Save(IStream * stream, int clearDirty)
{
	return Internal_Save(stream, clearDirty); // 0x410320
}
