// Render's overlay and shroud passes (wave 18g).
#include "tactical/tacticalclass.h"

#include "alphashape/alphashapeclass.h"
#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/abuffer.h"
#include "graphics/matrix3dmath.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "runtime/fpu.h"

namespace {

// The corner of `cell` in leptons (Vector3D 0x41C230): the centre (+128)
// divided by 256 toward zero and multiplied back, the quirk the redraw
// passes share.
CoordStruct CellCorner(CellStruct const & cell)
{
	return CoordStruct{(cell.X * 256 + 128) / 256 * 256, (cell.Y * 256 + 128) / 256 * 256, 0};
}

// The cell under the surface pixel (x, y) of the view: the pixel plus
// TacticalPos less the view's corner, through IsoTransformMatrix (+0xDE4,
// 0x5AFB80), each coordinate truncated (0x7C5F00) and at least 0, asked of
// the map (GetTargetCell 0x565730).
CellStruct CellUnderPixel(TacticalClass const & tactical, int x, int y)
{
	Vector3D<float> pixel;
	pixel.X = static_cast<float>(x + tactical.TacticalPos.X - DSurface::ViewBounds.X); // +0xB0; 0x886FA0
	pixel.Y = static_cast<float>(tactical.TacticalPos.Y + y - DSurface::ViewBounds.Y); // +0xB4; 0x886FA4
	pixel.Z = 0.0f;
	Vector3D<float> onMap;
	Matrix3D_MatrixApply(&onMap, &tactical.IsoTransformMatrix, &pixel);
	Point2D leptons{FPU::Ftol(onMap.X), FPU::Ftol(onMap.Y)};
	if (leptons.Y < 0) {
		leptons.Y = 0;
	}
	if (leptons.X < 0) {
		leptons.X = 0;
	}
	return MapClass::Instance.GetTargetCell(leptons)->MapCoords; // +0x24
}

// The first cell of a diamond row: `row` / 2 right and (`row` + 1) / 2
// down of `origin` (16-bit sums).
CellStruct RowStart(CellStruct const & origin, int row)
{
	return CellStruct{static_cast<short>(origin.X + static_cast<short>(row / 2)),
		static_cast<short>(origin.Y + static_cast<short>((row + 1) / 2))};
}

} // namespace

// gamemd 0x6D6D10 TacticalClass::DrawOverlaysIn(RectangleStruct const *) (?)
void TacticalClass::DrawOverlaysIn(RectangleStruct const * area)
{
	CellStruct const under = CellUnderPixel(*this, area->X, area->Y);
	int const columns = area->Width / 60 + 4;
	RectangleStruct clip;
	Drawing::Intersect(&clip, DSurface::ViewBounds, *area, nullptr, nullptr); // 0x421B60
	CellStruct const origin{static_cast<short>(under.X - 4), static_cast<short>(under.Y - 2)};
	int const rows = area->Height / 15 + 21;

	// The overlays, the rows from the last to the first.
	for (int row = rows; row >= 0; --row) {
		CellStruct cell = RowStart(origin, row);
		for (int left = columns; left > 0; --left) {
			if (MapClass::Instance.CoordinatesLegal(cell)) { // 0x568300
				CellClass * const here = MapClass::Instance.GetCellAt(cell); // 0x5657A0
				if (here->OverlayTypeIndex != -1) { // +0x44
					RectangleStruct shape;
					here->GetContainingRect(&shape); // 0x47FB90
					RectangleStruct cut;
					Drawing::Intersect(&cut, clip, shape, nullptr, nullptr);
					if (cut.Width > 0 && cut.Height > 0) {
						CoordStruct const corner = CellCorner(cell);
						Point2D screen;
						CoordsToScreen(&screen, &corner); // 0x6D1F10
						Point2D const where{screen.X - TacticalPos.X - 30, screen.Y - TacticalPos.Y};
						here->DrawOverlay(where, clip); // 0x47F6A0
					}
				}
			}
			++cell.X;
			--cell.Y;
		}
	}

	// Then their shadows, the same way.
	for (int row = rows; row >= 0; --row) {
		CellStruct cell = RowStart(origin, row);
		for (int left = columns; left > 0; --left) {
			if (MapClass::Instance.CoordinatesLegal(cell)) {
				CellClass * const here = MapClass::Instance.GetCellAt(cell);
				if (here->OverlayTypeIndex != -1) {
					RectangleStruct shape;
					here->ShapeRect(&shape); // 0x47FDE0
					RectangleStruct cut;
					Drawing::Intersect(&cut, clip, shape, nullptr, nullptr);
					if (cut.Width > 0 && cut.Height > 0) {
						CoordStruct const corner = CellCorner(cell);
						Point2D client;
						CoordsToClient(&corner, &client); // 0x6D2140, its answer not read
						client.X -= 30;
						here->DrawOverlayShadow(client, clip); // 0x47F510
					}
				}
			}
			++cell.X;
			--cell.Y;
		}
	}
}

// gamemd 0x6D3290 TacticalClass::RedrawOverlays(RectangleStruct const *, RectangleStruct const *, bool) (?)
void TacticalClass::RedrawOverlays(RectangleStruct const * first, RectangleStruct const * second, bool whole)
{
	if (whole) {
		DrawOverlaysIn(&DSurface::ViewBounds); // 0x886FA0
	} else {
		if (first->Width > 0 && first->Height > 0) {
			DrawOverlaysIn(first);
		}
		if (second->Width > 0 && second->Height > 0) {
			DrawOverlaysIn(second);
		}
	}
	if (VisibleCellCount > 0 && !whole) { // +0xE0
		for (int i = 0; i < VisibleCellCount; ++i) {
			CoordStruct const corner = CellCorner(VisibleCells[i]->MapCoords); // +0xE4 + 4 i; +0x24
			Point2D screen;
			CoordsToScreen(&screen, &corner);
			RectangleStruct const box{screen.X - TacticalPos.X - 30, DSurface::ViewBounds.Y + (screen.Y - TacticalPos.Y),
				60, 30};
			DrawOverlaysIn(&box);
		}
	}
	if (Drawing::DirtyAreas.Count != 0) { // 0xB0CE88
		for (int i = Drawing::DirtyAreas.Count - 1; i >= 0; --i) {
			RectangleStruct const & rect = Drawing::DirtyAreas.Items[i].Rect; // 0xB0CE7C, 0x14 each
			RectangleStruct const moved{rect.X, rect.Y + DSurface::ViewBounds.Y, rect.Width, rect.Height};
			RectangleStruct cut;
			Drawing::Intersect(&cut, DSurface::ViewBounds, moved, nullptr, nullptr);
			if (cut.Width > 0 && cut.Height > 0) {
				DrawOverlaysIn(&cut);
			}
		}
	}
}

// gamemd 0x6D71E0 TacticalClass::DrawShroudIn(RectangleStruct const *) (?)
void TacticalClass::DrawShroudIn(RectangleStruct const * area)
{
	// The Vector3D here is the float one (0x43A0B0) and the lepton
	// position an integer one (0x41C230); the cell is asked for with its
	// X and Y.
	CellStruct const under = CellUnderPixel(*this, area->X, area->Y);
	CellStruct const origin{static_cast<short>(under.X - 2), under.Y};
	int const rows = area->Height / 15 + 17;
	int const columns = area->Width / 60 + 4;
	if (Game::hWnd != nullptr) { // 0xB73550
		for (int row = 0; row < rows; ++row) {
			CellStruct cell = RowStart(origin, row);
			for (int left = columns; left > 0; --left) {
				if (MapClass::Instance.CoordinatesLegal(cell)) {
					CellClass * const here = MapClass::Instance.GetCellAt(cell);
					CoordStruct const corner = CellCorner(cell);
					Point2D screen;
					CoordsToScreen(&screen, &corner);
					screen -= TacticalPos; // 0x6DC4C0
					screen.X -= 30;
					RectangleStruct const box{screen.X, screen.Y + DSurface::ViewBounds.Y, 60, 30};
					RectangleStruct inArea;
					Drawing::Intersect(&inArea, box, *area, nullptr, nullptr);
					RectangleStruct cut;
					Drawing::Intersect(&cut, DSurface::ViewBounds, inArea, nullptr, nullptr);
					if (cut.Width > 0 && cut.Height > 0) {
						Point2D const at{DSurface::ViewBounds.X + screen.X, DSurface::ViewBounds.Y + screen.Y};
						here->DrawShroudAndFog(at, cut); // 0x4801F0
					}
				}
				++cell.X;
				--cell.Y;
			}
		}
	}
	AlphaShapeClass::DrawIntoArea(*area); // 0x421350
}

// gamemd 0x6D3660 TacticalClass::RedrawShroud(RectangleStruct const *, RectangleStruct const *, RectangleStruct const *, bool) (?)
void TacticalClass::RedrawShroud(RectangleStruct const * first, RectangleStruct const * second,
	RectangleStruct const * clip, bool whole)
{
	if (whole) {
		DrawShroudIn(&DSurface::ViewBounds);
	} else {
		for (int i = 0; i < VisibleCellCount; ++i) { // +0xE0
			CellClass * const cell = VisibleCells[i]; // +0xE4 + 4 i
			CoordStruct centre;
			cell->GetCellCoords(&centre); // 0x480A30
			centre.Z = 0;
			Point2D screen;
			CoordsToScreen(&screen, &centre);
			Point2D const at{screen.X - TacticalPos.X + DSurface::ViewBounds.X - 30,
				screen.Y - TacticalPos.Y + DSurface::ViewBounds.Y - 15};
			if (Game::hWnd != nullptr) { // 0xB73550
				cell->DrawShroudAndFog(at, *clip);
			}
			AlphaShapeClass::DrawIntoCell(at, *clip); // 0x420F40
		}
	}
	if (first->Width > 0 && first->Height > 0 && !whole) {
		DrawShroudIn(first);
	}
	if (second->Width > 0 && second->Height > 0 && !whole) {
		DrawShroudIn(second);
	}
	for (int i = 0; i < Drawing::DirtyAreas.Count; ++i) { // 0xB0CE88
		DirtyAreaStruct const & dirty = Drawing::DirtyAreas.Items[i]; // 0xB0CE7C
		RectangleStruct const moved{dirty.Rect.X + DSurface::ViewBounds.X, dirty.Rect.Y + DSurface::ViewBounds.Y,
			dirty.Rect.Width, dirty.Rect.Height};
		RectangleStruct cut;
		Drawing::Intersect(&cut, moved, *clip, nullptr, nullptr);
		if (dirty.alphabool10) { // +0x10
			ABuffer::Instance->BlitRect(cut); // 0x87E8A4; 0x411330
			DrawShroudIn(&cut);
		}
	}
}
