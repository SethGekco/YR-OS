// Render's placement grid and the fence, firestorm and wall previews
// (wave 18g).
#include "tactical/tacticalclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "drawing/shapedraw.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "library/delta3.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "ui/shapebuttonclass.h"
#include "ui/wwmouseclass.h"

namespace {

// Leptons to pixels or cells: divided by 256 toward zero (cdq, and 0xFF,
// add, sar 8).
int Div256(int value)
{
	return (value + ((value >> 31) & 0xFF)) >> 8;
}

// The corner of `cell` in leptons: its centre (+128) divided by 256 toward
// zero and multiplied back (0 for a cell at -1).
CoordStruct CellCorner(CellStruct const & cell)
{
	return CoordStruct{(cell.X * 256 + 128) / 256 * 256, (cell.Y * 256 + 128) / 256 * 256, 0};
}

CellStruct Step(CellStruct const & cell, CellStruct const & step)
{
	return CellStruct{static_cast<short>(cell.X + step.X), static_cast<short>(cell.Y + step.Y)};
}

BuildingClass * Placed()
{
	return static_cast<BuildingClass *>(DisplayClass::Instance.CurrentBuilding); // +0x11A4
}

// One piece of a preview: PlaceShape's frame 0 at `where` within the view,
// `zAdjust` deep (0x4AED70; brightness 1000, nothing else).
void DrawPiece(Point2D const & where, unsigned flags, int zAdjust)
{
	CC_Draw_Shape(DSurface::Temp, ShapeButtonClass::PalettePal, static_cast<SHPStruct *>(DisplayClass::PlaceShape), 0,
		&where, &DSurface::ViewBounds, flags, nullptr, zAdjust, 0, 1000, 0, nullptr, 0, 0, 0); // 0x887314, 0x87F6C4, 0x8A03FC
}

// The preview's flags: 0x20606, 0x10606 for the alpha pass (neg, sbb,
// and 0xFFFF0000, add 0x20606).
unsigned PieceFlags(bool alpha)
{
	return alpha ? 0x10606u : 0x20606u;
}

} // namespace

// gamemd 0x6D5730 TacticalClass::DrawLaserFencePreview(bool, CellStruct) (?)
void TacticalClass::DrawLaserFencePreview(bool alpha, CellStruct cell)
{
	for (int direction = 0; direction < 8; direction += 2) {
		CellStruct at = cell;
		int length = 0;
		int const range = Placed()->Type->GuardRange >> 8; // +0x520, +0x5B8
		if (range <= 0) {
			continue;
		}
		CellStruct const & step = Unsorted::AdjacentCell[direction & 7]; // 0x89F688
		bool post = false;
		for (;;) {
			at = Step(at, step);
			ObjectClass * const object = MapClass::Instance.GetCellAt(at)->GetBuilding(); // 0x47C520
			if (object != nullptr) {
				BuildingClass * const building = static_cast<BuildingClass *>(object);
				post = building->Type->LaserFencePost // +0x16BE
					&& building->Owner->IsControlledByCurrentPlayer(); // +0x21C; 0x50B6F0
				break;
			}
			CellClass * const here = MapClass::Instance.GetCellAt(at);
			if (here->GetTerrain(false) != nullptr || here->SlopeIndex != 0 || here->Passability != 0) { // 0x47C550; +0x11C; +0x4C
				break;
			}
			if (++length >= range) {
				break;
			}
		}
		if (!post || length <= 0) {
			continue;
		}
		unsigned const flags = PieceFlags(alpha);
		CellStruct piece = Step(cell, step);
		for (int left = length; left > 0; --left) {
			// The level is read twice, once for each.
			int const rise = -1 - MapClass::Instance.GetCellAt(piece)->Level * 15; // +0x11B
			int const depth = -2 - MapClass::Instance.GetCellAt(piece)->Level * 15;
			CoordStruct const corner = CellCorner(piece);
			Point2D screen;
			CoordsToScreen(&screen, &corner); // 0x6D1F10
			Point2D const where{screen.X - TacticalPos.X, screen.Y - TacticalPos.Y + rise}; // +0xB0, +0xB4
			DrawPiece(where, flags, depth);
			piece = Step(piece, step);
		}
	}
}

// gamemd 0x6D59D0 TacticalClass::DrawFirestormPreview(bool, CellStruct) (?)
void TacticalClass::DrawFirestormPreview(bool alpha, CellStruct cell)
{
	for (int direction = 0; direction < 8; direction += 2) {
		CellStruct at = cell;
		int length = 0;
		BuildingTypeClass * const type = Placed()->Type;
		int const range = type->GuardRange >> 8;
		if (range <= 0) {
			continue;
		}
		CellStruct const & step = Unsorted::AdjacentCell[direction & 7];
		bool wall = false;
		for (;;) {
			at = Step(at, step);
			ObjectClass * const object = MapClass::Instance.GetCellAt(at)->GetBuilding();
			if (object != nullptr) {
				BuildingClass * const building = static_cast<BuildingClass *>(object);
				if (building->Type->FirestormWall && building->Owner->IsControlledByCurrentPlayer()) { // +0x16C0
					wall = true;
					break;
				}
			}
			if (!MapClass::Instance.GetCellAt(at)->CanThisExistHere(type->SpeedType, type, HouseClass::CurrentPlayer)) { // +0x67C; 0x47C620; 0xA83D4C
				break;
			}
			if (++length >= range) {
				break;
			}
		}
		if (!wall || length <= 0) {
			continue;
		}
		unsigned const flags = PieceFlags(alpha);
		CellStruct piece = Step(cell, step);
		for (int left = length; left > 0; --left) {
			int const rise = -1 - MapClass::Instance.GetCellAt(piece)->Level * 15;
			int const depth = -2 - MapClass::Instance.GetCellAt(piece)->Level * 15;
			CoordStruct const corner = CellCorner(piece);
			Point2D screen;
			CoordsToScreen(&screen, &corner);
			Point2D const where{screen.X - TacticalPos.X, screen.Y - TacticalPos.Y + rise};
			DrawPiece(where, flags, depth);
			piece = Step(piece, step);
		}
	}
}

// gamemd 0x6D5C50 TacticalClass::DrawWallPreview(bool, CellStruct) (?)
void TacticalClass::DrawWallPreview(bool alpha, CellStruct cell)
{
	OverlayTypeClass const * const overlay = Placed()->Type->ToOverlay; // +0xE54
	if (overlay == nullptr) {
		return;
	}
	for (int direction = 0; direction < 8; direction += 2) {
		CellStruct at = cell;
		int length = 0;
		BuildingTypeClass * const type = Placed()->Type;
		int const range = type->GuardRange >> 8;
		if (range <= 0) {
			continue;
		}
		CellStruct const & step = Unsorted::AdjacentCell[direction & 7];
		bool wall = false;
		for (;;) {
			at = Step(at, step);
			int const index = MapClass::Instance.GetCellAt(at)->OverlayTypeIndex; // +0x44
			if (index != -1 && overlay->ArrayIndex == index // +0x294
				&& HouseClass::CurrentPlayer->ArrayIndex == MapClass::Instance.GetCellAt(at)->WallOwnerIndex) { // +0x30; +0x50
				wall = true;
				break;
			}
			if (!MapClass::Instance.GetCellAt(at)->CanThisExistHere(type->SpeedType, type, HouseClass::CurrentPlayer)) {
				break;
			}
			if (++length >= range) {
				break;
			}
		}
		if (!wall || length <= 0) {
			continue;
		}
		unsigned const flags = PieceFlags(alpha);
		CellStruct piece = Step(cell, step);
		for (int left = length; left > 0; --left) {
			int const rise = -1 - MapClass::Instance.GetCellAt(piece)->Level * 15;
			int const depth = -2 - MapClass::Instance.GetCellAt(piece)->Level * 15;
			CoordStruct const corner = CellCorner(piece);
			Point2D projected;
			ProjectLeptons(&projected, corner.X, corner.Y); // 0x6D1EB0
			Point2D where{Div256(projected.X), Div256(projected.Y) - AdjustForZ(0)}; // 0x6D20E0
			where -= TacticalPos; // 0x6DC4C0
			// The original also keeps where.X - 30 in a local it never reads.
			where.Y += rise;
			DrawPiece(where, flags, depth);
			piece = Step(piece, step);
		}
	}
}

// gamemd 0x6D5030 TacticalClass::DrawPlacement(bool) (?)
void TacticalClass::DrawPlacement(bool alpha)
{
	DisplayClass & display = DisplayClass::Instance;
	// The first cell of the bounds stays from one grid to the next: a gate
	// placed (-1, -1) leaves the copy's grid starting there too.
	CellStruct start{0, 0};
	CellStruct end{0, 0};
	if (display.CurrentBuildingType != nullptr) { // +0x11A8
		Point2D mouse;
		WWMouseClass::Instance->GetCoords(&mouse); // 0x887640, slot 13
		RectangleStruct const & view = DSurface::ViewBounds; // 0x886FA0
		if (mouse.X < view.X || mouse.X >= view.X + view.Width || mouse.Y < view.Y
			|| mouse.Y >= view.Y + view.Height) {
			return;
		}
		if (display.CurrentBuildingType->WhatAmI() == AbstractType::BuildingType
			&& static_cast<BuildingTypeClass *>(display.CurrentBuildingType)->Gate) { // +0x16B7
			start = CellStruct{-1, -1};
			end = CellStruct{3, 3};
		} else {
			DisplayClass::FoundationBoundsSize(&end, display.CurrentFoundation_Data); // 0x4A94F0; +0x117C
		}
		bool everywhere = true;
		for (int x = start.X; x < end.X; ++x) {
			for (int y = start.Y; y < end.Y; ++y) {
				CellStruct const cell{
					static_cast<short>(x + display.CurrentFoundation_CenterCell.X + display.CurrentFoundation_TopLeftOffset.X),
					static_cast<short>(y + display.CurrentFoundation_CenterCell.Y + display.CurrentFoundation_TopLeftOffset.Y)}; // +0x1174, +0x1178
				CoordStruct const corner = CellCorner(cell); // 0x41C230
				Point2D screen;
				CoordsToScreen(&screen, &corner);
				Point2D const where{screen.X - TacticalPos.X - 30, screen.Y - TacticalPos.Y};
				if (MapClass::Instance.CoordinatesLegal(cell)) { // 0x568300
					CellClass * const here = MapClass::Instance.GetCellAt(cell);
					if (!here->DrawPlacement(&where, &DSurface::ViewBounds, alpha)) { // 0x47EC90
						everywhere = false;
					}
				}
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta3 placement preview (Phobos 0.3): once, in the
			// pass without alpha.
			if (!alpha) {
				Library::Delta3::Draw_Placement_Preview(this);
			}
		}

		AbstractType const kind = display.CurrentBuildingType->WhatAmI();
		if (Unsorted::ArmageddonMode && display.CurrentBuilding != nullptr) { // 0xA8ED6B
			CellStruct const first{
				static_cast<short>(display.CurrentFoundation_CenterCell.X + start.X + display.CurrentFoundation_TopLeftOffset.X),
				static_cast<short>(display.CurrentFoundation_CenterCell.Y + start.Y + display.CurrentFoundation_TopLeftOffset.Y)};
			CoordStruct coords{first.X * 256 + 128, first.Y * 256 + 128, 0};
			if (kind == AbstractType::BuildingType) {
				coords = CoordStruct{coords.X / 256 * 256, coords.Y / 256 * 256, 0};
			}
			coords.Z = MapClass::Instance.GetZPos(coords); // 0x578080
			display.CurrentBuilding->SetLocation(coords); // slot 109
			Point2D screen;
			CoordsToScreen(&screen, &coords);
			Point2D const where{screen.X - TacticalPos.X, screen.Y - TacticalPos.Y};
			if (kind != AbstractType::IsotileType) {
				display.CurrentBuilding->DrawAgain(where, DSurface::ViewBounds); // slot 70
			}
		}

		if (everywhere && display.CurrentBuilding != nullptr
			&& display.CurrentBuilding->WhatAmI() == AbstractType::Building) {
			BuildingTypeClass const * const type = Placed()->Type;
			// 0x42D470, then 0x42D510 twice.
			CellStruct const first = CellStruct{start.X, start.Y} + display.CurrentFoundation_CenterCell
				+ display.CurrentFoundation_TopLeftOffset;
			if (type->LaserFencePost) {
				DrawLaserFencePreview(alpha, first);
			} else if (type->FirestormWall) {
				DrawFirestormPreview(alpha, first);
			} else if (type->ToOverlay != nullptr && type->ToOverlay->Wall) { // +0x2A8
				DrawWallPreview(alpha, first);
			}
		}
	}

	// The copy's grid (the original works its screen point out inline:
	// ProjectLeptons / 256 toward zero, no height).
	if (Unsorted::ArmageddonMode || display.CurrentBuildingTypeCopy == nullptr) { // +0x1194
		return;
	}
	if (display.CurrentBuildingTypeCopy->WhatAmI() == AbstractType::BuildingType
		&& static_cast<BuildingTypeClass *>(display.CurrentBuildingTypeCopy)->Gate) {
		start = CellStruct{-1, -1};
		end = CellStruct{3, 3};
	} else {
		DisplayClass::FoundationBoundsSize(&end, display.CurrentFoundationCopy_Data); // +0x118C
	}
	for (int x = start.X; x < end.X; ++x) {
		for (int y = start.Y; y < end.Y; ++y) {
			CellStruct const cell{
				static_cast<short>(x + display.CurrentFoundationCopy_CenterCell.X + display.CurrentFoundationCopy_TopLeftOffset.X),
				static_cast<short>(y + display.CurrentFoundationCopy_CenterCell.Y + display.CurrentFoundationCopy_TopLeftOffset.Y)}; // +0x1182, +0x1186
			CoordStruct const corner = CellCorner(cell);
			Point2D projected;
			ProjectLeptons(&projected, corner.X, corner.Y);
			Point2D const where{Div256(projected.X) - TacticalPos.X - 30, Div256(projected.Y) - TacticalPos.Y};
			if (MapClass::Instance.CoordinatesLegal(cell)) {
				MapClass::Instance.GetCellAt(cell)->DrawPlacement(&where, &DSurface::ViewBounds, alpha); // 0x47EC90
			}
		}
	}
}
