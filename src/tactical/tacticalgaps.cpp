// TacticalClass: the code between the functions (wave 25b, upper range).
// Small members no caller reaches, converted from the disassembly.
#include "tactical/tacticalclass.h"

#include "cell/cellclass.h"
#include "foggedobject/foggedobjectclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "map/mapclass.h"

namespace {

// The origin UnprojectScaledFromOrigin subtracts: -1 both in the
// executable's data until its first call.
int OriginX = -1; // 0x842904
int OriginY = -1; // 0x842908

// A signed division by 576 toward zero (the executable multiplies by
// 0x38E38E39 and shifts the high word by 7).
int Div576(int value)
{
	return value / 576;
}

} // namespace

// gamemd 0x6D4E00 TacticalClass::ClearScreenText() (?)
void TacticalClass::ClearScreenText()
{
	EndGameGraphicsFrame = -1; // +0xA4
	ScreenText[0] = 0; // +0x24
}

// gamemd 0x6D5F30 TacticalClass::CopyTilesToView() (?)
void TacticalClass::CopyTilesToView()
{
	DSurface::Temp->CopyFromPart(&DSurface::ViewBounds, Game::TileSurface, &DSurface::ViewBounds, false, true); // 0x887314, 0x886FA0, 0x8872FC; slot 2
}

// gamemd 0x6D61C0 TacticalClass::ProjectLeptonsTo(int, int, int *, int *) (?)
void TacticalClass::ProjectLeptonsTo(int x, int y, int * px, int * py)
{
	*px = (x * 60) / 2;
	*py = (x * 30) / 2;
	*px += (y * -60) / 2;
	*py += (y * 30) / 2;
}

// gamemd 0x6D6220 TacticalClass::UnprojectPixels(int, int, int *, int *) (?)
void TacticalClass::UnprojectPixels(int x, int y, int * lx, int * ly)
{
	int const twice = y * 2;
	*lx = Div576((twice + x) * 15) - 0x10000;
	*ly = Div576((twice - x) * 15) + 0x10000;
}

// gamemd 0x6D6280 TacticalClass::UnprojectScaled(int, int, int *, int *) (?)
void TacticalClass::UnprojectScaled(int x, int y, int * lx, int * ly)
{
	int const across = x << 8;
	int const twice = (y << 8) * 2;
	*lx = Div576((twice + across) * 15) - 0x10000;
	*ly = Div576((twice - across) * 15) + 0x10000;
}

// gamemd 0x6D6370 TacticalClass::UnprojectScaledFromOrigin(int, int, int *, int *) (?)
void TacticalClass::UnprojectScaledFromOrigin(int x, int y, int * lx, int * ly)
{
	int const across = x << 8;
	int const twice = (y << 8) * 2;
	int const first = Div576((twice + across) * 15) - 0x10000;
	int const second = Div576((twice - across) * 15) + 0x10000;
	if (OriginX == -1 && OriginY == -1) {
		OriginY = 0x10000;
		OriginX = -0x10000;
	}
	*lx = first - OriginX;
	*ly = second - OriginY;
}

// gamemd 0x6D6A90 TacticalClass::GetFloorHeightAt(Point2D const *) const (?)
int TacticalClass::GetFloorHeightAt(Point2D const * leptons) const
{
	CellClass const * const cell = MapClass::Instance.GetTargetCell(*leptons); // 0x87F7E8; 0x565730
	Point2D const position{leptons->X, leptons->Y}; // a copy on the stack
	return cell->GetFloorHeight(position); // 0x47B3A0
}

// gamemd 0x6D9910 TacticalClass::DrawFoggedObjectsIn(RectangleStruct const *) (?)
void TacticalClass::DrawFoggedObjectsIn(RectangleStruct const * area)
{
	FoggedObjectClass::DrawIn(*area); // 0x4D1890
}

// gamemd 0x6D84D0 TacticalClass::ClampedTacticalPos(Point2D *, Point2D const *) const (?)
Point2D * TacticalClass::ClampedTacticalPos(Point2D * out, Point2D const * point) const
{
	Point2D clamped = *point;
	if (ClampTacticalPos(&clamped) && !Unsorted::ArmageddonMode) { // 0x6D8640; 0xA8ED6B
		*out = clamped;
	} else {
		*out = *point;
	}
	return out;
}

// gamemd 0x6D8AE0 TacticalClass::ContainsCell(CellStruct const *) const (?)
bool TacticalClass::ContainsCell(CellStruct const * cell) const
{
	int const x = cell->X; // signed
	int const y = cell->Y;
	return x >= ContainingMapCoords.X && x < ContainingMapCoords.X + ContainingMapCoords.Width // +0xD80, +0xD88
		&& y >= ContainingMapCoords.Y && y < ContainingMapCoords.Y + ContainingMapCoords.Height; // +0xD84, +0xD8C
}

// gamemd 0x6D6BB0 TacticalClass::FindBridgeOwner(CellStruct const *) (?)
CellClass * TacticalClass::FindBridgeOwner(CellStruct const * cell)
{
	// BridgeOwner, an overlay index other than 0 (quirk kept: no overlay,
	// -1, passes) and BridgeDir as `across` asks.
	auto const owner = [](CellClass const * here, bool across) {
		unsigned const flags = here->Flags; // +0x140
		return (flags & static_cast<unsigned>(CellFlag::BridgeOwner)) != 0 && here->OverlayTypeIndex != 0 // +0x44
			&& ((flags & static_cast<unsigned>(CellFlag::BridgeDir)) != 0) == across;
	};
	static short const Steps[2] = {2, 1};
	for (short const step : Steps) {
		CellStruct at{static_cast<short>(cell->X + step), cell->Y};
		for (int i = 0; i < 5; ++i, ++at.Y) {
			CellClass * const here = MapClass::Instance.GetCellAt(at); // 0x5657A0
			if (owner(here, true)) {
				return here;
			}
		}
	}
	for (short const step : Steps) {
		CellStruct at{cell->X, static_cast<short>(cell->Y + step)};
		for (int i = 0; i < 5; ++i, ++at.X) {
			CellClass * const here = MapClass::Instance.GetCellAt(at);
			if (owner(here, false)) {
				return here;
			}
		}
	}
	return nullptr;
}
