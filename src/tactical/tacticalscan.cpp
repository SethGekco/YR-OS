#include "tactical/tacticalclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "convert/convertclass.h"
#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "game/typeselecting.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "library/delta1.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "object/objectclass.h"
#include "session/sessionclass.h"
#include "techno/technoclass.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"
#include "ui/shapebuttonclass.h"

namespace {

// Whether `dims` (a redraw rectangle, moved by the view's corner
// DSurface::ViewBounds) overlaps (x, y, width, height): the tests the
// layer scans make in line, every edge exclusive.
bool OverlapsOnScreen(RectangleStruct const & dims, int x, int y, int width, int height)
{
	int const left = dims.X + DSurface::ViewBounds.X; // 0x886FA0
	int const top = dims.Y + DSurface::ViewBounds.Y;  // 0x886FA4
	return left < x + width && top < y + height && x < left + dims.Width && y < top + dims.Height;
}

// The ground layer (LayerArray[2], the vector at 0x8A0390: Items 0x8A0394,
// Count 0x8A03A0).
LayerClass & GroundLayer()
{
	return LayerArray[static_cast<int>(Layer::Ground)];
}

using LayerDraw = void (TacticalClass::*)(bool, RectangleStruct const *, RectangleStruct const *);

// The body 0x6D3870 and 0x6D3AC0 share instruction for instruction, the
// called drawer apart (0x6D9920 / 0x6D97D0).
void RedrawOver(TacticalClass & tactical, LayerDraw draw, RectangleStruct const * first,
	RectangleStruct const * second, bool whole)
{
	for (int i = 0; i < tactical.VisibleCellCount; ++i) { // +0xE0
		CellStruct const cell = tactical.VisibleCells[i]->MapCoords; // +0xE4 + 4 i; +0x24
		// Quirk kept: the cell's centre (+128) is divided by 256 toward
		// zero and multiplied back, which lands on its corner.
		CoordStruct const coords{(cell.X * 256 + 128) / 256 * 256, (cell.Y * 256 + 128) / 256 * 256, 0}; // 0x41C230
		Point2D screen;
		tactical.CoordsToScreen(&screen, &coords); // 0x6D1F10
		RectangleStruct const box{screen.X - tactical.TacticalPos.X - 30,
			screen.Y - tactical.TacticalPos.Y + DSurface::ViewBounds.Y, 60, 30}; // +0xB0, +0xB4; 0x886FA4
		RectangleStruct const copy = box;
		(tactical.*draw)(true, &box, &copy);
	}
	if (Drawing::DirtyAreas.Count != 0) { // 0xB0CE88
		for (int i = Drawing::DirtyAreas.Count - 1; i >= 0; --i) {
			RectangleStruct const & rect = Drawing::DirtyAreas.Items[i].Rect; // 0xB0CE7C, 0x14 each
			RectangleStruct const moved{rect.X, rect.Y + DSurface::ViewBounds.Y, rect.Width, rect.Height};
			RectangleStruct cut;
			Drawing::Intersect(&cut, DSurface::ViewBounds, moved, nullptr, nullptr); // 0x421B60; 0x886FA0
			if (cut.Width > 0 && cut.Height > 0) {
				RectangleStruct const copy = cut;
				(tactical.*draw)(true, &cut, &copy);
			}
		}
	}
	if (whole) {
		(tactical.*draw)(true, &DSurface::ViewBounds, &DSurface::ViewBounds);
		return;
	}
	if (first->Width > 0 && first->Height > 0) {
		(tactical.*draw)(true, first, first);
	}
	if (second->Width > 0 && second->Height > 0) {
		(tactical.*draw)(true, second, second);
	}
}

} // namespace

// gamemd 0x6D3870 TacticalClass::RedrawBuildings(RectangleStruct const *, RectangleStruct const *, bool) (?)
void TacticalClass::RedrawBuildings(RectangleStruct const * first, RectangleStruct const * second, bool whole)
{
	RedrawOver(*this, &TacticalClass::DrawBuildingsIn, first, second, whole); // 0x6D9920
}

// gamemd 0x6D3AC0 TacticalClass::RedrawTerrain(RectangleStruct const *, RectangleStruct const *, bool) (?)
void TacticalClass::RedrawTerrain(RectangleStruct const * first, RectangleStruct const * second, bool whole)
{
	RedrawOver(*this, &TacticalClass::DrawTerrainIn, first, second, whole); // 0x6D97D0
}

// gamemd 0x6D9F80 TacticalClass::SetBandStart(Point2D const *) (?)
void TacticalClass::SetBandStart(Point2D const * point)
{
	if (Band.Left == 0 && Band.Top == 0) { // +0xD90, +0xD94
		Band.Left = point->X;
		Band.Top = point->Y;
		Band.Right = point->X;  // +0xD98
		Band.Bottom = point->Y; // +0xD9C
	}
}

// gamemd 0x6DA080 TacticalClass::IsAnySelectableInBand() const (?)
bool TacticalClass::IsAnySelectableInBand() const
{
	int left = Band.Left;
	int right = Band.Right;
	if (right < left) {
		left = Band.Right;
		right = Band.Left;
	}
	int top = Band.Top;
	int bottom = Band.Bottom;
	if (bottom < top) {
		top = Band.Bottom;
		bottom = Band.Top;
	}
	int const width = right - left + 1;
	int const height = bottom - top + 1;
	if (width <= 0 || height <= 0) {
		return false;
	}
	for (int i = 0; i < SelectableCount; ++i) { // +0xDB0
		TacticalSelectableStruct const & entry = TacticalSelectables[i]; // 0xB0CEC8
		if (entry.Object == nullptr || !entry.Object->IsAlive) { // +0x90
			continue;
		}
		int const x = entry.X - TacticalPos.X; // +0xB0
		int const y = entry.Y - TacticalPos.Y; // +0xB4
		if (left <= x && x < width + left && top <= y && y < height + top) {
			return true;
		}
	}
	return false;
}

// gamemd 0x6D9FF0 TacticalClass::SelectBand(void (*)(ObjectClass *)) (?)
void TacticalClass::SelectBand(void (*callback)(ObjectClass * object))
{
	if (Band.Left == 0 && Band.Top == 0) { // +0xD90, +0xD94
		return;
	}
	int left = Band.Left;
	int right = Band.Right; // +0xD98
	if (right < left) {
		left = Band.Right;
		right = Band.Left;
	}
	int top = Band.Top;
	int bottom = Band.Bottom; // +0xD9C
	if (bottom < top) {
		top = Band.Bottom;
		bottom = Band.Top;
	}
	RectangleStruct const rect{left, top, right - left + 1, bottom - top + 1};
	SelectInRect(&rect, callback); // 0x6DA5C0
	Band.Left = 0;
	Band.Top = 0;
}

// gamemd 0x6DA5C0 TacticalClass::SelectInRect(RectangleStruct const *, void (*)(ObjectClass *)) (?)
void TacticalClass::SelectInRect(RectangleStruct const * rect, void (*callback)(ObjectClass * object))
{
	TechnoClass::MoveFeedback = true; // 0x822CF2
	if (rect->Width > 0 && rect->Height > 0) {
		bool hasNormal = false;
		if constexpr (Library::Points) {
			// LIBRARY Delta1 LowSelectionPriority= (Phobos 0.1).
			hasNormal = Library::Delta1::Band_Has_Normal(this, rect);
		}
		// The count is read again each round.
		for (int i = 0; i < SelectableCount; ++i) { // +0xDB0
			TacticalSelectableStruct const & entry = TacticalSelectables[i]; // 0xB0CEC8
			ObjectClass * const object = entry.Object;
			if (object == nullptr || !object->IsAlive) { // +0x90
				continue;
			}
			int const x = entry.X - TacticalPos.X; // +0xB0
			int const y = entry.Y - TacticalPos.Y; // +0xB4
			if (x < rect->X || x >= rect->X + rect->Width || y < rect->Y || y >= rect->Y + rect->Height) {
				continue;
			}
			if constexpr (Library::Points) {
				if (Library::Delta1::Skipped(object, hasNormal)) {
					continue;
				}
			}
			if (Game::IsTypeSelecting()) { // 0x732D00
				Game::UICommands_TypeSelect_7327D0(object->GetType()->ID); // slot 34, +0x24; 0x7327D0
			} else if (callback != nullptr) {
				callback(object);
			} else {
				bool vehicle = false;
				if (object->WhatAmI() == AbstractType::Building) { // slot 11
					BuildingTypeClass const * const type = static_cast<BuildingClass *>(object)->Type; // +0x520
					// LIBRARY Gamma7 MassSelectable= (Ares 0.B).
					vehicle = Library::Points
						? Library::Gamma7::Mass_Selectable(type, type->UndeploysInto != nullptr && type->IsVehicle())
						: type->UndeploysInto != nullptr && type->IsVehicle(); // +0x408; 0x465D40
				}
				HouseClass * const owner = object->GetOwningHouse(); // slot 15
				if (owner != nullptr && owner->IsControlledByCurrentPlayer() // 0x50B6F0
					&& object->CanBeSelected() // slot 78
					&& (object->WhatAmI() != AbstractType::Building || vehicle)
					&& object->Select()) { // slot 83
					TechnoClass::MoveFeedback = false;
				}
			}
		}
	}
	TechnoClass::MoveFeedback = true;
}

// gamemd 0x6DA180 TacticalClass::DrawBand() const (?)
void TacticalClass::DrawBand() const
{
	if (Band.Left == 0 && Band.Top == 0) {
		return;
	}
	int left = Band.Left;
	int right = Band.Right;
	if (right < left) {
		left = Band.Right;
		right = Band.Left;
	}
	int top = Band.Top;
	int bottom = Band.Bottom;
	if (bottom < top) {
		top = Band.Bottom;
		bottom = Band.Top;
	}
	RectangleStruct const rect{left, top, right - left + 1, bottom - top + 1};
	ConvertClass const * const convert = ShapeButtonClass::PalettePal; // 0x87F6C4
	unsigned color;
	if (convert->BytesPerPixel == 1) { // +0x04
		color = static_cast<unsigned char const *>(convert->PaletteData)[15]; // +0x174
	} else {
		color = static_cast<unsigned short const *>(convert->PaletteData)[15];
	}
	DSurface::Temp->DrawRectEx(&DSurface::ViewBounds, &rect, color); // 0x887314, slot 21; 0x886FA0
}

// gamemd 0x6DA230 TacticalClass::ScrollDirection(int) const (?)
int TacticalClass::ScrollDirection(int direction) const
{
	// The steps: a function-local table (0xB0CD98) the original fills on
	// its first call (guard bit 0xB0CE00), the same every time.
	// gamemd 0x6DA350 TacticalClass::ScrollDirection steps exit routine (?)
	static Point2D const steps[8] = {
		{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1},
	};
	// The 3 by 3 table at 0x84290C (its centre at 0x84291C), indexed by
	// the step taken backwards: X plus 3 Y, from -4 to 4.
	static int const facing[9] = {7, 0, 1, 6, -1, 2, 5, 4, 3};
	int x = steps[direction].X + TacticalCoord1.X; // +0xD64
	int y = steps[direction].Y + TacticalCoord1.Y; // +0xD68
	if (x == TacticalCoord1.X && y == TacticalCoord1.Y) {
		return direction; // never reached: every step moves
	}
	Point2D clamped{x, y};
	if (ClampTacticalPos(&clamped) && !Unsorted::ArmageddonMode) { // 0x6D8640; 0xA8ED6B
		x = clamped.X;
		y = clamped.Y;
	}
	int const index = (TacticalCoord1.X - x) + (TacticalCoord1.Y - y) * 3;
	if (index < -4 || index > 4) {
		// Memory-unsafe in the original: a clamp of more than one pixel
		// (a view already outside the clamp box) reads the words around
		// the table. Answered as no direction here.
		return -1;
	}
	return facing[index + 4];
}

// gamemd 0x6DA770 TacticalClass::DeselectForeignSingle() (?)
bool TacticalClass::DeselectForeignSingle()
{
	if (ObjectClass::CurrentObjects.Count != 1) { // 0xA8ECC8
		return false;
	}
	ObjectClass * const object = ObjectClass::CurrentObjects.Items[0]; // 0xA8ECBC
	if (object->GetOwningHouse() == nullptr) { // slot 15
		return false;
	}
	bool own;
	if (SessionClass::Instance.GameMode == 0) { // 0xA8B238
		own = object->GetOwningHouse()->IsInPlayerControl; // +0x1ED
	} else {
		own = object->GetOwningHouse()->IsControlledByCurrentPlayer(); // 0x50B6F0
	}
	if (own) {
		return false;
	}
	object->Deselect(); // slot 84
	return true;
}

// gamemd 0x6D97D0 TacticalClass::DrawTerrainIn(bool, RectangleStruct const *, RectangleStruct const *) (?)
void TacticalClass::DrawTerrainIn(bool force, RectangleStruct const * area, RectangleStruct const * bounds)
{
	RectangleStruct cut;
	Drawing::Intersect(&cut, *area, *bounds, nullptr, nullptr); // 0x421B60
	LayerClass & layer = GroundLayer();
	for (int i = layer.Count - 1; i >= 0; --i) {
		ObjectClass * const object = layer.Items[i];
		if (object->WhatAmI() != AbstractType::Terrain || object->IsDead()) { // slots 11, 17
			continue;
		}
		TerrainClass * const terrain = static_cast<TerrainClass *>(object);
		if (terrain->Type->IsAnimated || terrain->IsCrumbling) { // +0xC8 +0x2B3; +0xCD
			continue;
		}
		RectangleStruct dims;
		object->GetRenderDimensions(&dims); // slot 75
		if (OverlapsOnScreen(dims, cut.X, cut.Y, cut.Width, cut.Height)) {
			RectangleStruct copy = *bounds;
			object->DrawIfVisible(&copy, force, 0); // slot 65
			object->NeedsRedraw = false; // +0x80
		}
	}
}

// gamemd 0x6D9920 TacticalClass::DrawBuildingsIn(bool, RectangleStruct const *, RectangleStruct const *) (?)
void TacticalClass::DrawBuildingsIn(bool force, RectangleStruct const * area, RectangleStruct const * bounds)
{
	RectangleStruct cut;
	Drawing::Intersect(&cut, *area, *bounds, nullptr, nullptr); // 0x421B60
	LayerClass & layer = GroundLayer();
	for (int i = 0; i < layer.Count; ++i) {
		ObjectClass * const object = layer.Items[i];
		if (object->WhatAmI() != AbstractType::Building) { // slot 11
			continue;
		}
		if (static_cast<BuildingClass *>(object)->IsFogged && !Unsorted::ArmageddonMode) { // +0x6E7; 0xA8ED6B
			continue;
		}
		RectangleStruct dims;
		object->GetRenderDimensions(&dims); // slot 75
		if (OverlapsOnScreen(dims, cut.X, cut.Y, cut.Width, cut.Height)) {
			RectangleStruct copy = *bounds;
			object->DrawIfVisible(&copy, force, 0); // slot 65
			object->NeedsRedraw = false; // +0x80
		}
	}
}

// gamemd 0x6D9A50 TacticalClass::RegisterBuildingsIn(int, int, int, int) (?)
void TacticalClass::RegisterBuildingsIn(int x, int y, int width, int height)
{
	LayerClass & layer = GroundLayer();
	for (int i = 0; i < layer.Count; ++i) {
		ObjectClass * const object = layer.Items[i];
		if (object->WhatAmI() != AbstractType::Building || !object->NeedsRedraw) { // slot 11; +0x80
			continue;
		}
		RectangleStruct dims;
		object->GetRenderDimensions(&dims); // slot 75
		if (OverlapsOnScreen(dims, x, y, width, height)) {
			RegisterDirtyArea(dims, false); // 0x6D2790
			object->NeedsRedraw = false;
		}
	}
}

// gamemd 0x6D9B50 TacticalClass::IsBuildingToRedrawIn(int, int, int, int) const (?)
bool TacticalClass::IsBuildingToRedrawIn(int x, int y, int width, int height) const
{
	int const left = TacticalPos.X + x; // +0xB0
	int const top = TacticalPos.Y + y;  // +0xB4
	int const right = TacticalPos.X + width + x;
	int const bottom = TacticalPos.Y + height + y;
	DynamicVectorClass<BuildingClass *> const & buildings = BuildingClass::Array; // 0xA8EB40
	for (int i = 0; i < buildings.Count; ++i) {
		BuildingClass const * const building = buildings.Items[i];
		if (!building->IsAlive || !building->NeedsRedraw || !building->IsOnMap) { // +0x90, +0x80, +0x74
			continue;
		}
		CoordStruct coords;
		building->GetRenderCoords(&coords); // slot 43
		Point2D screen;
		CoordsToScreen(&screen, &coords); // 0x6D1F10 in line
		if (left <= screen.X && screen.X <= right && top <= screen.Y && screen.Y <= bottom) {
			return true;
		}
	}
	return false;
}

// gamemd 0x6D9CE0 TacticalClass::AddSelectableBuildingsIn(int, int, int, int) (?)
void TacticalClass::AddSelectableBuildingsIn(int x, int y, int width, int height)
{
	int const left = TacticalPos.X + x;
	int const top = TacticalPos.Y + y;
	int const right = TacticalPos.X + width + x;
	int const bottom = TacticalPos.Y + height + y;
	DynamicVectorClass<BuildingClass *> const & buildings = BuildingClass::Array; // 0xA8EB40
	for (int i = 0; i < buildings.Count; ++i) {
		BuildingClass * const building = buildings.Items[i];
		if (!building->IsAlive || !building->IsOnMap || building->Type->InvisibleInGame) { // +0x90, +0x74; +0x520 +0x1701
			continue;
		}
		Point2D screen;
		CoordsToScreen(&screen, &building->Location); // +0x9C; 0x6D1F10 in line
		if (left <= screen.X && screen.X <= right && top <= screen.Y && screen.Y <= bottom) {
			AddSelectable(building, screen.X - TacticalPos.X, screen.Y - TacticalPos.Y); // 0x6D9EF0 in line
		}
	}
}
