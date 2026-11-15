// FootClass's lines to its target or destination (wave 17b, lower range):
// the action lines (slot 270) and the pulsing line drawn for a selected
// foot of another player.

#include "foot/footclass.h"

#include "cell/cellclass.h"
#include "color/colorstruct.h"
#include "convert/convertclass.h"
#include "drawing/clip.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "platform/time.h"
#include "runtime/timer.h"
#include "tactical/tacticalclass.h"
#include "ui/shapebuttonclass.h"

namespace {

// Entry `index` of the mouse palette (0x87F6C4) unpacked: a byte at one
// byte per pixel, else a word; each component the entry shifted right by
// the Drawing left shift (16 bits) and left by the right shift (8 bits).
ColorStruct PaletteColor(int index)
{
	ConvertClass const * const palette = ShapeButtonClass::PalettePal;
	unsigned const entry = palette->BytesPerPixel == 1 // +0x04
		? static_cast<unsigned char const *>(palette->PaletteData)[index] // +0x174
		: static_cast<unsigned short const *>(palette->PaletteData)[index];
	auto const part = [entry](int right, int left) {
		unsigned const shifted = (entry & 0xFFFFu) >> (right & 31);
		return static_cast<unsigned char>((shifted & 0xFFu) << (left & 31));
	};
	ColorStruct color;
	color.R = part(Drawing::RedShiftLeft, Drawing::RedShiftRight);     // 0x8A0DD0, 0x8A0DD4
	color.G = part(Drawing::GreenShiftLeft, Drawing::GreenShiftRight); // 0x8A0DE0, 0x8A0DE4
	color.B = part(Drawing::BlueShiftLeft, Drawing::BlueShiftRight);   // 0x8A0DD8, 0x8A0DDC
	return color;
}

// `color` packed with the Drawing shifts (each count taken mod 32).
unsigned PackColor(ColorStruct const & color)
{
	return (static_cast<unsigned>(color.R) >> (Drawing::RedShiftRight & 31)) << (Drawing::RedShiftLeft & 31)
		| (static_cast<unsigned>(color.G) >> (Drawing::GreenShiftRight & 31)) << (Drawing::GreenShiftLeft & 31)
		| (static_cast<unsigned>(color.B) >> (Drawing::BlueShiftRight & 31)) << (Drawing::BlueShiftLeft & 31);
}

// A 3 x 3 box at `point` less 2 each way, cut to DSurface::ViewBounds and
// filled on DSurface::Composite (slot 5).
void FillEndBox(Point2D const & point, unsigned color)
{
	Point2D const corner{point.X - 2, point.Y - 2};
	RectangleStruct const box(corner, 3, 3); // 0x45A130
	RectangleStruct cut;
	Drawing::Intersect(&cut, DSurface::ViewBounds, box, nullptr, nullptr); // 0x421B60; 0x886FA0
	DSurface::Composite->FillRect(cut, color); // 0x88731C
}

// The dash pattern at 0x822540 (the same five on, three off, twice as
// Surface::PatternLong, another copy).
bool const PulsePattern[16] = {
	true, true, true, true, true, false, false, false,
	true, true, true, true, true, false, false, false,
};

} // namespace

// Both drawings share where the line ends: the last queued destination
// (unknown_abstract_array_588, +0x58C/+0x598) or else Destination (+0x5A4),
// its centre (slot 18), raised over a bridge head: the cell (the
// position divided by 256 toward zero) legal and the cell under the
// position a bridge head, the height there plus the bridge height.
namespace {

CoordStruct DestinationEnd(FootClass const & foot)
{
	AbstractClass * const goal = foot.unknown_abstract_array_588.Count == 0
		? foot.Destination
		: foot.unknown_abstract_array_588.Items[foot.unknown_abstract_array_588.Count - 1];
	CoordStruct to;
	goal->GetCoords(&to); // slot 18
	CellStruct const cell{static_cast<short>(to.X / 256), static_cast<short>(to.Y / 256)};
	MapClass & map = MapClass::Instance; // 0x87F7E8
	if (map.CoordinatesLegal(cell) // 0x568300
		&& (map.GetTargetCell(Point2D{to.X, to.Y})->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) { // 0x565730; +0x140
		// The foot code's copy of the bridge height (0x8B3DF4), one
		// variable here.
		to.Z = map.GetZPos(to) + Unsorted::BridgeHeight; // 0x578080
	}
	return to;
}

} // namespace

// gamemd 0x4DC060 FootClass::DrawActionLines(bool, bool)
void FootClass::DrawActionLines(bool force, bool dashed)
{
	if (Target == nullptr && Destination == nullptr) { // +0x2B4; +0x5A4
		return;
	}
	// The timer's arithmetic is in line in the original.
	if (!force && TechnoClass::Timer_B0EA80.GetTimeLeft() <= 0) { // 0xB0EA80
		return;
	}
	if (Target != nullptr) {
		CoordStruct turret;
		vt_entry_300(&turret, 0); // slot 192
		CoordStruct aim;
		GetLeadAimCoords(&aim); // 0x70BCB0
		TechnoClass::DrawActionLine(turret, aim, PaletteColor(8), false, false); // 0x7049C0
		return;
	}
	CoordStruct const from = Location; // +0x9C
	CoordStruct const to = DestinationEnd(*this);
	TechnoClass::DrawActionLine(from, to, PaletteColor(3), dashed, false);
}

// gamemd 0x4DC340 FootClass::DrawPulsingActionLine() (?)
void FootClass::DrawPulsingActionLine()
{
	ColorStruct const white{0xFF, 0xFF, 0xFF};
	if (Target == nullptr && Destination == nullptr) {
		return;
	}
	CoordStruct from;
	CoordStruct to;
	if (Target != nullptr) {
		vt_entry_300(&from, 0); // slot 192
		GetLeadAimCoords(&to);  // 0x70BCB0
	} else {
		from = Location;
		to = DestinationEnd(*this);
	}
	Point2D start;
	Point2D end;
	TacticalClass::Instance->CoordsToClient(&from, &start); // 0x887324, 0x6D2140
	TacticalClass::Instance->CoordsToClient(&to, &end);
	start.Y += DSurface::ViewBounds.Y; // 0x886FA4; X is not moved
	end.Y += DSurface::ViewBounds.Y;

	ColorStruct color = Owner->Color; // +0x21C; +0x56F9
	unsigned const packed = PackColor(color);
	FillEndBox(start, packed);
	FillEndBox(end, packed);
	RectangleStruct const bounds = DSurface::ViewBounds; // a copy
	if (!Line_In_Bounds(&start, &end, &bounds)) { // 0x7BC2B0
		return;
	}
	unsigned const clock = Platform_TimeGetTime(); // timeGetTime
	unsigned ratio = clock & 0x3FF;
	if ((ratio & 0x200) == 0) {
		if ((ratio & 0x100) != 0) {
			ratio ^= 0xFF;
		}
		AdjustColor(color, static_cast<int>(ratio & 0xFF), white); // 0x6612C0
	}
	int const phase = static_cast<int>(0u - clock) >> 5 & 0xF;
	DSurface::Composite->DrawDashedLine_(&start, &end, static_cast<int>(PackColor(color)), PulsePattern, phase,
		false); // slot 19
}
