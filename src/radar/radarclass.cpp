#include "radar/radarclass.h"

#include "pending/seams_upper.h"

#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "runtime/fpu.h"

RadarClass RadarClass::Instance;

// gamemd 0x6562D0 RadarClass::RefreshCrd(Point2D*)
void RadarClass::RefreshCrd(Point2D const * point)
{
	// The executable reads through the surface and the bit array without a
	// check (a fault before the radar is set up); nothing is refreshed
	// here then.
	if (unknown_121C == nullptr || unknown_1274 == nullptr) {
		return;
	}
	if (point->X < 0 || unknown_121C->GetWidth() <= point->X) {
		return;
	}
	if (point->Y < 0 || point->Y >= unknown_121C->GetHeight()) {
		return;
	}
	// The width is asked a second time for the pixel's index.
	int const index = unknown_121C->GetWidth() * point->Y + point->X;
	unsigned char & bits = unknown_1274[index >> 3];
	unsigned char const mask = static_cast<unsigned char>(1 << (index & 7));
	if ((bits & mask) != 0) {
		return;
	}
	bits |= mask;
	// DynamicVectorClass<Point2D>::AddItem, inlined in the executable. A
	// point the full vector cannot take is dropped, its bit stays set.
	unknown_points_125C.AddItem(*point);
	unknown_bool_14D9 = true;
}

// gamemd 0x6551C0 RadarClass::QueueCell(CellStruct const *) (?)
void RadarClass::QueueCell(CellStruct const * cell)
{
	// Searched from the last entry down. A cell that is already queued
	// returns at once, without setting the dirty flag again.
	for (int index = unknown_cells_1224.Count - 1; index >= 0; --index) {
		CellStruct const & queued = unknown_cells_1224.Items[index];
		if (queued.X == cell->X && queued.Y == cell->Y) {
			return;
		}
	}
	// DynamicVectorClass<CellStruct>::AddItem, inlined in the executable.
	// The flag is set even when the full vector could not take the cell.
	unknown_cells_1224.AddItem(*cell);
	unknown_bool_14D9 = true;
}

// gamemd 0x6565A0 RadarClass::RefreshCell(CellStruct const *) (?)
void RadarClass::RefreshCell(CellStruct const * cell)
{
	if (unknown_121C == nullptr) {
		return;
	}
	// The cell in radar coordinates: two wide, except at the left edge
	// (column -1 is drawn as column 0) and at the right edge (column
	// 2 * width - 1 of the playable area), where one column is left.
	// MERGE: the playable area is this object's own field at +0x104.
	RectangleStruct area;
	area.X = unknown_1490 - cell->Y + cell->X;
	area.Y = cell->Y - unknown_1498 + cell->X;
	area.Width = 2;
	if (area.X == -1) {
		area.X = 0;
		area.Width = 1;
	}
	else if (area.X == MapClass::Instance.VisibleRect.Width * 2 - 1) {
		area.Width = 1;
	}
	area.Height = 1;

	RectangleStruct const bounds(0, 0, unknown_1240, unknown_1244);
	RectangleStruct clipped;
	Drawing::Intersect(&clipped, area, bounds, nullptr, nullptr);
	area = clipped;

	int const width = unknown_121C->GetWidth();
	int const height = unknown_121C->GetHeight();
	if (area.Width <= 0 || area.Height <= 0) {
		return;
	}
	// Each edge is the radar coordinate times the factor (an integer times
	// a float on the x87, chopped), one pixel further out, and kept inside
	// the surface.
	double const factor = RadarSizeFactor;
	int left = FPU::Ftol(FPU::Chop_Multiply(area.X, factor)) - 1;
	if (left < 0) {
		left = 0;
	}
	int right = FPU::Ftol(FPU::Chop_Multiply(area.Width + area.X, factor)) + 1;
	if (right >= width) {
		right = width;
	}
	int top = FPU::Ftol(FPU::Chop_Multiply(area.Y, factor)) - 1;
	if (top < 0) {
		top = 0;
	}
	int bottom = FPU::Ftol(FPU::Chop_Multiply(area.Height + area.Y, factor)) + 1;
	if (bottom >= height) {
		bottom = height;
	}
	for (int y = top; y < bottom; ++y) {
		for (int x = left; x < right; ++x) {
			Point2D const pixel{x, y};
			RefreshCrd(&pixel);
		}
	}
}

// gamemd 0x6557F0 RadarClass::GetCrdOnRadar(Point2D*, CoordStruct*, bool)
Point2D * RadarClass::GetCrdOnRadar(Point2D * result, CoordStruct const * coords, bool clamp) const
{
	// Each sum is loaded as an integer, multiplied by the factor (a float)
	// and by 1 / 256 (the float at 0x7F0424) on the x87, and truncated.
	// The second product is by a power of two and so exact.
	double const factor = RadarSizeFactor;
	int x = FPU::Ftol(FPU::Chop_Multiply((unknown_1490 << 8) - coords->Y + coords->X, factor) * 0.00390625);
	int y = FPU::Ftol(FPU::Chop_Multiply(coords->Y - (unknown_1498 << 8) + coords->X, factor) * 0.00390625);
	if (clamp) {
		if (x < 0) {
			x = 0;
		}
		if (x >= unknown_rect_149C.Width) {
			x = unknown_rect_149C.Width - 1;
		}
		if (y < 0) {
			y = 0;
		}
		if (y >= unknown_rect_149C.Height) {
			y = unknown_rect_149C.Height - 1;
		}
	}
	result->X = x;
	result->Y = y;
	return result;
}

// gamemd 0x653830 RadarClass::RevealFogShroud(CellStruct *, HouseClass *, bool)
bool RadarClass::RevealFogShroud(CellStruct const * cell, HouseClass * house, bool increase)
{
	// DisplayClass's body, called by address (not through the vtable) on
	// the same object; the answer is normalized to a bool.
	return DisplayClass::Instance.RevealFogShroud(cell, house, increase) != false;
}

// gamemd 0x653810 RadarClass::MapCell(CellStruct *, HouseClass *)
bool RadarClass::MapCell(CellStruct * cell, HouseClass * house)
{
	// MERGE: `this` in the executable (the Map object).
	return Seam::DisplayClass_MapCell(&DisplayClass::Instance, cell, house) != false; // 0x4A9890
}

#include "runtime/fpu.h"

// gamemd 0x6550C0 RadarClass::GetCellRect(RectangleStruct *, CellStruct const *) const (?)
// From the disassembly; named by behavior.
RectangleStruct * RadarClass::GetCellRect(RectangleStruct * result, CellStruct const * cell) const
{
	int const x = cell->X; // sign-extended words
	int const y = cell->Y;
	int const left = unknown_rect_149C.X; // +0x149C
	// fild, fmul by the float factor (+0x1488), fiadd, _ftol.
	int column = FPU::Ftol(FPU::Chop_Add(
		FPU::Chop_Multiply(static_cast<double>(unknown_1490 - y + x), static_cast<double>(RadarSizeFactor)), // +0x1490
		static_cast<double>(left)));
	int const row = FPU::Ftol(FPU::Chop_Add(
		FPU::Chop_Multiply(static_cast<double>(y - unknown_1498 + x), static_cast<double>(RadarSizeFactor)), // +0x1498
		static_cast<double>(unknown_rect_149C.Y))); // +0x14A0
	if (column == left - 1) {
		++column;
	}
	*result = RectangleStruct{column, row, 1, 1};
	return result;
}

#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

// gamemd 0x657CE0 RadarClass::sub_657CE0()
void RadarClass::sub_657CE0()
{
	// See the header for the missing surface.
	if (unknown_121C == nullptr) {
		return;
	}
	if (Game::hWnd == nullptr) { // 0xB73550
		if (unknown_1220 != nullptr) { // read unchecked in the original
			RectangleStruct from;
			RectangleStruct to;
			RectangleStruct const * const fromRect = unknown_1220->GetRect(&from); // +0x1220, slot 30
			RectangleStruct const * const toRect = unknown_121C->GetRect(&to);     // +0x121C
			unknown_121C->CopyFromPart(toRect, unknown_1220, fromRect, false, true); // slot 2
		}
		sub_656150();
		return;
	}
	int const width = unknown_121C->GetWidth();   // slot 31
	int const height = unknown_121C->GetHeight(); // slot 32
	for (int y = 0; y < height; ++y) {
		for (int x = 0; x < width; ++x) {
			Point2D const point{x, y};
			RedrawPixel(&point);
		}
	}
}

// gamemd 0x655C50 RadarClass::RedrawPixel(Point2D const *) (?)
// (Ghidra's FUN_00655C50; from the disassembly: the pseudocode drops the
// x87 part.)
void RadarClass::RedrawPixel(Point2D const * point)
{
	if (HouseClass::CurrentPlayer == nullptr) { // 0xA83D4C
		return;
	}
	// The surfaces and the table are read unchecked in the original;
	// without the radar's surface or the table nothing happens here.
	if (unknown_121C == nullptr || unknown_1258 == nullptr || unknown_1258->Buckets == nullptr) {
		return;
	}
	RectangleStruct whole;
	RectangleStruct const * const rect = unknown_121C->GetRect(&whole); // +0x121C, slot 30
	int const x = point->X;
	int const y = point->Y;
	if (x < rect->X || x >= rect->X + rect->Width || y < rect->Y || y >= rect->Y + rect->Height) {
		return;
	}

	// The pixel's cell: fild, fdiv by the float factor, fisub / fiadd, then
	// (b + a) * 0.5f + 0.5 and (b - a) * 0.5f + 0.5 through _ftol, of which
	// the low words are kept.
	double const factor = RadarSizeFactor; // +0x1488
	double const a = FPU::Chop_Subtract(FPU::Chop_Divide(x, factor), unknown_1490); // +0x1490
	double const b = FPU::Chop_Add(FPU::Chop_Divide(y, factor), unknown_1498);      // +0x1498
	short const cellX = static_cast<short>(FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Add(b, a), 0.5), 0.5)));
	short const cellY = static_cast<short>(FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Subtract(b, a), 0.5), 0.5)));
	CoordStruct centre{cellX * 256 + 128, cellY * 256 + 128, 0};
	centre.Z = MapClass::Instance.GetZPos(centre); // the Map object 0x87F7E8
	bool const shrouded = Game::hWnd != nullptr && MapClass::Instance.IsLocationShrouded(centre); // 0xB73550
	bool const gapped = Game::hWnd != nullptr && MapClass::Instance.IsLocationGapCovered(centre);

	Surface * const surface = unknown_121C;
	bool drawn = false;
	DynamicVectorClass<TrackedObject> const & bucket = unknown_1258->Buckets[(x - y * 5) & 0xFF]; // +0x1258
	int const count = bucket.Count; // read once
	for (int i = 0; i < count; ++i) {
		TrackedObject const & entry = bucket.Items[i];
		TechnoClass * const object = entry.Object;
		if (entry.Position.X != point->X || entry.Position.Y != point->Y) {
			continue;
		}
		if (shrouded && !object->Owner->IsControlledByCurrentPlayer()) { // +0x21C
			continue;
		}
		if (object->GetTechnoType()->RadarInvisible // slot 33; +0x22F
			&& !HouseClass::CurrentPlayer->IsAlliedWith(static_cast<ObjectClass const *>(object))) {
			continue;
		}
		if (object->GetTechnoType()->Insignificant        // +0x232
			&& !object->GetTechnoType()->RadarVisible     // +0xC9B
			&& (object->Owner == nullptr || object->Owner->Type->MultiplayPassive)) { // house +0x34; +0x1A6
			continue;
		}
		// (The original tests the object for null only here, after having
		// read through it.)
		HouseClass const * house = object->Owner;
		if (object->IsDisguised()) {                 // slot 49
			house = object->GetDisguiseHouse(false); // slot 52
		}
		unsigned color;
		if (house != nullptr) {
			color = static_cast<unsigned>(house->Color.B >> (Drawing::BlueShiftRight & 31)) << (Drawing::BlueShiftLeft & 31) // +0x56FB
				| static_cast<unsigned>(house->Color.G >> (Drawing::GreenShiftRight & 31)) << (Drawing::GreenShiftLeft & 31) // +0x56FA
				| static_cast<unsigned>(house->Color.R >> (Drawing::RedShiftRight & 31)) << (Drawing::RedShiftLeft & 31);   // +0x56F9
		} else {
			// Quirk kept: the scheme's shade index itself is the colour.
			color = static_cast<unsigned>(ColorScheme::Find("LightGrey", 1)->MainShadeIndex); // 0x836ECC; +0x330
		}
		// CDTimerClass::GetTimeLeft, inlined.
		int left = object->RadarFlashTimer.TimeLeft; // +0x17C
		bool flashing = true;
		if (object->RadarFlashTimer.StartTime != -1) { // +0x174
			int const elapsed = Unsorted::CurrentFrame - object->RadarFlashTimer.StartTime; // 0xA8ED84
			if (elapsed >= left) {
				flashing = false;
			} else {
				left -= elapsed;
			}
		}
		// Deliberate change: a FlashFrameTime of 0 is no flash (the
		// original divides by zero).
		int const step = RulesClass::Instance->FlashFrameTime; // +0x88
		if (flashing && left > 0 && step != 0 && ((left - 1) / step) % 2 == 1
			&& object->Owner == HouseClass::CurrentPlayer) {
			surface->SetPixel(point, ~color); // slot 9
		} else {
			surface->SetPixel(point, color);
		}
		drawn = true;
		break;
	}
	if (!drawn) {
		if (gapped) {
			// The terrain's pixel with every component halved. Without the
			// terrain picture (read unchecked in the original) it counts
			// as black.
			unsigned const pixel = unknown_1220 != nullptr ? unknown_1220->GetPixel(point) & 0xFFFFu : 0; // +0x1220, slot 10
			unsigned const red = ((pixel >> (Drawing::RedShiftLeft & 31)) << (Drawing::RedShiftRight & 31)) & 0xFF;
			unsigned const green = ((pixel >> (Drawing::GreenShiftLeft & 31)) << (Drawing::GreenShiftRight & 31)) & 0xFF;
			unsigned const blue = ((pixel >> (Drawing::BlueShiftLeft & 31)) << (Drawing::BlueShiftRight & 31)) & 0xFF;
			surface->SetPixel(point, ((blue >> 1) >> (Drawing::BlueShiftRight & 31)) << (Drawing::BlueShiftLeft & 31)
				| ((green >> 1) >> (Drawing::GreenShiftRight & 31)) << (Drawing::GreenShiftLeft & 31)
				| ((red >> 1) >> (Drawing::RedShiftRight & 31)) << (Drawing::RedShiftLeft & 31));
		} else if (shrouded) {
			surface->SetPixel(point, 0);
		} else {
			surface->SetPixel(point, unknown_1220 != nullptr ? unknown_1220->GetPixel(point) : 0);
		}
	}

	// The pixel on the screen joins the redrawn rectangle.
	int const screenX = point->X + unknown_rect_149C.X; // +0x149C
	int const screenY = point->Y + unknown_rect_149C.Y; // +0x14A0
	RectangleStruct & dirty = unknown_rect_120C;        // +0x120C
	if (dirty.Width <= 0 || dirty.Height <= 0) {
		dirty = RectangleStruct{screenX, screenY, 1, 1};
		return;
	}
	int left = dirty.X;
	int top = dirty.Y;
	int width = dirty.Width;
	int height = dirty.Height;
	if (left > screenX) {
		width += left - screenX;
		left = screenX;
	}
	if (top > screenY) {
		height += top - screenY;
		top = screenY;
	}
	// Quirk kept: one more than the pixel needs (+2, not +1); the test
	// reads the width as it was after the step above.
	if (width + left < screenX + 1) {
		width = screenX - left + 2;
	}
	if (height + top < screenY + 1) {
		height = screenY - top + 2;
	}
	dirty = RectangleStruct{left, top, width, height};
}

#include "house/houseclass.h"
#include "techno/technoclass.h"

#include <cstring>

// gamemd 0x655560 RadarClass::TrackObject(TechnoClass *, int, int) (?)
void RadarClass::TrackObject(TechnoClass * object, int x, int y)
{
	// See the header for the missing surface or table.
	if (unknown_121C == nullptr || unknown_1258 == nullptr || unknown_1258->Buckets == nullptr) {
		return;
	}
	RectangleStruct buffer;
	RectangleStruct const rect = *unknown_121C->GetRect(&buffer); // +0x121C; slot 30
	if (x < rect.X || rect.Width + rect.X <= x || y < rect.Y || rect.Y + rect.Height <= y) {
		if (object->WhatAmI() == AbstractType::Building) { // slot 11
			return;
		}
		if (x < rect.X) {
			x = rect.X;
		}
		if (rect.X + rect.Width <= x) {
			x = rect.X + rect.Width - 1;
		}
		if (y < rect.Y) {
			y = rect.Y;
		}
		if (rect.Y + rect.Height <= y) {
			y = rect.Y + rect.Height - 1;
		}
		object->RadarPosition.X = x; // +0x208
		object->RadarPosition.Y = y; // +0x20C
	}
	DynamicVectorClass<TrackedObject> & bucket = unknown_1258->Buckets[(x - y * 5) & 0xFF]; // +0x1258
	for (int i = 0; i < bucket.Count; ++i) {
		TrackedObject const & entry = bucket.Items[i];
		if (entry.Object == object && entry.Position.X == x && entry.Position.Y == y) {
			return;
		}
	}
	// DynamicVectorClass::AddItem's growth rule, inlined in both branches.
	bool room = bucket.Count < bucket.Capacity;
	if (!room && (bucket.IsAllocated || bucket.Capacity == 0) && bucket.CapacityIncrement > 0) {
		room = bucket.SetCapacity(bucket.Capacity + bucket.CapacityIncrement, nullptr); // slot 2
	}
	if (room) {
		TrackedObject const entry{object, Point2D{x, y}, object};
		if (object->Owner == HouseClass::CurrentPlayer) { // +0x21C; 0xA83D4C
			// The player's own objects go in front (memmove of the rest).
			if (bucket.Count != 0) {
				std::memmove(static_cast<void *>(bucket.Items + 1), bucket.Items,
					static_cast<std::size_t>(bucket.Count) * sizeof(TrackedObject));
			}
			bucket.Items[0] = entry;
			++bucket.Count;
		} else {
			bucket.Items[bucket.Count] = entry;
			++bucket.Count;
		}
	}
	Point2D const pixel{x, y};
	RefreshCrd(&pixel); // 0x6562D0
	unknown_bool_14D9 = true;
}

// gamemd 0x655740 RadarClass::UntrackObject(TechnoClass *, int, int) (?)
void RadarClass::UntrackObject(TechnoClass * object, int x, int y)
{
	// The table is read unchecked in the original; nothing without one.
	if (unknown_1258 == nullptr || unknown_1258->Buckets == nullptr) {
		return;
	}
	DynamicVectorClass<TrackedObject> & bucket = unknown_1258->Buckets[(x - y * 5) & 0xFF]; // +0x1258
	TrackedObject const probe{object, Point2D{x, y}, object};
	int index = bucket.FindItemIndex(probe); // slot 4
	if (index == -1 || index >= bucket.Count) {
		return;
	}
	// DynamicVectorClass::RemoveItem, inlined.
	--bucket.Count;
	for (; index < bucket.Count; ++index) {
		bucket.Items[index] = bucket.Items[index + 1];
	}
	Point2D const pixel{x, y};
	RefreshCrd(&pixel); // 0x6562D0
	unknown_bool_14D9 = true;
}

#include "convert/colorscheme.h"
#include "lighting/lightconvertclass.h"

// gamemd 0x656150 RadarClass::sub_656150() (?)
void RadarClass::sub_656150()
{
	// See the header for the missing surface, bits or table.
	if (unknown_121C == nullptr || unknown_1274 == nullptr || unknown_1258 == nullptr || unknown_1258->Buckets == nullptr) {
		return;
	}
	int const height = unknown_121C->GetHeight(); // slot 32
	int const width = unknown_121C->GetWidth();   // slot 31
	int const pixels = width * height;
	// (pixels / 8, toward zero) + 1 bytes of bits.
	std::memset(unknown_1274, 0, static_cast<std::size_t>(((pixels + ((pixels >> 31) & 7)) >> 3) + 1)); // +0x1274
	for (int index = 0; index < 256; ++index) {
		DynamicVectorClass<TrackedObject> & bucket = unknown_1258->Buckets[index]; // +0x1258
		for (int i = 0; i < bucket.Count; ++i) {
			TrackedObject const & entry = bucket.Items[i];
			TechnoClass * const object = entry.Object;
			// The width is asked anew for every entry.
			int const bit = unknown_121C->GetWidth() * entry.Position.Y + entry.Position.X;
			unsigned char & bits = unknown_1274[bit >> 3];
			unsigned char const mask = static_cast<unsigned char>(1 << (bit & 7));
			if ((bits & mask) != 0) {
				continue;
			}
			bits |= mask;
			ColorScheme * scheme = ColorScheme::Array.Items[object->Owner->ColorSchemeIndex]; // +0x21C; house +0x16054
			if (object->IsDisguised()) { // slot 49
				if (object->GetDisguiseHouse(false) == nullptr) { // slot 52
					scheme = ColorScheme::Find("LightGrey", 1); // 0x68CA50; the name at 0x836ECC
				} else {
					scheme = ColorScheme::Array.Items[object->GetDisguiseHouse(false)->ColorSchemeIndex];
				}
			}
			int const shade = scheme->MainShadeIndex;                 // +0x330
			ConvertClass const * const convert = scheme->LightConvert; // +0x30C
			unsigned color;
			if (convert->BytesPerPixel == 1) { // +0x04
				color = static_cast<unsigned char const *>(convert->PaletteData)[shade]; // +0x174
			} else {
				unsigned short word;
				std::memcpy(&word, static_cast<unsigned char const *>(convert->PaletteData) + shade * 2, sizeof word);
				color = word;
			}
			unknown_121C->SetPixel(&entry.Position, color); // slot 9
		}
	}
}

#include "buildingtype/buildingtypeclass.h"

// gamemd 0x656580 RadarClass::GetFoundationPixels(BuildingTypeClass *) (?)
DynamicVectorClass<Point2D> * RadarClass::GetFoundationPixels(BuildingTypeClass const * type)
{
	return &FoundationTypePixels[static_cast<int>(type->Shape)]; // +0x1278 (0xC5 * 0x18); type +0xEF0
}
