#include "radar/radarclass.h"

#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "library/gamma3.h"
#include "map/mapclass.h"
#include "game/initialvalues.h"
#include "library/beta4.h"
#include "library/gamma1.h"
#include "library/delta6.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/systemtimer.h"
#include "tactical/tacticalclass.h"

#include <csignal>

// gamemd 0x652960 RadarClass::RadarClass()
RadarClass::RadarClass()
{
	// Every field the original stores 0 into (+0x11E8 .. +0x1204, the
	// rectangles, the pointers, the counters and flags) has that default
	// already; the vectors are built empty, growing by 10 (VectorClass
	// constructors 0x42FCB0 and 0x658D60, the 22 foundation vectors in a
	// loop). The words it does not store (+0x1208, +0x14B8, +0x14EC ..
	// +0x14F8) keep their defaults here (0).
	unknown_int_148C = 1;                            // +0x148C
	unknown_int_14D4 = -1;                           // +0x14D4
	unknown_timer_1500.StartTime = static_cast<int>(SystemTimer::GetTime()); // +0x1500; 0x6C8C40
	unknown_timer_1500.TimeLeft = 0;                 // +0x1508
	// The track table, built in line exactly as NewTrackTable (0x6558D0)
	// builds it: a null table when its block cannot be had.
	NewTrackTable();                                 // +0x1258
	unknown_points_125C.CapacityIncrement = 500;     // +0x1270
	// Then the sound handle (+0x14C0) is built: AudioController's own
	// constructor (0x405BE0), run here as the member's.
}

// gamemd 0x6587A0 RadarClass::~RadarClass() (deleting)
// gamemd 0x652C00 RadarClass::~RadarClass()
RadarClass::~RadarClass()
{
	// The deleting form (0x6587A0, slot 4 of the vtable 0x7F0344) is this
	// body in line followed by the free (0x7C8B3D) when bit 0 of its flag
	// is set: `delete` of a RadarClass here. The vtable (0x7F0344) is
	// stored first.
	//
	// Modelling: the executable runs the sound handle's destructor
	// (+0x14C0, AudioController::~AudioController 0x405C00) before
	// FreePictures; here it is the member's own destructor and runs after
	// this body. The two touch nothing of each other's (the sound event
	// and its channel against the surfaces and buffers), so the order is
	// not seen.
	FreePictures(); // 0x655A90
	// Then the members, as the executable destroys them (in line there):
	// FoundationTypePixels[21] .. [0] (+0x1470 down to +0x1278, 0x18
	// apart: the vtable 0x7EEB74, the block freed when the vector owns
	// it, Capacity and IsAllocated cleared), the queued pixels
	// (unknown_points_125C, the same) and the queued cells
	// (unknown_cells_1224, VectorClass<CellStruct>'s vtable 0x7E38D0, the
	// same); the base's destructor (MapClass::~MapClass, 0x5652C0) last.
}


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
	// The playable area is this object's own field (+0x104).
	RectangleStruct area;
	area.X = unknown_1490 - cell->Y + cell->X;
	area.Y = cell->Y - unknown_1498 + cell->X;
	area.Width = 2;
	if (area.X == -1) {
		area.X = 0;
		area.Width = 1;
	}
	else if (area.X == VisibleRect.Width * 2 - 1) { // +0x104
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
	// DisplayClass's body (0x4A9CA0), called by address (not through the
	// vtable) on `this`; the answer is normalized to a bool.
	return DisplayClass::RevealFogShroud(cell, house, increase) != false;
}

// gamemd 0x658770 RadarClass::GetToolTip(unsigned int)
WideChar const * RadarClass::GetToolTip(unsigned id)
{
	// DisplayClass's entry, called by address on `this`.
	return GetCellToolTip(id); // 0x4AE4F0
}

// gamemd 0x653810 RadarClass::MapCell(CellStruct *, HouseClass *)
bool RadarClass::MapCell(CellStruct * cell, HouseClass * house)
{
	return DisplayClass::MapCell(cell, house) != false; // 0x4A9890 on `this`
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
		// LIBRARY Delta6 RadarInvisibleToHouse= (Phobos 0.5).
		if (Library::Points ? Library::Delta6::Radar_Hidden(object, HouseClass::CurrentPlayer)
							: object->GetTechnoType()->RadarInvisible // slot 33; +0x22F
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
		// FIX RadarFlashZeroTime: the executable divides by a
		// FlashFrameTime of 0 (idiv, a crash; raised as SIGFPE by default,
		// since the C++ division would be undefined); this counts it as no
		// flash.
		int const step = RulesClass::Instance->FlashFrameTime; // +0x88
		if constexpr (!Fixes::Enabled) {
			if (flashing && left > 0 && step == 0) {
				std::raise(SIGFPE);
			}
		}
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
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 Foundation=Custom (Ares 0.1): laid out for its size.
		if (DynamicVectorClass<Point2D> * const pixels = Library::Gamma1::Custom_Radar_Pixels(type, RadarSizeFactor)) {
			return pixels;
		}
	}
	return &FoundationTypePixels[static_cast<int>(type->Shape)]; // +0x1278 (0xC5 * 0x18); type +0xEF0
}

#include "cell/cellclass.h"
#include "runtime/gamenew.h"
#include "runtime/pending.h"

#include <new>

// The key arrives in ECX: mov edx,[ecx+8]; eax = edx * 64 - edx, * 4 -
// edx; + [ecx+4].
// gamemd 0x6558B0 RadarClass::TrackHash(TrackedObject const &) (?)
unsigned RadarClass::TrackHash(TrackedObject const & key)
{
	unsigned const y = static_cast<unsigned>(key.Position.Y); // +0x08
	return static_cast<unsigned>(key.Position.X) + y * 251u;  // +0x04
}

// gamemd 0x654490 RadarClass::SetVisibleRect(RectangleStruct const &)
void RadarClass::SetVisibleRect(RectangleStruct const & rect)
{
	// The map layer's body and fields on `this`; only the iterator's reset
	// goes to 0x87F7E8 by its address.
	MapClass & map = *this;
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
	MapClass::Instance.CellIteratorReset(); // 0x578350, on the global map (0x87F7E8)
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

#include "cell/cellclass.h"
#include "object/objectclass.h"

namespace {

// The weight of one source row (or column) `index` of the span [first,
// last) that a picture pixel starting at `start` (a float) and `size`
// long covers: the whole size for a span of one, the part right of the
// start for the first, the part left of `end` for the last, 1.0f inside.
// `end` is what the original holds there: the double sum for rows, the
// float one for columns.
double Radar_Weight(int count, int index, int first, int last, double start, double size, double end)
{
	if (count <= 1) {
		return size;
	}
	if (index == first) {
		return FPU::Chop_Subtract(index + 1, start);
	}
	if (index == last - 1) {
		return FPU::Chop_Subtract(end, index);
	}
	return 1.0; // 0x7E2AC8 (1.0f)
}

} // namespace

// gamemd 0x6547C0 RadarClass::sub_6547C0(RectangleStruct *, RectangleStruct *, RectangleStruct *, bool)
// From the disassembly (the pseudocode drops the x87 part).
RectangleStruct * RadarClass::sub_6547C0(RectangleStruct * result, RectangleStruct * rect, RectangleStruct * area,
	bool fill)
{
	if (fill && (area->Width <= 0 || area->Height <= 0)) {
		*area = *rect;
	}
	if (unknown_123C == nullptr) { // +0x123C
		// operator new (0x7C8E17) of three bytes a pixel, each pixel
		// cleared, then the whole block cleared once more (rep stos). The
		// original clears through a null block when there was none; nothing
		// is cleared then here.
		std::size_t const bytes = static_cast<std::size_t>(rect->Width * rect->Height * 3);
		unsigned char * const pixels = static_cast<unsigned char *>(::operator new(bytes, std::nothrow));
		unknown_123C = pixels;
		if (pixels != nullptr) {
			std::memset(pixels, 0, bytes);
		}
		unknown_1240 = rect->Width;  // +0x1240
		unknown_1244 = rect->Height; // +0x1244
	}
	if (fill) {
		sub_654EA0(rect, area); // 0x654EA0
	}

	int width;  // the picture's
	int height;
	float factor = RadarSizeFactor; // +0x1488
	if (unknown_1220 == nullptr) { // +0x1220
		// The scale that fits the rectangle into 140 x 108 pixels (the
		// floats at 0x7F0420 and 0x7F041C): by its width, or by its height
		// when the width's scale makes it 108 high or more.
		factor = FPU::Chop_To_Float(FPU::Chop_Divide(140.0, rect->Width));
		double const scaled = FPU::Chop_Multiply(rect->Height, factor);
		if (scaled < 108.0) {
			width = 0x8C;
			height = FPU::Ftol(FPU::Chop_To_Float(scaled));
		} else {
			factor = FPU::Chop_To_Float(FPU::Chop_Divide(108.0, rect->Height));
			width = FPU::Ftol(FPU::Chop_Multiply(rect->Width, factor));
			height = 0x6C;
		}
		RadarSizeFactor = factor;
		// operator new(0x20) and BSurface's inline constructor (vtables
		// 0x7E2104, then 0x7E2070; two bytes a pixel, its own buffer).
		BSurface * const picture = GameNew<BSurface>(width, height);
		unknown_1220 = picture;
		// The original fills through a null surface when the block could
		// not be had; nothing more happens then here.
		if (picture == nullptr) {
			*result = RectangleStruct{0, 0, 0, 0};
			return result;
		}
		picture->Fill(0); // slot 6
	} else {
		width = unknown_1220->GetWidth();   // slot 31
		height = unknown_1220->GetHeight(); // slot 32
	}

	// The source pixels one picture pixel covers, across and down, and the
	// share each of them has.
	float const across = FPU::Chop_To_Float(FPU::Chop_Divide(rect->Width, width));
	double const downExact = FPU::Chop_Divide(rect->Height, height);
	float const down = FPU::Chop_To_Float(downExact);
	float const share = FPU::Chop_To_Float(FPU::Chop_Divide(1.0, FPU::Chop_Multiply(downExact, across))); // 0x7E1718
	auto * const bits = static_cast<unsigned char *>(unknown_1220->Lock(0, 0)); // slot 23

	// The part of the picture `area` covers.
	int const left = FPU::Ftol(FPU::Chop_Multiply(area->X, factor));
	int right = FPU::Ftol(FPU::Chop_Multiply(area->Width + area->X, factor)) + 1;
	if (right >= width) {
		right = width;
	}
	int const top = FPU::Ftol(FPU::Chop_Multiply(area->Y, factor));
	int bottom = FPU::Ftol(FPU::Chop_Multiply(area->Height + area->Y, factor)) + 1;
	if (bottom >= height) {
		bottom = height;
	}
	float const startX = FPU::Chop_To_Float(FPU::Chop_Divide(left, factor));
	float startY = FPU::Chop_To_Float(FPU::Chop_Divide(top, factor));

	// Each picture pixel is the weighted mean of the source pixels under
	// it (the x87 keeps the three sums and the row's end in registers, at
	// double precision), each component plus 0.5, truncated, at most 255,
	// packed with the Drawing shifts into a 16-bit pixel. The source is
	// read only below the buffer's size (unknown_1240 * unknown_1244).
	for (int y = top; y < bottom; ++y) {
		int firstRow = FPU::Ftol(startY);
		if (unknown_1244 < firstRow) {
			firstRow = unknown_1244;
		}
		double const rowEnd = FPU::Chop_Add(startY, down);
		int lastRow = FPU::Ftol(rowEnd) + 1;
		if (unknown_1244 < lastRow) {
			lastRow = unknown_1244;
		}
		float startColumn = startX;
		for (int x = left; x < right; ++x) {
			double red = 0.0; // 0x7E1748
			double green = 0.0;
			double blue = 0.0;
			int firstColumn = FPU::Ftol(startColumn);
			if (unknown_1240 < firstColumn) {
				firstColumn = unknown_1240;
			}
			double const columnEndExact = FPU::Chop_Add(startColumn, across);
			float const columnEnd = FPU::Chop_To_Float(columnEndExact);
			int lastColumn = FPU::Ftol(columnEndExact) + 1;
			if (unknown_1240 < lastColumn) {
				lastColumn = unknown_1240;
			}
			int const total = unknown_1244 * unknown_1240;
			for (int row = firstRow; row < lastRow; ++row) {
				double const rowWeight = Radar_Weight(lastRow - firstRow, row, firstRow, lastRow, startY, down, rowEnd);
				for (int column = firstColumn; column < lastColumn; ++column) {
					double const weight = FPU::Chop_Multiply(
						FPU::Chop_Multiply(Radar_Weight(lastColumn - firstColumn, column, firstColumn, lastColumn,
							startColumn, across, columnEnd), rowWeight),
						share);
					// The index is the rectangle's width times the row plus
					// the column, tested against the buffer's size only.
					int const index = row * rect->Width + column;
					if (index < total && index >= 0 && unknown_123C != nullptr) {
						unsigned char const * const pixel = unknown_123C + index * 3;
						red = FPU::Chop_Add(red, FPU::Chop_Multiply(pixel[0], weight));
						green = FPU::Chop_Add(green, FPU::Chop_Multiply(pixel[1], weight));
						blue = FPU::Chop_Add(blue, FPU::Chop_Multiply(pixel[2], weight));
					}
				}
			}
			int r = FPU::Ftol(FPU::Chop_Add(red, 0.5)); // 0x7E1738
			if (r > 0xFF) {
				r = 0xFF;
			}
			int g = FPU::Ftol(FPU::Chop_Add(green, 0.5));
			if (g > 0xFF) {
				g = 0xFF;
			}
			int b = FPU::Ftol(FPU::Chop_Add(blue, 0.5));
			if (b > 0xFF) {
				b = 0xFF;
			}
			unsigned short const packed = static_cast<unsigned short>(
				((r >> (Drawing::RedShiftRight & 31)) << (Drawing::RedShiftLeft & 31))       // 0x8A0DD4, 0x8A0DD0
				| ((g >> (Drawing::GreenShiftRight & 31)) << (Drawing::GreenShiftLeft & 31)) // 0x8A0DE4, 0x8A0DE0
				| ((b >> (Drawing::BlueShiftRight & 31)) << (Drawing::BlueShiftLeft & 31))); // 0x8A0DDC, 0x8A0DD8
			// Rows step by the picture's width (two bytes a pixel), not by
			// its pitch. Without a lock (a surface whose buffer could not be
			// had) nothing is written here.
			if (bits != nullptr) {
				std::memcpy(bits + (static_cast<std::size_t>(y) * width + x) * 2, &packed, sizeof packed);
			}
			startColumn = columnEnd;
		}
		startY = FPU::Chop_To_Float(rowEnd);
	}
	unknown_1220->Unlock(); // slot 24

	// One bit per picture pixel ((pixels / 8, toward zero) + 1 bytes),
	// made once and cleared. The original clears through a null block;
	// nothing is cleared then here.
	int const pixels = height * width;
	std::size_t const bytes = static_cast<std::size_t>(((pixels + ((pixels >> 31) & 7)) >> 3) + 1);
	if (unknown_1274 == nullptr) { // +0x1274
		unknown_1274 = static_cast<unsigned char *>(::operator new(bytes, std::nothrow));
		if (unknown_1274 != nullptr) {
			std::memset(unknown_1274, 0, bytes);
		}
	}
	*result = RectangleStruct{left, top, right - left, bottom - top};
	return result;
}

// gamemd 0x654EA0 RadarClass::sub_654EA0(RectangleStruct const *, RectangleStruct const *) (?)
void RadarClass::sub_654EA0(RectangleStruct const * rect, RectangleStruct const * area)
{
	// The two colours are cleared once, before the walk; the cell fills
	// them in.
	ColorStruct leftColor{0, 0, 0};
	ColorStruct rightColor{0, 0, 0};
	// The iterator is reset on `this`; the walk and the map's rectangles
	// are 0x87F7E8's, by its address.
	MapClass & map = MapClass::Instance;
	CellIteratorReset(); // 0x578350 on `this`
	CellClass * cell = map.CellIteratorNext(); // 0x578290 on 0x87F7E8
	// The column of a cell is X - Y less this (2 * VisibleRect.X -
	// MapRect.Width + 1, read from the map, 0x87F8E4 and 0x87F8DC).
	int const shift = map.VisibleRect.X * 2 - map.MapRect.Width + 1; // +0xFC, +0xF4
	for (; cell != nullptr; cell = map.CellIteratorNext()) {
		int const x = cell->MapCoords.X; // +0x24
		int const y = cell->MapCoords.Y; // +0x26
		if (y + x < unknown_1498) { // +0x1498
			continue;
		}
		int const column = x - y - shift;
		RectangleStruct const cellRect{column, y - unknown_1498 + x, 2, 1};
		RectangleStruct clipped;
		Drawing::Intersect(&clipped, cellRect, *area, nullptr, nullptr); // 0x421B60
		if (clipped.Width <= 0 || clipped.Height <= 0) {
			continue;
		}
		int const index = rect->Width * clipped.Y + clipped.X;
		cell->GetRadarColors(&leftColor, &rightColor); // 0x47C060
		// Without the buffer, or for a pixel outside it (an area larger
		// than the rectangle the buffer was made for), the original writes
		// outside; nothing is written then here.
		unsigned char * const pixels = unknown_123C; // +0x123C
		int const size = unknown_1240 * unknown_1244;
		auto put = [&](int at, ColorStruct const & color) {
			if (pixels != nullptr && at >= 0 && at < size) {
				std::memcpy(pixels + at * 3, &color, 3);
			}
		};
		if (column == area->X - 1) {
			// The cell's left half is cut off: its right colour only.
			put(index, rightColor);
		} else if (column == area->Width - 1 + area->X) {
			put(index, leftColor);
		} else {
			put(index, leftColor);
			put(index + 1, rightColor);
		}
	}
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

// gamemd 0x6558D0 RadarClass::NewTrackTable() (?)
void RadarClass::NewTrackTable()
{
	// The table held before is overwritten without being freed (as in the
	// original).
	TrackTable * const table = new (std::nothrow) TrackTable; // 0x10 bytes
	if (table == nullptr) {
		unknown_1258 = nullptr; // +0x1258
		return;
	}
	table->BucketHashFunction = &TrackHash; // 0x6558B0
	table->BucketCount = 0x100;
	table->BucketGrowthStep = 10;
	// new[] of 0x100 vectors (0x1804 bytes with the count word), each
	// built in line with no capacity and no storage, growing by 10.
	table->Buckets = new (std::nothrow) DynamicVectorClass<TrackedObject>[0x100];
	// Each bucket then grows by 10 (the constant). Without the buckets the
	// original writes through a null pointer; nothing is written here then.
	if (table->Buckets != nullptr) {
		for (int i = 0; i < table->BucketCount; ++i) { // the count read anew each time
			table->Buckets[i].CapacityIncrement = 10; // +0x14
		}
	}
	unknown_1258 = table;
}

#include "game/fpscounter.h"

// gamemd 0x655B20 RadarClass::Init_For_Load() (?)
void RadarClass::Init_For_Load()
{
	unknown_121C = nullptr; // +0x121C
	unknown_1220 = nullptr; // +0x1220
	unknown_123C = nullptr; // +0x123C
	unknown_1258 = nullptr; // +0x1258
	unknown_1274 = nullptr; // +0x1274
	TrackTable * const table = new (std::nothrow) TrackTable; // 0x10 bytes
	if (table != nullptr) {
		table->BucketHashFunction = &TrackHash; // 0x6558B0
		table->BucketCount = 0x100;
		table->BucketGrowthStep = 10;
		// new[] of 0x100 vectors (0x1804 bytes with the count word), each
		// made by 0x658DE0 with no capacity and no storage.
		table->Buckets = new (std::nothrow) DynamicVectorClass<TrackedObject>[0x100];
		// Each bucket then grows by 10 (the constant, not the table's
		// step). Without the buckets the original writes through a null
		// pointer; nothing is written here then.
		if (table->Buckets != nullptr) {
			for (int i = 0; i < table->BucketCount; ++i) { // the count read anew each time
				table->Buckets[i].CapacityIncrement = 10; // +0x14
			}
		}
	}
	unknown_1258 = table;
	// On the global map (ECX = 0x87F7E8), with its own VisibleRect.
	Instance.SetVisibleRect(MapClass::Instance.VisibleRect); // 0x654490; 0x87F8E4
	sub_654650();                                            // 0x654650
	for (int i = 0; i < TechnoClass::Array.Count; ++i) {    // 0xA8EC88, read anew each time
		TechnoClass::Array.Items[i]->IsRadarTracked = false; // 0xA8EC7C; +0x423
	}
	if (unknown_14B0 == 3) { // +0x14B0
		unknown_14AC = 5;    // +0x14AC
		SetMode(unknown_14B4, false); // +0x14B4; 0x656CB0
		Detail::SetMinFrameRate(static_cast<unsigned>(RulesClass::Instance->DetailMinFrameRateNormal)); // 0x8871E0 +0x0; 0x55AF40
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
// gamemd 0x6528A0 RTacticalClass::Instance exit routine (?)
RTacticalClass RTacticalClass::Instance; // 0xB04A10

RTacticalClass::RTacticalClass()
	: GadgetClass(0, 0, 0, 0, 0x9F, true)
{
}

// gamemd 0x658780 RTacticalClass::~RTacticalClass()
RTacticalClass::~RTacticalClass() = default;

#include "game/gameoptionsclass.h"
#include "graphics/zbuffer.h"
#include "object/objectclass.h"
#include "planning/planningtokenclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"

// gamemd 0x656750 RadarClass::CellAtRadarPoint(Point2D const *, CellStruct *, TechnoClass **) (?)
// From the disassembly (the pseudocode drops the x87 part).
void RadarClass::CellAtRadarPoint(Point2D const * point, CellStruct * cell, TechnoClass ** object) const
{
	int const x = point->X - unknown_rect_149C.X; // +0x149C
	int const y = point->Y - unknown_rect_149C.Y; // +0x14A0
	*object = nullptr;
	// The table is read unchecked in the original; without one no object
	// is found here.
	if (unknown_1258 != nullptr && unknown_1258->Buckets != nullptr) {
		DynamicVectorClass<TrackedObject> const & bucket = unknown_1258->Buckets[(x - y * 5) & 0xFF]; // +0x1258
		// Searched from the last entry down; the first match is taken.
		for (int i = bucket.Count - 1; i >= 0; --i) {
			TrackedObject const & entry = bucket.Items[i];
			if (entry.Position.X == x && entry.Position.Y == y) {
				*object = entry.Object;
				break;
			}
		}
	}
	if (*object != nullptr) {
		// The object's place (slot 19 with no docker), each coordinate
		// divided by 256 toward zero.
		CoordStruct where;
		CoordStruct const * const at = (*object)->GetDestination(&where, nullptr);
		cell->X = static_cast<short>(at->X / 256);
		cell->Y = static_cast<short>(at->Y / 256);
		return;
	}
	// fild, fdiv by the float factor, fisub / fiadd, then (b + a) * 0.5f
	// + 0.5 and (b - a) * 0.5f + 0.5 through _ftol, the low words kept (as
	// RedrawPixel).
	double const factor = RadarSizeFactor; // +0x1488
	double const a = FPU::Chop_Subtract(FPU::Chop_Divide(x, factor), unknown_1490); // +0x1490
	double const b = FPU::Chop_Add(FPU::Chop_Divide(y, factor), unknown_1498);      // +0x1498
	cell->X = static_cast<short>(FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Add(b, a), 0.5), 0.5))); // 0x7E5168, 0x7E1738
	cell->Y = static_cast<short>(FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Subtract(b, a), 0.5), 0.5)));
}

namespace {

// Whether the radar click keeps `action`: the jump table at 0x653F04
// (bytes, by action - 1) keeps these and makes every other one 0 (with
// no object). Quirk kept: 0x25 and 0x44, which the cursor modes 1 and 9
// give, are not kept.
bool RTactical_KeepsAction(int action)
{
	switch (action) {
	case 0x01: case 0x02: case 0x03: case 0x05: case 0x06: case 0x09: case 0x10: case 0x14:
	case 0x1A: case 0x26: case 0x29: case 0x41: case 0x42: case 0x43: case 0x48:
		return true;
	default:
		return false;
	}
}

// The action of display mode `mode` (the word at +0x11B8): 0 for a mode
// without one.
int RTactical_ModeAction(int mode)
{
	switch (mode) {
	case 0: return 0x14;
	case 1: return 0x25;
	case 2: return 0x26;
	case 5: return 0x29;
	case 6: return 0x41;
	case 7: return 0x42;
	case 8: return 0x43;
	case 9: return 0x44;
	case 0xB: return 0x48;
	default: return 0;
	}
}

} // namespace

// gamemd 0x6539D0 RTacticalClass::Action(unsigned int, unsigned int *, KeyModifier)
bool RTacticalClass::Action(unsigned flags, unsigned * key, KeyModifier modifier)
{
	(void)modifier;
	RadarClass & radar = RadarClass::Instance; // the Map object 0x87F7E8
	if ((flags & 0x22) != 0) {
		return false;
	}
	// Quirk kept: the first test is covered by the second.
	if (radar.unknown_14B0 == 3 && radar.unknown_14AC == 1) { // 0x880C98, 0x880C94
		return false;
	}
	if (radar.unknown_14B0 != 1 || radar.unknown_14AC != 1) {
		return false;
	}
	Point2D point;
	if ((flags & 0x55) != 0) {
		// The position the input manager kept with the last mouse key.
		point.X = InputManagerClass::Instance->field_0; // 0x87F770; +0x00
		point.Y = InputManagerClass::Instance->field_4; // +0x04
	} else {
		point.X = WWMouseClass::Instance->GetX(); // 0x887640; slot 11
		point.Y = WWMouseClass::Instance->GetY(); // slot 12
	}
	if (GameOptionsClass::Instance.SidebarMode) { // 0xA8EB7C
		point.X -= DSurface::ViewBounds.Width; // 0x886FA8
	}
	RectangleStruct const & picture = radar.unknown_rect_149C; // 0x880C84
	if (point.X < picture.X || point.X >= picture.Width + picture.X || point.Y < picture.Y
		|| point.Y >= picture.Height + picture.Y) {
		DisplayClass::Instance.UpdateCursor(0, false); // 0x5BDC80
		return false;
	}
	CellStruct cell{0, 0};
	TechnoClass * tracked = nullptr;
	radar.CellAtRadarPoint(&point, &cell, &tracked); // 0x656750
	ObjectClass * object = tracked;

	do {
		if (cell.X == InitialValues::g_b048c0 && cell.Y == InitialValues::g_b048c2) { // 0xB048C0
			break;
		}
		CoordStruct centre{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
		centre.Z = MapClass::Instance.GetZPos(centre); // 0x578080
		bool const shrouded = MapClass::Instance.IsLocationShrouded(centre) && Game::hWnd != nullptr; // 0x586360; 0xB73550

		if ((flags & 0x50) == 0) {
			bool cursorOnly = false;
			int const mode = DisplayClass::Instance.CurrentSWTypeIndex; // 0x8809A0
			int action = RTactical_ModeAction(mode);
			if constexpr (Library::Points) {
				// LIBRARY Gamma3 Cursor.MiniFrame=-1 (0.3): the weapon is
				// aimed on the battlefield only (the radar's plain cursor;
				// a click moves the view).
				if (Library::Gamma3::Radar_Aim_Refused(mode)) {
					cursorOnly = true;
				}
			}
			if (action == 0) {
				if (ObjectClass::CurrentObjects.Count == 0) { // 0xA8ECC8
					cursorOnly = true;
				} else if (object != nullptr) {
					ObjectClass * const doer = ObjectClass::SelectedObjectFor(nullptr, object); // 0x5353D0
					action = doer->MouseOverObject(object, false); // slot 29
				} else {
					ObjectClass * const doer = ObjectClass::SelectedObjectFor(&cell, nullptr);
					action = doer->MouseOverCell(&cell, false, false); // slot 28
				}
			}
			if (!cursorOnly) {
				// LIBRARY Beta4 fix 25 (NPatch Extended): no C4 from here.
				if (!RTactical_KeepsAction(action) || (Library::Points && Library::Beta4::Radar_Drops(action))) {
					action = 0;
					object = nullptr;
				}
				if ((!Planning::IsActive() || Planning::SelectionMode() == -1) && action != 0) { // 0x637AA0; 0x639DA0
					if ((flags & 8) != 0) {
						DisplayClass::Instance.ConvertAction(cell, shrouded, object, action, true); // 0x4AAE90
					}
					if ((flags & 4) != 0 && !DisplayClass::BandJustEnded) { // 0xA8ED9D
						CoordStruct const where{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
						DisplayClass::Instance.LeftMouseButtonUp(where, cell, object, action, true); // 0x4AB9B0; the original passes 1
					}
					break;
				}
			}
			DisplayClass::Instance.SetCursor(0, true); // 0x5BDA80
		}

		if ((flags & 0x11) != 0 && (cell.X != 0 || cell.Y != 0)) {
			// The view goes to the cell, held so the view stays on the map:
			// its half width in cells (ViewBounds.Width / 60 + 2, halved)
			// from the map's diagonal edges, its height in cells from the
			// top and bottom. The cell is moved along the diagonals in
			// 16-bit steps.
			MapClass const & map = MapClass::Instance;
			int const across = (DSurface::ViewBounds.Width / 60 + 2) / 2; // 0x886FA8
			int const edge = map.MapRect.Width - across - 1;               // 0x87F8DC
			int const high = DSurface::ViewBounds.Height / 60;             // 0x886FAC
			int const top = high + 1 + map.MapRect.Width;
			int const bottom = map.MapRect.Height * 2 - high - 1 + map.MapRect.Width; // 0x87F8E0
			short x = cell.X;
			short y = cell.Y;
			if (y - x > edge) {
				short const step = static_cast<short>(y - x - edge);
				y = static_cast<short>(y - step);
				x = static_cast<short>(x + step);
			}
			if (x - y > edge - 1) {
				short const step = static_cast<short>(x - y - edge + 1);
				y = static_cast<short>(y + step);
				x = static_cast<short>(x - step);
			}
			if (x + y < top) {
				short const step = static_cast<short>(top - y - x);
				x = static_cast<short>(x + step);
				y = static_cast<short>(y + step);
			}
			if (x + y > bottom) {
				short const step = static_cast<short>(x + y - bottom);
				x = static_cast<short>(x - step);
				y = static_cast<short>(y - step);
			}
			cell = CellStruct{x, y};
			CoordStruct coords;
			CoordStruct position = *MapClass::Instance.GetCellAt(cell)->GetCellCoords(&coords); // 0x5657A0; 0x480A30
			TacticalClass::Instance->SetTacticalPosition(&position); // 0x887324; 0x6D6070
			MapClass::Instance.RedrawSidebar(1); // 0x4F42F0
			if (ZBuffer::Instance != nullptr) { // 0x887644
				ZBuffer::Instance->Unknown24 = 0x8000; // +0x24
			}
		}
	} while (false);

	GadgetClass::Action(0, key, KeyModifier::None); // 0x4E1530
	return true;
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

#include "graphics/sidebarpalette.h"

SHPStruct * RadarClass::DiplomacyButtonShape = nullptr; // 0xB048E0
SHPStruct * RadarClass::OptionsButtonShape = nullptr;   // 0xB048AC

// gamemd 0x653010 RadarClass::Init_IO()
void RadarClass::Init_IO()
{
	DisplayClass::Instance.Init_IO(); // 0x4A8930 on the map object
	if (Unsorted::ArmageddonMode) { // 0xA8ED6B
		return;
	}
	// The stores in the executable's order.
	ShapeButtonClass & diplomacy = InitialValues::g_b04978;
	diplomacy.ID = 0xF2;                             // 0xB0499C (+0x24)
	diplomacy.UseSidebarSurface = true;              // 0xB049C4 (+0x4C)
	diplomacy.Drawer = FileSystem::SIDEBAR_PAL;      // 0xB049C8 (+0x50); 0x87F6CC
	diplomacy.IsOn = false;                          // 0xB049A5 (+0x2D)
	diplomacy.ToggleType = 0;                        // 0xB049A8 (+0x30)
	diplomacy.Flags = 5;                             // 0xB04998 (+0x20)
	diplomacy.GadgetClass::SetPosition(DiplomacyButtonPlace.X, DiplomacyButtonPlace.Y); // 0x4E1A20
	diplomacy.ShapeButtonClass::SetShape(DiplomacyButtonShape, 0, 0);                   // 0x69DE00
	diplomacy.GadgetClass::MarkRedraw();                                                // 0x4E1960
	ShapeButtonClass & options = InitialValues::g_b04910;
	options.Drawer = FileSystem::SIDEBAR_PAL;        // 0xB04960
	options.ID = 0xF3;                               // 0xB04934
	options.UseSidebarSurface = true;                // 0xB0495C
	options.IsOn = false;                            // 0xB0493D
	options.ToggleType = 0;                          // 0xB04940
	options.Flags = 5;                               // 0xB04930
	options.GadgetClass::SetPosition(OptionsButtonPlace.X, OptionsButtonPlace.Y);
	options.ShapeButtonClass::SetShape(OptionsButtonShape, 0, 0);
	options.GadgetClass::MarkRedraw();
}

#include "drawing/shapedraw.h"
#include "graphics/shpstruct.h"
#include "radar/radareventclass.h"
#include "runtime/systemtimer.h"
#include "sidebar/sidebarclass.h"
#include "ui/ownerdraw.h"

namespace {

// The sidebar's width: read-only data at 0x7F5BF8.
constexpr int RadarDrawSidebarWidth = 168;

// `frame` of `shape` at `where` on the sidebar surface within its whole
// rectangle: no flags, brightness 1000 (CC_Draw_Shape 0x4AED70; in line in
// each place Draw uses it).
void DrawOnSidebar(ConvertClass * convert, SHPStruct * shape, int frame, Point2D const & where)
{
	Surface * const sidebar = DSurface::Sidebar; // 0x887300
	RectangleStruct bounds;
	sidebar->GetRect(&bounds); // slot 30 (+0x78)
	CC_Draw_Shape(sidebar, convert, shape, frame, &where, &bounds, 0, nullptr, 0, 0, 1000, 0, nullptr, 0, 0, 0);
}

} // namespace

// gamemd 0x653100 RadarClass::Draw(bool)
// From the disassembly: the pseudocode loses the surfaces, the button
// objects and the switch's table (0x653734).
void RadarClass::Draw(bool full)
{
	if (Unsorted::ArmageddonMode) { // 0xA8ED6B
		unknown_bool_14DA = false; // +0x14DA
		unknown_bool_14D9 = false; // +0x14D9
		return;
	}
	unknown_bool_14DA = unknown_bool_14DA || full;
	unknown_bool_14D9 = unknown_bool_14D9 || unknown_bool_14DA;
	if (unknown_bool_14D9) {
		// The top piece over the radar and the two buttons.
		DrawOnSidebar(FileSystem::SIDEBAR_PAL, OwnerDraw::SideTopPieceShape, 0, Point2D{unknown_11E4, unknown_11E8}); // 0x87F6CC, 0xB0F9E0; +0x11E4, +0x11E8
		InitialValues::g_b04978.ShapeButtonClass::Draw(true); // 0x69DEB0 on the diplomacy button
		InitialValues::g_b04910.ShapeButtonClass::Draw(true); // the options button
	}
	bool stepped = false;
	if (unknown_14AC != 1) { // +0x14AC
		// The animation steps once its timer (+0x1500) runs out on the
		// system clock (the arithmetic of 0x4F1B20 in line).
		if (unknown_14AC != 0 && unknown_timer_1500.GetSystemTimeLeft() == 0) {
			// The timer restarted for 4 ticks. The executable also copies
			// an uninitialized stack word into Clock (+0x1504), which
			// carries no data; it is left as it is here.
			unknown_timer_1500.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
			unknown_timer_1500.TimeLeft = 4;
			stepped = true;
			if (unknown_14AC == 2) {
				// Closing: back to frame 0 and off.
				if (--unknown_14FC <= 0) { // +0x14FC
					unknown_14AC = 0;
					unknown_14C0.EndLooping(); // 0x406060 on +0x14C0
					unknown_14FC = 0;
				}
			} else if (++unknown_14FC >= 0x20) {
				// Opening: on at frame 0x20.
				unknown_14C0.EndLooping();
				unknown_14AC = 1;
				unknown_bool_14DA = true;
				unknown_14FC = 0x20;
			}
		}
		// The executable reads the frame count through AnimationShape
		// unchecked (a fault while the art is not loaded); without the art
		// no frame is drawn here.
		SHPStruct const * const animation = static_cast<SHPStruct *>(AnimationShape); // 0xB04A38
		if (unknown_14AC != 1 && (unknown_bool_14D9 || stepped) && unknown_14FC >= 0 && animation != nullptr
			&& unknown_14FC < animation->Frames) { // +0x06
			DrawOnSidebar(OwnerDraw::GetRadarConvert(), static_cast<SHPStruct *>(AnimationShape), unknown_14FC, // 0x72F510
				Point2D{unknown_11E4, unknown_11EC}); // +0x11EC
			unknown_rect_120C = RectangleStruct{unknown_11E4, unknown_11EC, RadarDrawSidebarWidth, 0x6E}; // +0x120C
		}
	}
	RadarEventClass::UpdateAll(); // 0x65FDD0
	DrawPicture();                // 0x656EC0
	if (unknown_14AC == 1) {
		switch (unknown_14B0) { // +0x14B0
		case 1:
		case 4:
			break;
		case 2:
			// The kill board.
			if (!unknown_bool_14D9) {
				break;
			}
			unknown_bool_14D9 = false;
			if (unknown_bool_14DA) {
				DrawOnSidebar(OwnerDraw::GetRadarConvert(), static_cast<SHPStruct *>(AnimationShape), 0x20, Point2D{unknown_11E4, unknown_11EC});
				DrawKillBoard(); // 0x653FA0
				unknown_rect_120C = RectangleStruct{unknown_11E4, unknown_11EC, RadarDrawSidebarWidth, 0x6E};
			} else {
				DrawKillBoard();
				unknown_rect_120C = RectangleStruct{unknown_11F0, unknown_11F4, unknown_1200, unknown_1204}; // +0x11F0, +0x11F4, +0x1200, +0x1204
			}
			break;
		case 3:
			UpdateMovie(); // 0x6579E0
			break;
		default:
			if (!unknown_bool_14D9) {
				break;
			}
			unknown_bool_14D9 = false;
			DrawOnSidebar(OwnerDraw::GetRadarConvert(), static_cast<SHPStruct *>(AnimationShape), 0, Point2D{unknown_11E4, unknown_11EC});
			unknown_rect_120C = RectangleStruct{unknown_11E4, unknown_11EC, RadarDrawSidebarWidth, 0x6E};
			break;
		}
	}
	if (unknown_bool_14DA) {
		unknown_bool_14DA = false;
		InitialValues::SidebarClass_ToggleRepairButton.ShapeButtonClass::Draw(true); // 0xB0B3A0
		InitialValues::g_b07df8.ShapeButtonClass::Draw(true);                        // 0xB07DF8, the sell button
	}
	// A button drawn (IsDrawn, +0x54) widens the redrawn rectangle to take
	// it in (Drawing::Union's arithmetic in line, its +1 included).
	if (InitialValues::g_b04978.IsDrawn) { // 0xB049CC
		RectangleStruct const button{DiplomacyButtonPlace.X, DiplomacyButtonPlace.Y, DiplomacyButtonSize.X, DiplomacyButtonSize.Y}; // 0xB04A00, 0xB04A08
		Drawing::Union(&unknown_rect_120C, unknown_rect_120C, button);
		SidebarClass::ActiveStripChanged = true; // 0xB0B518
	}
	if (InitialValues::g_b04910.IsDrawn) { // 0xB04964
		RectangleStruct const button{OptionsButtonPlace.X, OptionsButtonPlace.Y, OptionsButtonSize.X, OptionsButtonSize.Y}; // 0xB048C8, 0xB048D0
		Drawing::Union(&unknown_rect_120C, unknown_rect_120C, button);
		SidebarClass::ActiveStripChanged = true;
	}
}

// gamemd 0x653750 RadarClass::DoNothing(int, int) (?)
void RadarClass::DoNothing(int first, int second)
{
	(void)first;
	(void)second;
}

#include "audio/audiostream.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "game/mainloop.h"
#include "movie/movie.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "super/chronoscreeneffect.h"

// gamemd 0x653850 RadarClass::Update(int const &, Point2D const &)
void RadarClass::Update(int const & key, Point2D const & mouse)
{
	DisplayClass::Update(key, mouse); // 0x4A9700 on `this`
	// The buttons' places shifted by the view's width with the sidebar on
	// the right.
	int const shift = GameOptionsClass::Instance.SidebarMode ? DSurface::ViewBounds.Width : 0; // 0xA8EB7C; 0x886FA8
	int const diplomacyX = DiplomacyButtonPlace.X + shift; // 0xB04A00
	if (mouse.X >= diplomacyX && mouse.X < DiplomacyButtonSize.X + diplomacyX // 0xB04A08
		&& mouse.Y >= DiplomacyButtonPlace.Y && mouse.Y < DiplomacyButtonPlace.Y + DiplomacyButtonSize.Y) { // 0xB04A04, 0xB04A0C
		DisplayClass::Instance.UpdateCursor(0, false); // 0x5BDC80 on 0x87F7E8
	}
	int const optionsX = OptionsButtonPlace.X + shift; // 0xB048C8
	if (mouse.X >= optionsX && mouse.X < OptionsButtonSize.X + optionsX // 0xB048D0
		&& mouse.Y >= OptionsButtonPlace.Y && mouse.Y < OptionsButtonPlace.Y + OptionsButtonSize.Y) { // 0xB048CC, 0xB048D4
		DisplayClass::Instance.UpdateCursor(0, false);
	}
	if (key == 0x80F2) {
		// The diplomacy button released.
		int const mode = SessionClass::Instance.GameMode; // 0xA8B238
		bool nine = mode == 0;
		if (!nine && (mode == 3 || mode == 4)) {
			MPGameModeClass * const game = SessionClass::Instance.MPGameMode; // 0xA8B23C
			// The mode is read again for the second call.
			nine = game != nullptr && game->vt_entry_08() && SessionClass::Instance.MPGameMode->vt_entry_04(); // slots 2, 1
		}
		Game::SpecialDialog = nine ? 9 : 8; // 0xA8EDA0
	} else if (key == 0x80F3) {
		// The options button released.
		Game::SpecialDialog = 1;
	}
	if (Game::InGameMovies.Count > 0 && unknown_14B0 != 3 && unknown_14B0 != 4) { // 0xB45B68; +0x14B0
		unknown_14B4 = unknown_14B0; // +0x14B4
		SetMode(4, false); // 0x656CB0
		unknown_14B8 = 0;  // +0x14B8
	}
	if (unknown_14B0 == 4) {
		UpdateTransmission(); // 0x6578F0
		return;
	}
	if (!ChronoScreenEffect::IsActive()) { // 0x53BAE0
		VoxClass::Enable(); // 0x753580
	}
}

#include "platform/com.h"
#include "runtime/vectorclass.h"

#include <initializer_list>

// The Point2D vectors' constructors the radar's loading code and the
// sidebar's constructor reach (each the template's (int, T *) body with its
// own vtable; objdump compared by hand: only registers, the vtable and a
// dead store into the argument slot differ). MERGE: with the other Point2D
// instantiations in src/core/basicstructures.cpp.
// gamemd 0x658D60 VectorClass<Point2D>::VectorClass(int, Point2D *)
template VectorClass<Point2D>::VectorClass(int, Point2D *);
// gamemd 0x6AC8D0 DynamicVectorClass<Point2D>::DynamicVectorClass(int, Point2D *) (as 0x477DB0)
template DynamicVectorClass<Point2D>::DynamicVectorClass(int, Point2D *);

namespace {

// A vector as its constructor leaves it (no storage, initialized, growth
// 10). The executable runs the constructor over the words the vector
// holds, so the storage it had is dropped, not freed.
template<class T>
void MakeEmpty(DynamicVectorClass<T> & vector)
{
	if constexpr (Fixes::Enabled) {
		// FIX RadarLoadVectorLeak: the executable runs the vectors'
		// constructors over the words they hold, so the storage they had
		// before the load is never freed (lost on each load); this frees
		// it first.
		if (vector.Items != nullptr && vector.IsAllocated) {
			::operator delete(vector.Items);
		}
	}
	vector.Items = nullptr;
	vector.Capacity = 0;
	vector.IsInitialized = true;
	vector.IsAllocated = false;
	vector.Count = 0;
	vector.CapacityIncrement = 10;
}

// An IStream answer that failed (a negative 32-bit HRESULT).
bool Failed(long result)
{
	return static_cast<int>(result) < 0;
}

} // namespace

// gamemd 0x6568A0 RadarClass::Load(IStream *)
long RadarClass::Load(IStream * stream)
{
	long result = DisplayClass::Load(stream); // 0x4AE6F0 on `this`
	if (Failed(result)) {
		return result;
	}
	int count = 0;
	result = stream->Read(&count, 4, nullptr); // slot +0x0C
	if (Failed(result)) {
		return result;
	}
	new (&unknown_14C0) AudioController(); // 0x405BE0 on +0x14C0: the loaded handle forgotten
	MakeEmpty(unknown_points_125C); // 0x658D60, vtable 0x7EEB54
	for (int i = 0; i < count; ++i) {
		Pixel pixel;
		result = stream->Read(&pixel, 8, nullptr);
		if (Failed(result)) {
			return result;
		}
		unknown_points_125C.AddItem(pixel); // in line; its answer not looked at
	}
	result = stream->Read(&count, 4, nullptr);
	if (Failed(result)) {
		return result;
	}
	MakeEmpty(unknown_cells_1224); // 0x42FCB0, vtable 0x7E3890
	for (int i = 0; i < count; ++i) {
		CellStruct cell;
		result = stream->Read(&cell, 4, nullptr);
		if (Failed(result)) {
			return result;
		}
		unknown_cells_1224.AddItem(cell);
	}
	for (DynamicVectorClass<Point2D> & pixels : FoundationTypePixels) { // +0x1278, 22 of 0x18 bytes
		MakeEmpty(pixels);
	}
	for (int * const word : {&unknown_14B0, &unknown_14AC, &unknown_14B4, &unknown_14B8}) { // +0x14B0, +0x14AC, +0x14B4, +0x14B8
		result = stream->Read(word, 4, nullptr);
		if (Failed(result)) {
			return result;
		}
	}
	new (&unknown_14C0) AudioController(); // 0x405BE0 again
	return 0;
}

// gamemd 0x656AC0 RadarClass::Save(IStream *)
long RadarClass::Save(IStream * stream)
{
	long result = DisplayClass::Save(stream); // 0x4AE720 on `this`
	if (Failed(result)) {
		return result;
	}
	int count = unknown_points_125C.Count; // +0x126C
	result = stream->Write(&count, 4, nullptr); // slot +0x10
	if (Failed(result)) {
		return result;
	}
	for (int i = 0; i < count; ++i) {
		result = stream->Write(&unknown_points_125C.Items[i], 8, nullptr); // +0x1260
		if (Failed(result)) {
			return result;
		}
	}
	count = unknown_cells_1224.Count; // +0x1234
	result = stream->Write(&count, 4, nullptr);
	if (Failed(result)) {
		return result;
	}
	for (int i = 0; i < count; ++i) {
		result = stream->Write(&unknown_cells_1224.Items[i], 4, nullptr); // +0x1228
		if (Failed(result)) {
			return result;
		}
	}
	for (int const * const word : {&unknown_14B0, &unknown_14AC, &unknown_14B4, &unknown_14B8}) {
		result = stream->Write(word, 4, nullptr);
		if (Failed(result)) {
			return result;
		}
	}
	return 0;
}

// gamemd 0x653F50 RadarClass::CreateEmptyMap(RectangleStruct const &, bool, char, bool)
void RadarClass::CreateEmptyMap(RectangleStruct const & rect, bool reuse, char level, bool unknown)
{
	MapClass::CreateEmptyMap(rect, reuse, level, unknown); // 0x565C10
}

// gamemd 0x6578F0 RadarClass::UpdateTransmission() (?)
void RadarClass::UpdateTransmission()
{
	switch (unknown_14B8) { // +0x14B8
	case 0:
		VoxClass::ClearQueues();                   // 0x752370
		VoxClass::PlayIndex(unknown_int_14D4, 0, 3); // 0x752480; +0x14D4
		VoxClass::Disable();                       // 0x753570
		unknown_14B8 = 1;
		return;
	case 1:
		if (!VoxClass::IsIdle(unknown_int_14D4)) { // 0x7532A0
			return;
		}
		if (Game::InGameMovies.Count != 0) { // 0xB45B68
			AudioStream::FadeOutAll(); // 0x408390
		}
		unknown_14B8 = 2;
		return;
	case 2:
		if (Game::InGameMovies.Count != 0) {
			if (AudioStream::AllSettled() == 0) { // 0x408410
				return;
			}
			// The count is read again.
			if (Game::InGameMovies.Count != 0) {
				VoxClass::Enable();         // 0x753580
				Game::HoldAudioForMovie();  // 0x5BF580
			}
		}
		SetMode(3, false); // 0x656CB0
		unknown_14C0.EndLooping(); // 0x406060 on +0x14C0
		unknown_14C0.SetEvent(VocClass::PlayGlobal(RulesClass::Instance->MovieOn, 0x2000, 1.0f, nullptr), nullptr); // +0x6F8; 0x750920, 0x4060F0
		Detail::SetMinFrameRate(static_cast<unsigned>(RulesClass::Instance->DetailMinFrameRateMovie)); // +0x4; 0x55AF40, a tail jump
		return;
	default:
		return;
	}
}

#include "audio/vocclass.h"

// gamemd 0x656BE0 RadarClass::Activate(bool, bool) (?)
void RadarClass::Activate(bool on, bool sound)
{
	if (on) {
		if (unknown_14AC == 0 || unknown_14AC == 2) { // +0x14AC
			unknown_14AC = 3;
			unknown_14C0.EndLooping(); // +0x14C0; 0x406060
			if (sound) {
				VocClass::PlayGlobal(RulesClass::Instance->RadarOn, 0x2000, 1.0f, nullptr); // rules +0x6F0; 0x750920
			}
			// The "Radar: ACTIVATING" debug-log line (0x4068E0) is not kept.
		}
		return;
	}
	unknown_14C0.EndLooping(); // 0x406060
	unknown_14AC = 2;
	if (sound) {
		VocClass::PlayGlobal(RulesClass::Instance->RadarOff, 0x2000, 1.0f, nullptr); // rules +0x6F4; 0x750920
	}
	// The "Radar: DEACTIVING" debug-log line is not kept.
}

// gamemd 0x656CB0 RadarClass::SetMode(int, bool) (?)
void RadarClass::SetMode(int mode, bool sound)
{
	if (SessionClass::Instance.GameMode != 0 && HouseClass::CurrentPlayer->Defeated // 0xA8B238; 0xA83D4C +0x1F5
		&& SessionClass::Instance.MultiplayerObserver != 0) { // +0x300
		mode = 1;
	}
	int const shown = unknown_14B0; // +0x14B0
	if (shown == mode) {
		return;
	}
	if ((shown == 3 || (shown == 4 && mode != 3)) && unknown_14AC != 5) {
		unknown_14B4 = mode; // +0x14B4
		return;
	}
	bool const open = unknown_14AC == 1 || unknown_14AC == 5;
	switch (mode) {
	case 0:
		Activate(false, shown == 1);
		break;
	case 1:
		if (!open || !IsAvailableNow) { // +0x14D8
			Activate(IsAvailableNow, sound);
			unknown_14B0 = 1;
			return;
		}
		unknown_14B0 = mode;
		unknown_14AC = 4;
		unknown_14FC = 0x19; // +0x14FC
		return;
	case 4:
		break;
	default:
		if (!open) {
			Activate(true, false);
			unknown_14B0 = mode;
			return;
		}
		unknown_14B0 = mode;
		unknown_14AC = 4;
		unknown_14FC = 0x19;
		return;
	}
	unknown_14B0 = mode;
}

// gamemd 0x656DE0 RadarClass::IsAvailable() const (?)
bool RadarClass::IsAvailable() const
{
	return IsAvailableNow; // +0x14D8
}

// gamemd 0x656DF0 RadarClass::SetAvailable(bool) (?)
void RadarClass::SetAvailable(bool available)
{
	if (IsAvailableNow == available) {
		return;
	}
	IsAvailableNow = available;
	// The "Radar: TacticalMap availability is ..." debug-log line
	// (0x4068E0) is not kept.
	if (unknown_14B0 == 1) {
		Activate(available, true);
		return;
	}
	SetMode(1, true);
}

// gamemd 0x656E50 RadarClass::IsShowingMode2() const (?)
bool RadarClass::IsShowingMode2() const
{
	return unknown_14B0 == 2 && unknown_14AC == 1;
}

// gamemd 0x656E90 RadarClass::QueueRedraw(bool) (?)
void RadarClass::QueueRedraw(bool full)
{
	unknown_bool_14D9 = true;
	unknown_bool_14DA = unknown_bool_14DA || full;
}

// ---------------------------------------------------------------------------
// The vectors of TrackedObject (HashObject<RadarTrackingStruct,
// TechnoClass *> in the executable: vtables 0x7F042C and 0x7F044C).

namespace {

// The element constructor the vectors run over new storage: the first
// three words zeroed, the fourth not written.
void BuildTracked(RadarClass::TrackedObject * items, int count)
{
	for (int i = 0; i < count; ++i) {
		items[i].Object = nullptr;
		items[i].Position = Point2D{0, 0};
	}
}

// SetCapacity's new block: the caller's buffer or a new one (null when
// none was had), built.
RadarClass::TrackedObject * NewTrackedBlock(int capacity, RadarClass::TrackedObject * items)
{
	RadarClass::TrackedObject * block = items;
	if (block == nullptr) {
		block = static_cast<RadarClass::TrackedObject *>(
			::operator new(static_cast<std::size_t>(capacity) * sizeof(RadarClass::TrackedObject), std::nothrow));
	}
	if (block != nullptr) {
		BuildTracked(block, capacity);
	}
	return block;
}

} // namespace

// VectorClass's constructor as the DynamicVectorClass constructor 0x658DE0
// has it in line: the given buffer (built over) or a new block of
// `capacity`, built, that counts as owned even when it was not had.
template<>
VectorClass<RadarClass::TrackedObject>::VectorClass(int capacity, RadarClass::TrackedObject * items)
	: Items(nullptr)
	, Capacity(capacity)
	, IsInitialized(true)
	, IsAllocated(false)
{
	if (capacity == 0) {
		return;
	}
	if (items != nullptr) {
		BuildTracked(items, capacity);
		Items = items;
		return;
	}
	Items = static_cast<RadarClass::TrackedObject *>(
		::operator new(static_cast<std::size_t>(capacity) * sizeof(RadarClass::TrackedObject), std::nothrow));
	if (Items != nullptr) {
		BuildTracked(Items, capacity);
	}
	IsAllocated = true;
}

// gamemd 0x658DE0 DynamicVectorClass<TrackedObject>::DynamicVectorClass(int, TrackedObject *)
template DynamicVectorClass<RadarClass::TrackedObject>::DynamicVectorClass(int, RadarClass::TrackedObject *);

// gamemd 0x658970 VectorClass<TrackedObject>::SetCapacity(int, TrackedObject *)
template<>
bool VectorClass<RadarClass::TrackedObject>::SetCapacity(int capacity, RadarClass::TrackedObject * items)
{
	if (capacity == 0) {
		Clear(); // slot 3
		return true;
	}
	IsInitialized = false;
	RadarClass::TrackedObject * const block = NewTrackedBlock(capacity, items);
	IsInitialized = true;
	if (block == nullptr) {
		return false;
	}
	if (Items != nullptr) {
		int const kept = capacity < Capacity ? capacity : Capacity;
		for (int i = 0; i < kept; ++i) {
			block[i] = Items[i];
		}
		if (IsAllocated) {
			::operator delete(Items);
			Items = nullptr;
		}
	}
	Items = block;
	Capacity = capacity;
	IsAllocated = items == nullptr;
	return true;
}

// gamemd 0x658B10 DynamicVectorClass<TrackedObject>::SetCapacity(int, TrackedObject *)
template<>
bool DynamicVectorClass<RadarClass::TrackedObject>::SetCapacity(int capacity, RadarClass::TrackedObject * items)
{
	if (capacity == 0) {
		Clear(); // slot 3
	} else {
		this->IsInitialized = false;
		RadarClass::TrackedObject * const block = NewTrackedBlock(capacity, items);
		this->IsInitialized = true;
		if (block == nullptr) {
			return false;
		}
		if (this->Items != nullptr) {
			int const kept = capacity < this->Capacity ? capacity : this->Capacity;
			for (int i = 0; i < kept; ++i) {
				block[i] = this->Items[i];
			}
			if (this->IsAllocated) {
				::operator delete(this->Items);
				this->Items = nullptr;
			}
		}
		this->Items = block;
		this->Capacity = capacity;
		this->IsAllocated = items == nullptr;
	}
	if (this->Capacity < Count) {
		Count = this->Capacity;
	}
	return true;
}

// The template's bodies with the struct's copy and comparison (the first
// three words).
// gamemd 0x658890 DynamicVectorClass<TrackedObject>::Clear()
template void DynamicVectorClass<RadarClass::TrackedObject>::Clear();
// gamemd 0x658A70 VectorClass<TrackedObject>::Clear()
template void VectorClass<RadarClass::TrackedObject>::Clear();
// gamemd 0x6588C0 VectorClass<TrackedObject>::GetItemIndex(TrackedObject const *) const (the DynamicVectorClass vtable copy)
// gamemd 0x658AF0 VectorClass<TrackedObject>::GetItemIndex(TrackedObject const *) const
template int VectorClass<RadarClass::TrackedObject>::GetItemIndex(RadarClass::TrackedObject const *) const;
// gamemd 0x6588E0 VectorClass<TrackedObject>::GetItem(int) const
template RadarClass::TrackedObject VectorClass<RadarClass::TrackedObject>::GetItem(int) const;
// gamemd 0x658910 VectorClass<TrackedObject>::operator==(VectorClass<TrackedObject> const &) const
template bool VectorClass<RadarClass::TrackedObject>::operator==(VectorClass<RadarClass::TrackedObject> const &) const;
// gamemd 0x658AA0 VectorClass<TrackedObject>::FindItemIndex(TrackedObject const &) const
template int VectorClass<RadarClass::TrackedObject>::FindItemIndex(RadarClass::TrackedObject const &) const;
// gamemd 0x658C20 DynamicVectorClass<TrackedObject>::FindItemIndex(TrackedObject const &) const
template int DynamicVectorClass<RadarClass::TrackedObject>::FindItemIndex(RadarClass::TrackedObject const &) const;
// gamemd 0x658C60 DynamicVectorClass<TrackedObject>::~DynamicVectorClass() (deleting, also the array form)
// gamemd 0x658D10 VectorClass<TrackedObject>::~VectorClass() (deleting)
template VectorClass<RadarClass::TrackedObject>::~VectorClass();

// gamemd 0x652CD0 RadarClass::Set_Closed() (?)
void RadarClass::Set_Closed()
{
	unknown_14AC = 4;    // +0x14AC
	unknown_14FC = 0x19; // +0x14FC
}

// gamemd 0x653F90 RadarClass::Is_Cell_Usable(CellStruct const *) const (?)
bool RadarClass::Is_Cell_Usable(CellStruct const * cell) const
{
	MapClass const & map = *this;
	return map.IsWithinUsableArea(*cell, true); // 0x578460
}

// gamemd 0x655050 RadarClass::Get_Cell_Radar_Rect(RectangleStruct *, CellStruct const *) const (?)
RectangleStruct * RadarClass::Get_Cell_Radar_Rect(RectangleStruct * result, CellStruct const * cell) const
{
	int const x = cell->X; // sign-extended words
	int const y = cell->Y;
	int column = unknown_1490 - y + x; // +0x1490
	int const row = y - unknown_1498 + x; // +0x1498
	int width = 2;
	if (column == -1) {
		column = 0;
		width = 1;
	} else if (column == VisibleRect.Width * 2 - 1) { // +0x104
		width = 1;
	}
	*result = RectangleStruct{column, row, width, 1};
	return result;
}

// gamemd 0x655150 RadarClass::Pixel_To_Cell(CellStruct *, Point2D const *) const (?)
CellStruct * RadarClass::Pixel_To_Cell(CellStruct * result, Point2D const * pixel) const
{
	double const factor = static_cast<double>(RadarSizeFactor); // +0x1488
	// fild, fdiv by the float factor, fisub / fiadd.
	double const a = FPU::Chop_Subtract(FPU::Chop_Divide(static_cast<double>(pixel->X), factor),
		static_cast<double>(unknown_1490)); // +0x1490
	double const b = FPU::Chop_Add(FPU::Chop_Divide(static_cast<double>(pixel->Y), factor),
		static_cast<double>(unknown_1498)); // +0x1498
	// fmul 0.5f (0x7E5168), fadd 0.5 (0x7E1738), _ftol: the low words.
	short const x = static_cast<short>(FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Add(b, a), 0.5), 0.5)));
	short const y = static_cast<short>(FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Subtract(b, a), 0.5), 0.5)));
	*result = CellStruct{x, y};
	return result;
}

// gamemd 0x655890 RadarClass::PointHash(Point2D const &) (?)
unsigned RadarClass::PointHash(Point2D const & key)
{
	unsigned const y = static_cast<unsigned>(key.Y); // +0x04
	return static_cast<unsigned>(key.X) + y * 251u;  // +0x00
}

// gamemd 0x656CA0 RadarClass::Is_Open() const (?)
bool RadarClass::Is_Open() const
{
	return unknown_14AC == 1; // +0x14AC
}

// gamemd 0x656DC0 RadarClass::Is_Clickable() const (?)
bool RadarClass::Is_Clickable() const
{
	return unknown_14B0 == 1 && unknown_14AC == 1; // +0x14B0, +0x14AC
}

// gamemd 0x656E70 RadarClass::Is_Showing_Movie() const (?)
bool RadarClass::Is_Showing_Movie() const
{
	return unknown_14B0 == 3 && unknown_14AC == 1; // +0x14B0, +0x14AC
}
