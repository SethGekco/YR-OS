#include "radar/radarclass.h"

#include "pending/seams_upper.h"

#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "game/initialvalues.h"
#include "runtime/fpu.h"
#include "tactical/tacticalclass.h"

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

// gamemd 0x653760 RadarClass::CellAtPixel(CellStruct *, Point2D const *) const (?)
CellStruct * RadarClass::CellAtPixel(CellStruct * result, Point2D const * pixel) const
{
	Point2D const point = *pixel;
	CoordStruct coords;
	CoordStruct const * const at = TacticalClass::Instance->ClientToCoords(&coords, point); // 0x6D2280
	if (at->X == InitialValues::g_b04900 && at->Y == InitialValues::g_b04904 && at->Z == InitialValues::g_b04908) {
		*result = CellStruct{InitialValues::g_b048c0, InitialValues::g_b048c2};
		return result;
	}
	// ArmageddonMode (0xA8ED6B) is tested; both branches make the same call.
	CellStruct cell;
	*result = *TacticalClass::Instance->CoordsToCell(&cell, &point); // 0x6D6590
	return result;
}

// gamemd 0x653830 RadarClass::RevealFogShroud(CellStruct *, HouseClass *, bool)
bool RadarClass::RevealFogShroud(CellStruct const * cell, HouseClass * house, bool increase)
{
	// DisplayClass's body, called by address (not through the vtable) on
	// the same object; the answer is normalized to a bool.
	return DisplayClass::Instance.RevealFogShroud(cell, house, increase) != false;
}

// gamemd 0x658770 RadarClass::GetToolTip(unsigned int)
WideChar const * RadarClass::GetToolTip(unsigned id)
{
	// DisplayClass's entry, called by address on the same object.
	return DisplayClass::Instance.GetCellToolTip(id); // 0x4AE4F0
}

// gamemd 0x653810 RadarClass::MapCell(CellStruct *, HouseClass *)
bool RadarClass::MapCell(CellStruct * cell, HouseClass * house)
{
	// MERGE: `this` in the executable (the Map object).
	return DisplayClass::Instance.MapCell(cell, house) != false; // 0x4A9890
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

#include "cell/cellclass.h"
#include "runtime/gamenew.h"
#include "runtime/pending.h"

#include <new>

// 0x6558B0 is a label inside the code, not a function of the ledger; its
// bytes: mov edx,[ecx+8]; eax = edx * 64 - edx, * 4 - edx; + [ecx+4].
unsigned RadarClass::TrackHash(TrackedObject const & key)
{
	unsigned const y = static_cast<unsigned>(key.Position.Y); // +0x08
	return static_cast<unsigned>(key.Position.X) + y * 251u;  // +0x04
}

// gamemd 0x654490 RadarClass::SetVisibleRect(RectangleStruct const &)
void RadarClass::SetVisibleRect(RectangleStruct const & rect)
{
	// MERGE: the map layer's body and fields are MapClass::Instance's, the
	// same object as this one in the executable.
	MapClass & map = MapClass::Instance;
	map.SetVisibleRect(rect); // 0x567230
	unknown_rect_149C.Height = 0;     // +0x14A8
	unknown_rect_149C.Y = 10000;      // +0x14A0
	unknown_rect_149C.X = 10000;      // +0x149C
	// 16-bit sums (the original keeps them in words and sign-extends them).
	short const a = static_cast<short>(map.VisibleRect.X + map.VisibleRect.Y + 1);                     // +0xFC, +0x100
	short const b = static_cast<short>(map.MapRect.Width - map.VisibleRect.X + map.VisibleRect.Y);    // +0xF4
	unknown_rect_149C.Width = 0;      // +0x14A4
	short const lessOne = static_cast<short>(map.VisibleRect.Width - 1);                               // +0x104
	short const oneLess = static_cast<short>(1 - map.VisibleRect.Width);
	unknown_1498 = -1;                // +0x1498
	unknown_1494 = static_cast<short>(a + lessOne) - static_cast<short>(b + oneLess); // +0x1494
	unknown_1490 = b - a;             // +0x1490
	map.CellIteratorReset(); // 0x578350, on the global map
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		CellStruct const where = cell->MapCoords; // +0x24
		if (!map.IsWithinUsableArea(where, true)) { // 0x578460
			continue;
		}
		if (unknown_1498 == -1) {
			unknown_1498 = where.Y + where.X;
		}
		int column = unknown_1490 - where.Y + where.X;
		int const row = where.Y - unknown_1498 + where.X;
		int width = 2;
		if (column == -1) {
			column = 0;
			width = 1;
		}
		else if (column == map.VisibleRect.Width * 2 - 1) { // +0x104
			width = 1;
		}
		// Quirk kept: moving the left (top) edge does not widen the
		// rectangle, so its right (bottom) edge comes in with it.
		if (column < unknown_rect_149C.X) {
			unknown_rect_149C.X = column;
		}
		else if (unknown_rect_149C.Width + unknown_rect_149C.X < width + column) {
			unknown_rect_149C.Width = width - unknown_rect_149C.X + column;
		}
		if (row < unknown_rect_149C.Y) {
			unknown_rect_149C.Y = row;
		}
		else if (unknown_rect_149C.Y + unknown_rect_149C.Height < row + 1) {
			unknown_rect_149C.Height = row - unknown_rect_149C.Y + 1;
		}
	}
}

// gamemd 0x655A90 RadarClass::FreePictures() (?)
void RadarClass::FreePictures()
{
	if (unknown_121C != nullptr) { // +0x121C
		delete unknown_121C;       // slot 0 with 1
		unknown_121C = nullptr;
	}
	if (unknown_1220 != nullptr) { // +0x1220
		delete unknown_1220;
		unknown_1220 = nullptr;
	}
	if (unknown_123C != nullptr) {       // +0x123C
		::operator delete(unknown_123C); // 0x7C8B3D
		unknown_123C = nullptr;
	}
	if (TrackTable * const table = unknown_1258) { // +0x1258
		// The buckets' vector deleting destructor (slot 0 with 3), then
		// the table's block (0x7C8B3D).
		delete[] table->Buckets;
		delete table;
		unknown_1258 = nullptr;
	}
	if (unknown_1274 != nullptr) {       // +0x1274
		::operator delete(unknown_1274);
		unknown_1274 = nullptr;
	}
}

// gamemd 0x654650 RadarClass::sub_654650()
void RadarClass::sub_654650()
{
	RectangleStruct & rect = unknown_rect_149C; // +0x149C
	if (rect.Width <= 0 || rect.Height <= 0) {
		return;
	}
	rect.Y = 0;
	rect.X = 0;
	if (unknown_1220 != nullptr) { // +0x1220
		delete unknown_1220;       // slot 0 with 1
		unknown_1220 = nullptr;
	}
	if (unknown_123C != nullptr) {       // +0x123C
		::operator delete(unknown_123C); // 0x7C8B3D
		unknown_123C = nullptr;
	}
	if (unknown_1274 != nullptr) {       // +0x1274
		::operator delete(unknown_1274);
		unknown_1274 = nullptr;
	}
	RectangleStruct made;
	sub_6547C0(&made, &rect, &rect, true); // 0x6547C0
	rect.Width = unknown_1220->GetWidth();   // slot 31
	rect.Height = unknown_1220->GetHeight(); // slot 32
	rect.X = unknown_11F0; // +0x11F0
	if (rect.Width < 0x8C) {
		rect.X = (0x8C - rect.Width) / 2 + unknown_11F0;
	}
	rect.Y = unknown_11F4; // +0x11F4
	if (rect.Height < 0x6C) {
		rect.Y = (0x6C - rect.Height) / 2 + unknown_11F4;
	}
	if (unknown_121C != nullptr) { // +0x121C
		delete unknown_121C;
		unknown_121C = nullptr;
	}
	// operator new(0x24) and the constructor, the height asked first.
	int const height = unknown_1220->GetHeight();
	int const width = unknown_1220->GetWidth();
	DSurface * const surface = GameNew<DSurface>(width, height, true, false); // 0x4BA5A0
	unknown_121C = surface;
	// The original fills through a null surface when the block could not
	// be had; nothing is filled then here.
	if (surface != nullptr) {
		surface->Fill(0); // slot 6
	}
	sub_6563B0(); // 0x6563B0
}

// pending 0x6547C0 RadarClass::sub_6547C0(RectangleStruct *, RectangleStruct *, RectangleStruct *, bool)
RectangleStruct * RadarClass::sub_6547C0(RectangleStruct * result, RectangleStruct * rect, RectangleStruct * area,
	bool fill)
{
	return Pending::Call<RectangleStruct *>(0x6547C0, this, result, rect, area, fill);
}

namespace {

// The foundation shapes' widths and heights in cells, the executable's
// tables at 0x8192B8 and 0x819310 (BuildingTypeClass reads the same ones),
// read from re/gamemd-spawn.exe.
int const FoundationCellsWide[22] = {1, 2, 1, 2, 2, 3, 3, 3, 4, 3, 1, 3, 4, 1, 1, 2, 2, 5, 4, 3, 6, 0};
int const FoundationCellsHigh[22] = {1, 1, 2, 2, 3, 2, 3, 5, 2, 3, 3, 1, 3, 4, 5, 6, 5, 3, 4, 4, 4, 0};

// A side of `cells` cells in radar pixels: cells times the radar's scale
// plus 0.5, at least 1.0 for one cell and 2.0 for more (a NaN stays),
// then _ftol. The float scale times a small integer plus 0.5 is exact
// in a double.
int Foundation_Side(int cells, float scale)
{
	double side;
	double floor;
	if (cells == 1) {
		side = static_cast<double>(scale) + 0.5; // 0x7E1738
		floor = 1.0;                            // 0x7E1718
	} else {
		side = static_cast<double>(cells) * static_cast<double>(scale) + 0.5;
		floor = 2.0;                            // 0x7E1708
	}
	if (side < floor) {
		side = floor;
	}
	return FPU::Ftol(side); // 0x7C5F00
}

} // namespace

// gamemd 0x6563B0 RadarClass::sub_6563B0()
// Each shape's pixels are the diamond a footprint of that many cells
// covers on the radar: rows y from 0 to wide + high - 2, in each row x
// from -y (or y - 2 * high + 2 once y reaches the height) to y (or
// 2 * wide - y - 2 once y reaches the width), appended as (x, y) by the
// inlined AddItem (a full vector that cannot grow drops the pixel).
void RadarClass::sub_6563B0()
{
	for (int shape = 0; shape < 22; ++shape) {
		DynamicVectorClass<Point2D> & pixels = FoundationTypePixels[shape]; // +0x1278
		pixels.Clear(); // slot 3
		int const wide = Foundation_Side(FoundationCellsWide[shape], RadarSizeFactor); // +0x1488
		int const high = Foundation_Side(FoundationCellsHigh[shape], RadarSizeFactor);
		int const rows = wide - 1 + high;
		for (int y = 0; y < rows; ++y) {
			int const first = y < high ? -y : y - high * 2 + 2;
			int const last = y < wide ? y : wide * 2 - y - 2;
			for (int x = first; x <= last; ++x) {
				pixels.AddItem(Point2D{x, y});
			}
		}
	}
}

// gamemd 0x655990 RadarClass::sub_655990()
void RadarClass::sub_655990()
{
	TrackTable * table = unknown_1258; // +0x1258
	if (table != nullptr) {
		// The buckets' vector deleting destructor (slot 0 with 3), then
		// the table's block (0x7C8B3D).
		delete[] table->Buckets;
		delete table;
	}
	table = new (std::nothrow) TrackTable;
	if (table != nullptr) {
		table->BucketHashFunction = &TrackHash; // 0x6558B0
		table->BucketCount = 0x100;
		table->BucketGrowthStep = 10;
		// new[] of 0x100 vectors (a count word before them, 0x1804
		// bytes), each made by 0x658DE0 with no capacity and no storage:
		// the default DynamicVectorClass (growing by 10).
		table->Buckets = new (std::nothrow) DynamicVectorClass<TrackedObject>[0x100];
		// Each bucket then grows by the table's step. Without the buckets
		// the original writes the step through a null pointer; nothing
		// is written here then.
		if (table->Buckets != nullptr) {
			for (int i = 0; i < table->BucketCount; ++i) { // the count read anew each time
				table->Buckets[i].CapacityIncrement = table->BucketGrowthStep; // +0x14
			}
		}
	}
	unknown_1258 = table;
	// On the global map (ECX = 0x87F7E8), with its own VisibleRect.
	Instance.SetVisibleRect(MapClass::Instance.VisibleRect); // 0x654490; 0x87F8E4
	sub_654650(); // 0x654650
	for (int i = 0; i < TechnoClass::Array.Count; ++i) { // 0xA8EC88, read anew each time
		TechnoClass::Array.Items[i]->IsRadarTracked = false; // 0xA8EC7C; +0x423
	}
}

// gamemd 0x652E50 RadarClass::ListButtons(bool) (?)
void RadarClass::ListButtons(bool on)
{
	(void)this;
	// Slots 12 and 13 (+0x30, +0x34) of the map object: GScreenClass's
	// AddButton (0x4F4410) and RemoveButton (0x4F4450).
	if (on) {
		DisplayClass::Instance.AddButton(&InitialValues::g_b04978);
		DisplayClass::Instance.AddButton(&InitialValues::g_b04910);
		return;
	}
	DisplayClass::Instance.RemoveButton(&InitialValues::g_b04978);
	DisplayClass::Instance.RemoveButton(&InitialValues::g_b04910);
}

// gamemd 0x652870 RTacticalClass::Instance initializer (?)
RTacticalClass RTacticalClass::Instance; // 0xB04A10

RTacticalClass::RTacticalClass()
	: GadgetClass(0, 0, 0, 0, 0x9F, true)
{
}

// gamemd 0x658780 RTacticalClass::~RTacticalClass()
RTacticalClass::~RTacticalClass() = default;

// pending 0x6539D0 RTacticalClass::Action(unsigned int, unsigned int *, KeyModifier)
bool RTacticalClass::Action(unsigned flags, unsigned * key, KeyModifier modifier)
{
	return Pending::Call<bool>(0x6539D0, this, flags, key, modifier);
}

#include "game/gameoptionsclass.h"
#include "session/sessionclass.h"
#include "ui/shapebuttonclass.h"
#include "ui/tooltipmanager.h"

Point2D RadarClass::DiplomacyButtonPlace{}; // 0xB04A00
Point2D RadarClass::OptionsButtonPlace{};   // 0xB048C8

namespace {

// A tip over `button`'s rectangle (GadgetID, the bounds, `text`, the last
// byte clear), its id's old tip removed first.
void RadarTip(unsigned id, GadgetClass const & button, char const * text)
{
	ToolTip tip;
	tip.GadgetID = id;
	tip.Bounds = RectangleStruct{button.X, button.Y, button.Width, button.Height}; // +0x0C..+0x18
	tip.Text = text;
	tip.Unknown_18 = false;
	ToolTipManager::GameInstance->Remove(id); // 0x887368; 0x724730
	ToolTipManager::GameInstance->Add(tip);   // 0x724580
}

} // namespace

// gamemd 0x654320 RadarClass::InitGUI()
void RadarClass::InitGUI()
{
	DisplayClass::Instance.InitGUI(); // 0x4AE6B0 on the map object
	int const shift = GameOptionsClass::Instance.SidebarMode ? DSurface::ViewBounds.Width : 0; // 0xA8EB7C; 0x886FA8
	ShapeButtonClass & diplomacy = InitialValues::g_b04978;
	ShapeButtonClass & options = InitialValues::g_b04910;
	diplomacy.DrawPosition.X = -shift; // 0xB049BC (+0x44)
	diplomacy.GadgetClass::SetPosition(DiplomacyButtonPlace.X + shift, DiplomacyButtonPlace.Y); // 0x4E1A20
	diplomacy.GadgetClass::MarkRedraw(); // 0x4E1960
	options.DrawPosition.X = -shift; // 0xB04954
	options.GadgetClass::SetPosition(OptionsButtonPlace.X + shift, OptionsButtonPlace.Y);
	options.GadgetClass::MarkRedraw();
	RTacticalClass::Instance.GadgetClass::SetPosition(unknown_11F0 + shift, unknown_11F4); // +0x11F0, +0x11F4
	RTacticalClass::Instance.GadgetClass::MarkRedraw();
	char const * const first = SessionClass::Instance.GameMode != 0 ? "Tip:DiplomacyButton" // 0xA8B238; 0x8393B4
		: "Tip:BriefingButton"; // 0x8393C8
	RadarTip(0xF2, diplomacy, first);
	RadarTip(0xF3, options, "Tip:OptionsButton"); // 0x8393A0
	unknown_bool_14DA = true; // +0x14DA
}
