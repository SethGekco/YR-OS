// TacticalClass::Render and the passes it draws that wave 18g left
// (wave 19g).
#include "tactical/tacticalclass.h"

#include "airstrike/airstrikeclass.h"
#include "beacon/beaconmanagerclass.h"
#include "capture/capturemanagerclass.h"
#include "cell/cellclass.h"
#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "display/displayclass.h"
#include "drawing/clip.h"
#include "drawing/drawing.h"
#include "drawing/shapedraw.h"
#include "drawing/textprint.h"
#include "ebolt/ebolt.h"
#include "foggedobject/foggedobjectclass.h"
#include "foot/footclass.h"
#include "game/fpscounter.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/abuffer.h"
#include "graphics/matrix3dmath.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "house/houseclass.h"
#include "ionblast/ionblastclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "library/delta4.h"
#include "library/gamma11.h"
#include "library/delta6.h"
#include "library/library.h"
#include "library/performanceworld.h"
#include "linetrail/linetrail.h"
#include "map/mapclass.h"
#include "map/mouseclass.h"
#include "map/waypointpathclass.h"
#include "mix/mixfileclass.h"
#include "pending/seams_layers.h"
#include "planning/planningtokenclass.h"
#include "radbeam/radbeam.h"
#include "platform/time.h"
#include "platform/wprintf.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "spotlight/spotlightclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "tactical/pixelfxclass.h"
#include "techno/technoclass.h"
#include "text/stringtable.h"
#include "ui/wwmouseclass.h"

#include <cstdarg>
#include <new>

bool TacticalClass::RedrawAll = false;        // 0xB0E63C
int TacticalClass::FlickerClockShift = 7;     // 0x842900
unsigned TacticalClass::PixelFXClock = 0;     // 0xB0E640
SHPStruct * TacticalClass::WaypointShape = nullptr; // 0xB0E644
WideChar TacticalClass::WaypointText[0x2C] = {};    // 0xB0CD80

namespace {

// The dash pattern of the selected path's lines (0x842940): five on,
// three off, twice.
bool const WaypointDashes[16] = {true, true, true, true, true, false, false, false,
	true, true, true, true, true, false, false, false};

// swprintf (0x7CA564) into `out`; unbounded in the original, cut at the
// buffer's end here.
template<std::size_t N>
void Format(WideChar (&out)[N], WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, N, format, args);
	va_end(args);
}

// A value in leptons over 256 toward zero (the executable's cdq / and
// 0xFF / add / sar 8).
int Div256(int value)
{
	return value / 256;
}

// The corner of `cell` in leptons (Vector3D 0x41C230 / 0x437090): the
// centre (+128) divided by 256 toward zero and multiplied back.
CoordStruct CellCorner(CellStruct const & cell)
{
	return CoordStruct{(cell.X * 256 + 128) / 256 * 256, (cell.Y * 256 + 128) / 256 * 256, 0};
}

// The lepton point under the surface pixel (x, y) of the view: the pixel
// plus TacticalPos less the view's corner as floats (Vector3D<float>
// 0x43A0B0), through IsoTransformMatrix (+0xDE4, 0x5AFB80), each
// coordinate truncated (0x7C5F00).
Point2D LeptonsUnderPixel(TacticalClass const & tactical, int x, int y)
{
	Vector3D<float> pixel;
	pixel.X = static_cast<float>(tactical.TacticalPos.X + x - DSurface::ViewBounds.X); // +0xB0; 0x886FA0
	pixel.Y = static_cast<float>(tactical.TacticalPos.Y + y - DSurface::ViewBounds.Y); // +0xB4; 0x886FA4
	pixel.Z = 0.0f;
	Vector3D<float> onMap;
	Matrix3D_MatrixApply(&onMap, &tactical.IsoTransformMatrix, &pixel);
	return Point2D{FPU::Ftol(onMap.X), FPU::Ftol(onMap.Y)};
}

// The first cell of a diamond row: `row` / 2 right and (`row` + 1) / 2
// down of `origin` (16-bit sums).
CellStruct RowStart(CellStruct const & origin, int row)
{
	return CellStruct{static_cast<short>(origin.X + static_cast<short>(row / 2)),
		static_cast<short>(origin.Y + static_cast<short>((row + 1) / 2))};
}

// Whether `rect` has an area.
bool NotEmpty(RectangleStruct const & rect)
{
	return rect.Width > 0 && rect.Height > 0;
}

// A dirty area moved down by the view's Y and cut by the view (0x421B60),
// as the redraw passes take them.
RectangleStruct DirtyInView(DirtyAreaStruct const & dirty)
{
	RectangleStruct const moved{dirty.Rect.X, dirty.Rect.Y + DSurface::ViewBounds.Y, dirty.Rect.Width,
		dirty.Rect.Height};
	RectangleStruct cut;
	Drawing::Intersect(&cut, DSurface::ViewBounds, moved, nullptr, nullptr);
	return cut;
}

// A visible cell's 60 by 30 box: its corner on the screen (CoordsToScreen
// 0x6D1F10) less TacticalPos, 30 to the left, moved down by the view's Y.
RectangleStruct VisibleCellBox(TacticalClass const & tactical, CellClass const * cell)
{
	CoordStruct const corner = CellCorner(cell->MapCoords); // +0x24
	Point2D screen;
	tactical.CoordsToScreen(&screen, &corner);
	return RectangleStruct{screen.X - tactical.TacticalPos.X - 30,
		DSurface::ViewBounds.Y + (screen.Y - tactical.TacticalPos.Y), 60, 30};
}

// The frames left on a timer (the executable's inline copy).
int TimeLeft(CDTimerClass const & timer)
{
	int const remain = timer.TimeLeft;
	if (timer.StartTime != -1) {
		int const passed = Unsorted::CurrentFrame - timer.StartTime; // 0xA8ED84
		if (passed < remain) {
			return remain - passed;
		} else {
			return 0;
		}
	}
	return remain;
}

} // namespace

// gamemd 0x6D2B60 TacticalClass::ClearDirtyAreas(bool, int, int, RectangleStruct const *) (?)
void TacticalClass::ClearDirtyAreas(bool whole, int dx, int dy, RectangleStruct const * clip)
{
	if (!whole && Drawing::DirtyAreas.Count != 0) { // 0xB0CE88
		for (int i = Drawing::DirtyAreas.Count - 1; i >= 0; --i) {
			DirtyAreaStruct & dirty = Drawing::DirtyAreas.Items[i]; // 0xB0CE7C, 0x14 each
			RectangleStruct const moved{dirty.Rect.X + dx, dirty.Rect.Y + dy, dirty.Rect.Width, dirty.Rect.Height};
			// The view's corner less itself (0x487F20), so (0, 0).
			Point2D const corner{DSurface::ViewBounds.X, DSurface::ViewBounds.Y};
			RectangleStruct const view(corner - corner, DSurface::ViewBounds.Width, DSurface::ViewBounds.Height); // 0x45A130
			RectangleStruct cut;
			Drawing::Intersect(&cut, view, moved, nullptr, nullptr); // 0x421B60
			dirty.Rect = cut;
			if (NotEmpty(cut)) {
				ZBuffer::Instance->BlitRect(cut); // 0x887644; 0x7BCFB0
			} else {
				Drawing::DirtyAreas.RemoveItem(i); // in line
			}
		}
	}
	if (VisibleCellCount > 0 && !whole) { // +0xE0
		for (int i = 0; i < VisibleCellCount; ++i) {
			CellClass * const cell = VisibleCells[i]; // +0xE4 + 4 i
			CoordStruct centre;
			cell->GetCellCoords(&centre); // 0x480A30
			centre.Z = 0;
			Point2D screen;
			CoordsToScreen(&screen, &centre);
			Point2D const at{screen.X - TacticalPos.X + DSurface::ViewBounds.X - 30,
				DSurface::ViewBounds.Y - 15 + (screen.Y - TacticalPos.Y)};
			if (Game::hWnd != nullptr) { // 0xB73550
				cell->DrawBlankTile(&at, clip); // 0x480180
			}
		}
	}
}

// gamemd 0x6D2DE0 TacticalClass::RedrawTiles(RectangleStruct const *, RectangleStruct const *, bool) (?)
void TacticalClass::RedrawTiles(RectangleStruct const * first, RectangleStruct const * second, bool whole)
{
	if (whole) {
		DrawTilesIn(&DSurface::ViewBounds, &DSurface::ViewBounds); // 0x886FA0
	} else {
		if (NotEmpty(*first)) {
			DrawTilesIn(first, first);
		}
		if (NotEmpty(*second)) {
			DrawTilesIn(second, second);
		}
	}
	if (VisibleCellCount > 0 && !whole) { // +0xE0
		for (int i = 0; i < VisibleCellCount; ++i) {
			RectangleStruct const box = VisibleCellBox(*this, VisibleCells[i]); // +0xE4 + 4 i
			RectangleStruct cut;
			Drawing::Intersect(&cut, DSurface::ViewBounds, box, nullptr, nullptr);
			if (NotEmpty(cut)) {
				CellStruct const cell = VisibleCells[i]->MapCoords; // +0x24
				DrawTilesAround(&cell, &box);
			}
		}
	}
	if (Drawing::DirtyAreas.Count != 0 && !whole) { // 0xB0CE88
		for (int i = Drawing::DirtyAreas.Count - 1; i >= 0; --i) {
			RectangleStruct const cut = DirtyInView(Drawing::DirtyAreas.Items[i]); // 0xB0CE7C
			if (NotEmpty(cut)) {
				DrawTilesIn(&cut, &cut);
			}
		}
	}
}

// gamemd 0x6D7560 TacticalClass::DrawTilesIn(RectangleStruct const *, RectangleStruct const *) (?)
void TacticalClass::DrawTilesIn(RectangleStruct const * area, RectangleStruct const * clip)
{
	Point2D const leptons = LeptonsUnderPixel(*this, area->X, area->Y);
	CoordStruct const point{leptons.X, leptons.Y, 0}; // 0x41C230
	CellStruct const under{static_cast<short>(point.X / 256), static_cast<short>(point.Y / 256)};
	int const rows = area->Height / 15 + 17;
	CellStruct const origin{static_cast<short>(under.X - 2), under.Y};
	int const columns = area->Width / 60 + 4;
	for (int row = 0; row < rows; ++row) {
		CellStruct cell = RowStart(origin, row);
		for (int left = columns; left > 0; --left) {
			if (MapClass::Instance.CoordinatesLegal(cell)) { // 0x568300
				CellClass * const here = MapClass::Instance.GetCellAt(cell); // 0x5657A0
				RectangleStruct tile;
				here->GetTileRect(&tile); // 0x47FF80
				RectangleStruct cut;
				Drawing::Intersect(&cut, *area, tile, nullptr, nullptr); // 0x421B60
				CoordStruct const corner = CellCorner(cell);
				Point2D client;
				CoordsToClient(&corner, &client); // 0x6D2140, its answer not read
				client.X -= 30;
				if (NotEmpty(tile) && NotEmpty(cut)) {
					here->DrawTile(&client, clip, false); // 0x480350
				}
			}
			++cell.X;
			--cell.Y;
		}
	}
}

// gamemd 0x6D7F20 TacticalClass::DrawTilesAround(CellStruct const *, RectangleStruct const *) (?)
void TacticalClass::DrawTilesAround(CellStruct const * cell, RectangleStruct const * box)
{
	(void)box;
	CellClass * const own = MapClass::Instance.GetCellAt(*cell); // 0x5657A0
	CoordStruct const corner = CellCorner(*cell);
	Point2D screen;
	CoordsToScreen(&screen, &corner); // 0x6D1F10
	if (own->Level < 2) { // +0x11B
		Point2D const at{screen.X - TacticalPos.X - 30, screen.Y - TacticalPos.Y};
		own->DrawTile(&at, &DSurface::ViewBounds, false); // 0x480350
	}
	int baseX = cell->X;
	int baseY = cell->Y;
	for (int level = 0; level < 24; level += 2) {
		for (int k = 0; k < 3; ++k) {
			// Below, below right and right of the diagonal.
			short const x = static_cast<short>(baseX + ((k + 1) >> 1));
			short const y = static_cast<short>(baseY - (k >> 1) + 1);
			CellStruct const there{x, y};
			if (!MapClass::Instance.CoordinatesLegal(there)) { // 0x568300
				continue;
			}
			CellClass * const here = MapClass::Instance.GetCellAt(there);
			int const height = here->Level; // +0x11B
			bool rises = false;
			if (k == 1) {
				rises = height > level && height < level + 4;
			} else {
				rises = height == level + 1;
			}
			bool draw = rises;
			if (here->unknown_11D > 0 && !rises) { // +0x11D
				int const below = height - level;
				if (k == 1) {
					if (below + 1 <= 0 && here->unknown_11D + 1 + below > 0) {
						draw = true;
					}
				} else if (below < 0 && here->unknown_11D + below >= 0) {
					draw = true;
				}
			}
			if (height == level) {
				if (!draw) {
					// At the step's level: when the tile's picture of this
					// cell has its extra part.
					int sub = static_cast<unsigned char>(here->SubTileIndex); // +0x11A
					int const tile = here->IsoTileTypeIndex;                  // +0x38
					if (tile == 0xFFFF || tile == 0xFF) {
						continue;
					}
					IsometricTileTypeClass * const type = IsometricTileTypeClass::Array.Items[tile]; // 0xA8ED2C
					if (type == nullptr) {
						continue;
					}
					IsoTileFile const * const file = type->GetTileFile(); // slot 39
					if (file == nullptr) {
						continue;
					}
					int const last = file->CellsDown * file->CellsAcross - 1;
					if (sub >= last) {
						sub = last;
					}
					if (sub < 0) {
						// A file without cells: the original reads the
						// header's last word as the picture's pointer;
						// here such a file has no picture.
						continue;
					}
					IsoTileCellImage const * const image = file->Cell(sub);
					if (image == nullptr || (image->Flags & 1) == 0) {
						continue;
					}
				}
			} else if (!draw) {
				continue;
			}
			Point2D projected;
			ProjectLeptons(&projected, (x * 256 + 128) / 256 * 256, (y * 256 + 128) / 256 * 256); // 0x6D1EB0
			int const px = projected.X / 256;
			int const py = projected.Y / 256 - AdjustForZ(0); // 0x6D20E0
			Point2D const at{px - TacticalPos.X - 30, py - TacticalPos.Y};
			MapClass::Instance.GetCellAt(there)->DrawTile(&at, &DSurface::ViewBounds, false);
		}
		++baseX;
		++baseY;
	}
}

// gamemd 0x6D3470 TacticalClass::RedrawFoggedObjects(RectangleStruct const *, RectangleStruct const *, bool) (?)
void TacticalClass::RedrawFoggedObjects(RectangleStruct const * first, RectangleStruct const * second, bool whole)
{
	if (whole) {
		FoggedObjectClass::DrawIn(DSurface::ViewBounds); // 0x4D1890
	} else {
		if (NotEmpty(*first)) {
			FoggedObjectClass::DrawIn(*first);
		}
		if (NotEmpty(*second)) {
			FoggedObjectClass::DrawIn(*second);
		}
	}
	if (VisibleCellCount > 0 && !whole) { // +0xE0
		for (int i = 0; i < VisibleCellCount; ++i) {
			RectangleStruct const box = VisibleCellBox(*this, VisibleCells[i]);
			FoggedObjectClass::DrawIn(box);
		}
	}
	// The dirty areas whether `whole` or not.
	if (Drawing::DirtyAreas.Count != 0) { // 0xB0CE88
		for (int i = Drawing::DirtyAreas.Count - 1; i >= 0; --i) {
			RectangleStruct const cut = DirtyInView(Drawing::DirtyAreas.Items[i]);
			if (NotEmpty(cut)) {
				FoggedObjectClass::DrawIn(cut);
			}
		}
	}
}

// gamemd 0x6D3040 TacticalClass::RedrawTileExtras(RectangleStruct const *, RectangleStruct const *, bool) (?)
void TacticalClass::RedrawTileExtras(RectangleStruct const * first, RectangleStruct const * second, bool whole)
{
	if (whole) {
		DrawTileExtrasIn(&DSurface::ViewBounds, &DSurface::ViewBounds);
	} else {
		if (NotEmpty(*first)) {
			DrawTileExtrasIn(first, first);
		}
		if (NotEmpty(*second)) {
			DrawTileExtrasIn(second, second);
		}
	}
	if (VisibleCellCount > 0 && !whole) { // +0xE0
		for (int i = 0; i < VisibleCellCount; ++i) {
			RectangleStruct const box = VisibleCellBox(*this, VisibleCells[i]);
			RectangleStruct cut;
			Drawing::Intersect(&cut, DSurface::ViewBounds, box, nullptr, nullptr);
			if (NotEmpty(cut)) {
				DrawTileExtrasIn(&cut, &cut);
			}
		}
	}
	// The dirty areas whether `whole` or not.
	if (Drawing::DirtyAreas.Count != 0) {
		for (int i = Drawing::DirtyAreas.Count - 1; i >= 0; --i) {
			RectangleStruct const cut = DirtyInView(Drawing::DirtyAreas.Items[i]);
			if (NotEmpty(cut)) {
				DrawTileExtrasIn(&cut, &cut);
			}
		}
	}
}

// gamemd 0x6D7C00 TacticalClass::DrawTileExtrasIn(RectangleStruct const *, RectangleStruct const *) (?)
void TacticalClass::DrawTileExtrasIn(RectangleStruct const * area, RectangleStruct const * clip)
{
	// The executable works the corner's cell out twice: first as the
	// lepton point / 256 (CellStruct 0x42D470), an answer it never reads,
	// then through the map (GetTargetCell 0x565730), which is used.
	Point2D const leptons = LeptonsUnderPixel(*this, area->X, area->Y);
	CellStruct const under = MapClass::Instance.GetTargetCell(leptons)->MapCoords; // +0x24
	CellStruct const origin{static_cast<short>(under.X - 2), static_cast<short>(under.Y + 3)};
	int const rows = area->Height / 15 + 20;
	int const columns = area->Width / 60 + 7;
	for (int row = 0; row < rows; ++row) {
		CellStruct cell = RowStart(origin, row);
		for (int left = columns; left > 0; --left) {
			if (MapClass::Instance.CoordinatesLegal(cell)) { // 0x568300
				CoordStruct const corner = CellCorner(cell);
				Point2D client;
				CoordsToClient(&corner, &client); // 0x6D2140, its answer not read
				client.X -= 30;
				MapClass::Instance.GetCellAt(cell)->DrawTileExtra(&client, clip); // 0x4802A0
			}
			++cell.X;
			--cell.Y;
		}
	}
}

// gamemd 0x6D8260 TacticalClass::DrawTileExtrasClamped(RectangleStruct const *, RectangleStruct const *) (?)
void TacticalClass::DrawTileExtrasClamped(RectangleStruct const * unused, RectangleStruct const * area)
{
	(void)unused; // [esp+4], not read
	Point2D leptons = LeptonsUnderPixel(*this, area->X, area->Y);
	if (leptons.Y < 0) {
		leptons.X -= leptons.Y;
		leptons.Y = 0;
	}
	if (leptons.X < 0) {
		leptons.Y -= leptons.X;
		leptons.X = 0;
	}
	CellStruct const under = MapClass::Instance.GetTargetCell(leptons)->MapCoords; // 0x565730; +0x24
	CellStruct const origin{static_cast<short>(under.X - 2), static_cast<short>(under.Y + 3)};
	int const rows = area->Height / 15 + 20;
	int const columns = area->Width / 60 + 7;
	for (int row = 0; row < rows; ++row) {
		CellStruct cell = RowStart(origin, row);
		for (int left = columns; left > 0; --left) {
			if (MapClass::Instance.CoordinatesLegal(cell)) { // 0x568300
				CoordStruct const corner = CellCorner(cell);
				Point2D screen;
				CoordsToScreen(&screen, &corner); // 0x6D1F10
				screen -= TacticalPos;            // 0x6DC4C0; +0xB0
				screen.X -= 30;
				MapClass::Instance.GetCellAt(cell)->DrawTileExtra(&screen, area); // 0x4802A0
			}
			++cell.X;
			--cell.Y;
		}
	}
}

// gamemd 0x6D7840 TacticalClass::DrawPixelEffects(RectangleStruct const *, RectangleStruct const *) (?)
void TacticalClass::DrawPixelEffects(RectangleStruct const * area, RectangleStruct const * clip)
{
	if (FPSCounter::CurrentFrameRate < Detail::GetMinFrameRate()) { // 0xABCD44; 0x55AF60
		return;
	}
	if (DSurface::Temp->GetBytesPerPixel() != 2) { // 0x887314, slot 28
		return;
	}
	if (GameOptionsClass::Instance.DetailLevel == 0) { // 0xA8EB78
		return;
	}
	unsigned char * const bits = static_cast<unsigned char *>(DSurface::Temp->Lock(0, 0)); // slot 23
	if (bits == nullptr) {
		return;
	}
	unsigned const now = Platform_TimeGetTime(); // 0x7E1530
	unsigned elapsed = now - PixelFXClock;
	PixelFXClock = now;
	if (elapsed > 1000) {
		elapsed = 1000;
	}
	int const pitch = DSurface::Temp->GetPitch(); // slot 29
	Point2D const leptons = LeptonsUnderPixel(*this, area->X, area->Y);
	CellStruct const under{static_cast<short>(leptons.X / 256), static_cast<short>(leptons.Y / 256)};
	int const rows = area->Height / 15 + 17;
	int const columns = area->Width / 60 + 4;
	CellStruct const origin{static_cast<short>(under.X - 2), under.Y};
	for (int row = 0; row < rows; ++row) {
		CellStruct cell = RowStart(origin, row);
		for (int left = columns; left > 0; --left) {
			if (MapClass::Instance.CoordinatesLegal(cell)) { // 0x568300
				CellClass * const here = MapClass::Instance.GetCellAt(cell);
				int const ore = here->GetContainedTiberiumValue(); // 0x485020
				if ((here->AltFlags & static_cast<unsigned>(AltCellFlag::NoFog)) != 0 // +0x12C
					&& !here->IsShrouded() // 0x487950
					&& (here->Land == LandType::Water || ore != 0) // +0xEC
					&& here->FirstObject == nullptr // +0xE4
					&& (here->Flags & 0x1000) == 0) { // +0x140
					PixelFXClass * glint = here->PixelFX; // +0xFC
					int const kind = ore != 0 ? 1 : 0;
					if (glint == nullptr) {
						glint = new (std::nothrow) PixelFXClass(kind); // 0x7C8E17, 0x3C bytes; 0x631E30
						here->PixelFX = glint;
					} else if (glint->Phase >= 0x2000) { // +0x10
						glint->Reset(kind); // 0x631D40
					}
					if (glint != nullptr && glint->Wait(static_cast<int>(elapsed))) { // 0x631EE0
						RectangleStruct tile;
						here->GetTileRect(&tile); // 0x47FF80
						int const x = tile.Width / 2 + tile.X + glint->OffsetX;  // +0x30
						int const y = tile.Height / 2 + tile.Y + glint->OffsetY; // +0x34
						if (x >= clip->X && x < clip->X + clip->Width && y >= clip->Y && y < clip->Y + clip->Height) {
							glint->Update(static_cast<int>(elapsed)); // 0x631E50
							unsigned const color
								= static_cast<unsigned>(glint->Color[2] >> (Drawing::BlueShiftRight & 0x1F)) << (Drawing::BlueShiftLeft & 0x1F)
								| static_cast<unsigned>(glint->Color[1] >> (Drawing::GreenShiftRight & 0x1F)) << (Drawing::GreenShiftLeft & 0x1F)
								| static_cast<unsigned>(glint->Color[0] >> (Drawing::RedShiftRight & 0x1F)) << (Drawing::RedShiftLeft & 0x1F);
							*reinterpret_cast<unsigned short *>(bits + pitch * y + x * 2) = static_cast<unsigned short>(color);
						}
					}
				}
			}
			++cell.X;
			--cell.Y;
		}
	}
	DSurface::Temp->Unlock(); // slot 24
}

// gamemd 0x6D3D10 TacticalClass::Render(Surface *, bool, int)
void TacticalClass::Render(Surface * surface, bool redraw, int pass)
{
	RectangleStruct const & bounds = DSurface::ViewBounds; // 0x886FA0
	SelectableCount = 0; // +0xDB0
	bool const building = IsBuildingToRedrawIn(bounds.X, bounds.Y, bounds.Width, bounds.Height); // 0x6D9B50
	int dx = LastTacticalPos.X - TacticalPos.X; // +0xB8, +0xB0
	int dy = LastTacticalPos.Y - TacticalPos.Y;
	if (pass == 0) {
		int const across = dx < 0 ? -dx : dx;
		int const down = dy < 0 ? -dy : dy;
		if (across >= bounds.Width || down >= bounds.Height) {
			redraw = true;
			RedrawAll = true; // 0xB0E63C
			dx = 0;
			dy = 0;
		} else {
			RedrawAll = false;
			if (redraw) {
				dx = 0;
				dy = 0;
			}
		}
	} else if (RedrawAll) {
		redraw = true;
		dx = 0;
		dy = 0;
	} else if (redraw) {
		dx = 0;
		dy = 0;
	}

	bool finish = pass == 2;
	if (!finish && !redraw && !building && !Redrawing && Drawing::DirtyAreas.Count == 0) { // +0xD7D; 0xB0CE88
		if (!field_D7C && TacticalCoord1.X == field_D6C && TacticalCoord1.Y == field_D70) { // +0xD7C, +0xD64
			finish = true;
		} else if (TacticalPos.X == LastTacticalPos.X && TacticalPos.Y == LastTacticalPos.Y) {
			finish = true;
		}
	}

	if (!finish) {
		RectangleStruct const & view = view_bound; // 0xB0CE28
		int const across = dx < 0 ? -dx : dx;
		int const down = dy < 0 ? -dy : dy;
		// The part of the view that stays: where it was (from) and where it
		// is now (to).
		RectangleStruct const from{view.X + (dx < 0 ? -dx : 0), view.Y + (dy < 0 ? -dy : 0), view.Width - across,
			view.Height - down};
		RectangleStruct const to{view.X + (dx > 0 ? dx : 0), view.Y + (dy > 0 ? dy : 0), view.Width - across,
			view.Height - down};
		bool const composite = pass == 0 || pass == 3;
		if (dx == 0 && dy == 0) {
			if (redraw && composite) {
				ZBuffer::Instance->Fill(0xFFFF); // 0x887644; 0x7BCF50
				ABuffer::Instance->Fill(0x7F);   // 0x87E8A4; 0x4112D0
			}
		} else if (composite) {
			// The executable tests the pass before each of the four steps.
			DSurface::Composite->CopyFromPart(&to, Game::TileSurface, &from, false, true); // 0x88731C, slot 2; 0x8872FC
			ZBuffer::Instance->BlitAt(-dx, -dy, 0xFFFF); // 0x7BCB50
			ABuffer::Instance->BlitAt(-dx, -dy, 0x7F);   // 0x410ED0
			Surface * const tiles = Game::TileSurface;
			Game::TileSurface = DSurface::Composite;
			DSurface::Composite = tiles;
			surface = tiles;
			DSurface::Temp = tiles; // 0x887314
		}
		if (pass == 0) {
			return;
		}
		if (!Unsorted::ArmageddonMode) { // 0xA8ED6B
			RegisterBuildingsIn(bounds.X - 0x40, bounds.Y - 0x40, bounds.Width + 0x80, bounds.Height + 0x80); // 0x6D9A50
		}
		Surface * const saved = DSurface::Temp;
		DSurface::Temp = Game::TileSurface;
		Game::TileSurface->Lock(0, 0); // slot 23
		if (pass == 1 || pass == 3) {
			// The strips the scroll uncovered (left or right, top or bottom),
			// each cut by the view, and the rest (`kept`). The side of
			// each strip comes from the positions themselves, also when a
			// redraw zeroed the scroll (the strips are then empty).
			bool const uncoveredLeft = TacticalPos.X < LastTacticalPos.X;
			bool const uncoveredRight = LastTacticalPos.X < TacticalPos.X;
			bool const uncoveredTop = TacticalPos.Y < LastTacticalPos.Y;
			bool const uncoveredBottom = LastTacticalPos.Y < TacticalPos.Y;
			RectangleStruct leftStrip;
			Drawing::Intersect(&leftStrip, RectangleStruct{bounds.X, bounds.Y, across, bounds.Height}, bounds, nullptr,
				nullptr); // 0x421B60
			RectangleStruct rightStrip;
			Drawing::Intersect(&rightStrip,
				RectangleStruct{bounds.X - across + bounds.Width, bounds.Y, across, bounds.Height}, bounds, nullptr,
				nullptr);
			int const stripX = uncoveredLeft ? across + bounds.X : bounds.X;
			int const stripWidth = bounds.Width - across;
			RectangleStruct topStrip;
			Drawing::Intersect(&topStrip, RectangleStruct{stripX, bounds.Y, stripWidth, down}, bounds, nullptr, nullptr);
			RectangleStruct bottomStrip;
			Drawing::Intersect(&bottomStrip,
				RectangleStruct{stripX, bounds.Y - down + bounds.Height, stripWidth, down}, bounds, nullptr, nullptr);
			RectangleStruct const kept{(uncoveredLeft ? across : 0) + bounds.X, (uncoveredTop ? down : 0) + bounds.Y,
				bounds.Width - across, bounds.Height - down};
			RectangleStruct first{};
			if (uncoveredLeft) {
				first = leftStrip;
			} else if (uncoveredRight) {
				first = rightStrip;
			}
			RectangleStruct second{};
			if (uncoveredTop) {
				second = topStrip;
			} else if (uncoveredBottom) {
				second = bottomStrip;
			}
			ClearDirtyAreas(redraw, dx, dy, &kept);              // 0x6D2B60
			RedrawShroud(&first, &second, &kept, redraw);        // 0x6D3660
			RedrawTiles(&first, &second, redraw);                // 0x6D2DE0
			RedrawFoggedObjects(&first, &second, redraw);        // 0x6D3470
			RedrawOverlays(&first, &second, redraw);             // 0x6D3290
			RedrawTerrain(&first, &second, redraw);              // 0x6D3AC0
			RedrawTileExtras(&first, &second, redraw);           // 0x6D3040
			RedrawBuildings(&first, &second, redraw);            // 0x6D3870
			for (int i = Drawing::DirtyAreas.Count - 1; i >= 0; --i) {
				Drawing::DirtyAreas.RemoveItem(i); // in line
			}
			DSurface::Temp->Unlock(); // slot 24
			DSurface::Temp = saved;
			VisibleCellCount = 0; // +0xE0
		}
		// Any other pass (only 0 to 3 are passed) leaves TileSurface locked
		// and in Temp, as the executable does.
	}

	field_D6C = TacticalCoord1.X; // +0xD6C, +0xD64
	field_D70 = TacticalCoord1.Y;
	LastTacticalPos = TacticalPos; // +0xB8, +0xB0
	if (pass == 1 || pass == 3) {
		DSurface::Temp->CopyFromPart(&bounds, Game::TileSurface, &bounds, false, true); // slot 2
		if (pass == 1) {
			return;
		}
	}
	if (pass != 2 && pass != 3) {
		return;
	}

	AddSelectableBuildingsIn(bounds.X, bounds.Y, bounds.Width, bounds.Height); // 0x6D9CE0
	surface->Lock(0, 0); // slot 23
	Surface * const saved = DSurface::Temp;
	DSurface::Temp = surface;
	DrawWaypoints(false);                // 0x6DAD60
	DrawRallyPoints(false);              // 0x6DA9D0
	DrawPlacement(false);                // 0x6D5030
	IonBlastClass::DrawAll();            // 0x53D850
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): the veinhole monsters.
		Library::Delta4::Draw_Veinholes();
	}
	DrawObjects(true);                   // 0x6D8DB0
	SpotlightClass::DrawAll();           // 0x5FFFA0
	Seam::LaserDrawClass_DrawAll();      // 0x550240
	EBolt::DrawAll();                    // 0x4C2830
	LineTrail::UpdateAll();              // 0x556D40
	RadBeam::DrawAll();                  // 0x6591B0
	if constexpr (Library::Points) {
		// LIBRARY Performance (YR OS's own) WorldEffects=: what the
		// battlefield gives off this frame, for the graphics card.
		Library::Performance::World_Frame(DSurface::Temp);
	}
	DrawRadialIndicators();              // 0x6DBE20
	BeaconManagerClass::Instance.Draw(DSurface::Temp, bounds); // 0x89C3B0; 0x430AC0
	DrawBand();                          // 0x6DA180
	DrawWaypoints(true);
	DrawRallyPoints(true);
	DrawPlacement(true);
	bool const planning = Planning::IsActive(); // 0x637AA0
	if (planning) {
		Planning::DrawUnderlays(); // 0x63B0A0
		Planning::DrawOverlays();  // 0x63B150
	}

	int const count = TechnoClass::Array.Count; // 0xA8EC88, read once
	for (int i = 0; i < count; ++i) {
		TechnoClass * const techno = TechnoClass::Array.Items[i]; // 0xA8EC7C
		if (techno->Owner->IsControlledByCurrentPlayer()) { // +0x21C; 0x50B6F0
			if (planning) {
				continue;
			}
			if (techno->IsSelected && TechnoClass::Flag_843108) { // +0x83; 0x843108
				// Slot 270; every techno that is not a foot has the bare
				// return at 0x459E60 there.
				techno->DrawActionLines(false, false);
			}
		} else {
			if (techno->IsPsychicSensed() // 0x43B150
				&& techno != nullptr
				&& (techno->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0 // +0x14
				&& !techno->InLimbo) { // +0x81
				static_cast<FootClass *>(techno)->DrawPulsingActionLine(); // 0x4DC340
			}
			if (planning) {
				continue;
			}
		}
		if (techno->Health != 0) { // +0x6C
			if (techno->CaptureManager != nullptr && techno->CaptureManager->NeedsToDrawLinks()) { // +0x2BC; 0x472640
				techno->CaptureManager->DrawLinks(); // 0x472160
			}
			if (techno->Health != 0 && techno->MindControlledBy != nullptr // +0x2C0
				&& techno->MindControlledBy->CaptureManager != nullptr
				&& techno->MindControlledBy->CaptureManager->NeedsToDrawLinks()) {
				techno->MindControlledBy->CaptureManager->DrawLinks();
			}
		}
		AirstrikeClass * const strike = techno->Airstrike; // +0x294
		if (strike != nullptr && strike->Owner == techno && strike->Target != nullptr // +0x4C, +0x50
			&& strike->Target->WhatAmI() == AbstractType::Building) { // slot 11
			// The line to the target flickers around it: up to 15 leptons
			// across (cos of 0.37 of the clock) and up (sin of the clock),
			// the clock timeGetTime shifted down by FlickerClockShift.
			unsigned const clock = Platform_TimeGetTime() >> (FlickerClockShift & 0x1F); // 0x7E1530; 0x842900
			CoordStruct centre;
			strike->Target->GetCoords(&centre); // slot 18
			double const phase = static_cast<double>(clock); // fild of the 64-bit zero-extended value
			int const up = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::sin(phase), 15.0), centre.Z)); // 0x4CACB0
			int const side = FPU::Ftol(
				FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(FPU::Chop_Multiply(phase, 0.37)), 15.0), centre.X)); // 0x4CAD00
			CoordStruct flh;
			techno->GetFLH(&flh, 0, CoordStruct{0, 0, 0}); // slot 44
			if constexpr (Library::Points) {
				// LIBRARY Delta6 AirstrikeLineColor= (Phobos 0.5): the designator's.
				Library::Delta6::Set_Flare(techno);
			}
			TechnoClass::DrawFlickerLine(flh, CoordStruct{side, centre.Y, up}); // 0x705860
			if constexpr (Library::Points) {
				Library::Delta6::Set_Flare(nullptr);
			}
		}
	}
	if (planning) {
		Planning::DrawHighlights(); // 0x63B2F0
	}
	DrawPixelEffects(&bounds, &bounds); // 0x6D7840
	DSurface::Temp = saved;
	surface->Unlock(); // slot 24

	// The countdowns, from the bottom line up.
	int line = 0;
	ScenarioClass * const scenario = ScenarioClass::Instance; // 0xA8B230
	if (scenario->MissionTimer.StartTime != -1) { // +0x11E8
		int const left = TimeLeft(scenario->MissionTimer);
		// LIBRARY Delta4 RealTimeTimers= (Phobos 0.4): in real seconds.
		DrawTimer(0, ColorScheme::Array.Items[HouseClass::CurrentPlayer->ColorSchemeIndex], // 0xB054D4; 0xA83D4C, +0x16054
			Library::Points ? Library::Delta4::Timer_Seconds(left) : left / 15,
			scenario->MissionTimerTextCSF, nullptr, nullptr); // +0x11F4; 0x6D4B50
		line = 1;
	}
	int const timers = SuperClass::ShowTimers.Count; // 0xA83D60, read once
	for (int i = 0; i < timers; ++i) {
		SuperClass * const super = SuperClass::ShowTimers.Items[i]; // 0xA83D54
		// LIBRARY Gamma11 SW.TimerVisibility= (Ares 2.0).
		if (Library::Points ? !Library::Gamma11::Timer_Visible(super) : false) {
			continue;
		}
		if (super->IsSuspended && SessionClass::Instance.GameMode == 0) { // +0x70; 0xA8B238
			// A suspended weapon in a campaign whose timer has not moved
			// shows nothing.
			if (TimeLeft(super->RechargeTimer) == super->GetRechargeTime()) { // +0x30; 0x6CC260
				continue;
			}
		}
		// LIBRARY Delta6 SuperWeaponTimer.Percentage=, ShowTimer.Percentage=
		// (Phobos 0.5): the charge in percent in place of the time.
		if (Library::Points) {
			Library::Delta6::Set_Timer_Percent(Library::Delta6::Timer_Percent(super, TimeLeft(super->RechargeTimer)));
		}
		DrawTimer(line, ColorScheme::Array.Items[super->Owner->ColorSchemeIndex],
			Library::Points ? Library::Delta4::Timer_Seconds(TimeLeft(super->RechargeTimer)) : TimeLeft(super->RechargeTimer) / 15,
			super->Type->UIName, reinterpret_cast<unsigned long long *>(&super->BlinkTimer), &super->BlinkState); // +0x2C, +0x28 (+0x60), +0x48, +0x40
		if (Library::Points) {
			Library::Delta6::Set_Timer_Percent(-1);
		}
		++line;
	}
	int const houses = HouseClass::ArrayCount; // 0xA80238, read once
	for (int i = 0; i < houses; ++i) {
		HouseClass * const house = HouseClass::ArrayItems[i]; // 0xA8022C
		int const left = TimeLeft(house->PowerBlackoutTimer); // +0x2A4
		if (left > 0) {
			ColorScheme * const scheme = ColorScheme::Array.Items[house->ColorSchemeIndex];
			WideChar const * const text
				= StringTable::LoadString("MSG:BlackoutTimer", nullptr, "D:\\ra2mdpost\\Tactical.CPP", 0x1C4); // 0x734E60
			DrawTimer(line, scheme, Library::Points ? Library::Delta4::Timer_Seconds(left) : left / 15, text, nullptr, nullptr);
			++line;
		}
	}
	DrawScreenText(ScreenText); // +0x24; 0x6D4E20
	field_D7C = false;
	Redrawing = false;
}

// gamemd 0x6DAD60 TacticalClass::DrawWaypoints(bool) (?)
void TacticalClass::DrawWaypoints(bool alpha)
{
	int dash = static_cast<int>(0x7FFFFFFFu - static_cast<unsigned>(Unsorted::CurrentFrame)) % 15; // 0xA8ED84
	int const first = MouseClass::GetCursorFrame(60);  // 0x5BE970
	int const frames = MouseClass::GetCursorCount(60); // 0x5BE990
	int const frame = MouseFrameIndex % frames + first; // +0xDA0
	if (Unsorted::ArmageddonMode) { // 0xA8ED6B
		return;
	}
	ConvertClass * const mouse = WWMouseClass::MousePalette; // 0x87F6C8
	unsigned char * const kept = static_cast<unsigned char *>(mouse->PaletteData) + 2; // +0x174
	unsigned char saved[16];
	for (int i = 0; i < 16; ++i) {
		saved[i] = kept[i];
	}
	if (WaypointShape == nullptr) { // 0xB0E644
		WaypointShape = static_cast<SHPStruct *>(MixFileClass::Retrieve("MOUSE.SHA", false)); // 0x82604C; 0x5B40B0
	}
	int const top = DSurface::ViewBounds.Y + 1; // 0x886FA4
	int const scheme = ScenarioClass::Instance->Theater != 1 ? 14 : 12; // +0x1258
	for (int path = 0; path < 12; ++path) {
		HouseClass::CurrentPlayer->EnsurePlanningPathExists(path); // 0xA83D4C; 0x504740
		int const count = HouseClass::CurrentPlayer->PlanningPaths[path]->Waypoints.Count; // +0x210; +0x38
		if (count != 0) {
			DisplayClass::ColorMouseForPath(path); // 0x4AEA20
		}
		for (int index = 0; index < count; ++index) {
			WaypointClass * const waypoint = HouseClass::CurrentPlayer->PlanningPaths[path]->GetWaypoint(index); // 0x763980
			Point2D projected;
			ProjectLeptons(&projected, waypoint->X, waypoint->Y); // 0x6D1EB0
			Point2D start{Div256(projected.X), Div256(projected.Y) - AdjustForZ(waypoint->Unknown_08)}; // 0x6D20E0
			start -= TacticalPos; // +0xB0; 0x6DC4C0
			bool visible = start.X >= -360 && start.X <= view_bound.Width + 360 && start.Y >= -180
				&& start.Y <= view_bound.Height + 180; // 0xB0CE30, 0xB0CE34
			if (visible) {
				// The waypoint's three words as a coordinate (its third is
				// its height).
				CoordStruct const where{waypoint->X, waypoint->Y, waypoint->Unknown_08};
				bool const shrouded = MapClass::Instance.IsLocationShrouded(where); // 0x586360
				visible = alpha ? shrouded : !shrouded;
			}
			start.Y += DSurface::ViewBounds.Y;
			if (visible) {
				Point2D const at{start.X, start.Y - top};
				CC_Draw_Shape(DSurface::Temp, mouse, WaypointShape, frame, &at, &DSurface::ViewBounds, 0x600, nullptr, 0,
					0, 1000, 0, nullptr, 0, 0, 0); // 0x4AED70
				Format(WaypointText, u"%d", index); // 0xB0CD80, 0x81B3D0
				Point2D const textAt{start.X - 1, start.Y - top - 25};
				Point2D printed;
				Simple_Text_Print_Wide_Scheme(&printed, WaypointText, DSurface::Temp, &DSurface::ViewBounds, &textAt,
					ColorScheme::Array.Items[scheme], nullptr, 0x109, true); // 0x4A6010
			}
			WaypointClass * const next = HouseClass::CurrentPlayer->PlanningPaths[path]->GetWaypointAfter(waypoint); // 0x763BA0
			if (next == nullptr) {
				continue;
			}
			ProjectLeptons(&projected, next->X, next->Y);
			int const height = next->Unknown_08;
			// The height in pixels, rounded, one more from 728 leptons up.
			int const rise = FPU::Ftol(FPU::Chop_Add(
				FPU::Chop_Add(FPU::Chop_Multiply(height, HeightToPixelFactor), height >= 728 ? 1 : 0), 0.5)); // 0xB0CD48; 0x7E1738
			Point2D end{Div256(projected.X) - TacticalPos.X,
				Div256(projected.Y) - rise - TacticalPos.Y + DSurface::ViewBounds.Y};
			if (!Line_In_Bounds(&start, &end, &DSurface::ViewBounds)) { // 0x7BC2B0
				continue;
			}
			int const color = mouse->BytesPerPixel == 1 // +0x04
				? static_cast<unsigned char const *>(mouse->PaletteData)[3]
				: static_cast<unsigned short const *>(mouse->PaletteData)[3];
			if (path == HouseClass::CurrentPlayer->SelectedPathIndex) { // +0x20C
				dash = DSurface::Temp->DrawDashedLine_(&start, &end, color, WaypointDashes, dash, alpha); // slot 19
			} else {
				DSurface::Temp->DrawLine_(&start, &end, color, alpha); // slot 20
			}
		}
	}
	for (int i = 0; i < 16; ++i) {
		kept[i] = saved[i];
	}
}
