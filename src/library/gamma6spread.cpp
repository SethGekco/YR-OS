#include "library/gamma6.h"

#include "library/library.h"
#include "map/cellspread.h"

#include <new>

// Not game functions: library Gamma 6, Ares 0.6's CellSpread past 11
// (new/cellspread) and Sight past 10 (new/sight); gamma6.h.

namespace Library {
namespace Gamma6 {

namespace {

// The widest ring the table holds (a wider spread takes it).
int const WidestRing = 255;

// The cells by ring, made when first asked: gamemd's rings 0 to 10, then
// rings 11 to WidestRing by the rule, Total[r] cells through ring r.
CellStruct * Wide = nullptr;
int Total[WidestRing + 1] = {};
// Sight past 10: each cell's step one cell toward the centre, beside Wide
// (gamemd's CellSpreadInwardStep for its first 309, then Inward_Of).
CellStruct * WideSteps = nullptr;

// The ring of a cell offset by the rule gamemd's table follows through
// ring 10: the longer side and half the shorter, truncated.
int Ring_Of(int x, int y)
{
	int const ax = x < 0 ? -x : x;
	int const ay = y < 0 ? -y : y;
	int const longer = ax > ay ? ax : ay;
	int const shorter = ax > ay ? ay : ax;
	return (2 * longer + shorter) / 2;
}

// One cell toward the centre from an offset, the rule gamemd's step table
// follows (all but its entry 101, (5, -2), which steps outward): along
// the longer axis when it is more than twice the shorter, else
// diagonally.
CellStruct Inward_Of(int x, int y)
{
	int const sx = x > 0 ? 1 : (x < 0 ? -1 : 0);
	int const sy = y > 0 ? 1 : (y < 0 ? -1 : 0);
	int const ax = x < 0 ? -x : x;
	int const ay = y < 0 ? -y : y;
	if (ay > 2 * ax) {
		return CellStruct{0, static_cast<short>(-sy)};
	}
	if (ax > 2 * ay) {
		return CellStruct{static_cast<short>(-sx), 0};
	}
	return CellStruct{static_cast<short>(-sx), static_cast<short>(-sy)};
}

void Make_Wide()
{
	int const kept = CellSpread::NumCells[10];
	int count = kept;
	for (int y = -WidestRing; y <= WidestRing; ++y) {
		for (int x = -WidestRing; x <= WidestRing; ++x) {
			int const ring = Ring_Of(x, y);
			if (ring > 10 && ring <= WidestRing) {
				++count;
			}
		}
	}
	Wide = new (std::nothrow) CellStruct[static_cast<unsigned>(count)];
	if (Wide == nullptr) {
		return;
	}
	for (int i = 0; i < kept; ++i) {
		Wide[i] = Unsorted::CellSpreadTable[i];
	}
	// Each ring's cells in rows from the top, each row from the left: the
	// rings counted first, then filled from their starts.
	static int Start[WidestRing + 1];
	int sizes[WidestRing + 1] = {};
	for (int y = -WidestRing; y <= WidestRing; ++y) {
		for (int x = -WidestRing; x <= WidestRing; ++x) {
			int const ring = Ring_Of(x, y);
			if (ring > 10 && ring <= WidestRing) {
				++sizes[ring];
			}
		}
	}
	int at = kept;
	for (int ring = 11; ring <= WidestRing; ++ring) {
		Start[ring] = at;
		at += sizes[ring];
		Total[ring] = at;
	}
	for (int y = -WidestRing; y <= WidestRing; ++y) {
		for (int x = -WidestRing; x <= WidestRing; ++x) {
			int const ring = Ring_Of(x, y);
			if (ring > 10 && ring <= WidestRing) {
				Wide[Start[ring]].X = static_cast<short>(x);
				Wide[Start[ring]].Y = static_cast<short>(y);
				++Start[ring];
			}
		}
	}
	for (int ring = 0; ring <= 10; ++ring) {
		Total[ring] = CellSpread::NumCells[ring];
	}
	WideSteps = new (std::nothrow) CellStruct[static_cast<unsigned>(count)];
	if (WideSteps == nullptr) {
		delete[] Wide;
		Wide = nullptr;
		return;
	}
	for (int i = 0; i < count; ++i) {
		WideSteps[i] = i < kept ? Unsorted::CellSpreadInwardStep[i] : Inward_Of(Wide[i].X, Wide[i].Y);
	}
}

bool Have_Wide()
{
	if (Wide == nullptr) {
		Make_Wide();
	}
	return Wide != nullptr;
}

// Whether a walk of `ring` takes the wide tables: in the series, past
// what gamemd's walk holds (`cap`).
bool Wide_Walk(int ring, int cap)
{
	return ring > cap && In_Series() && Have_Wide();
}

} // namespace

bool Spread_Cells(int ring, int * count, CellStruct const ** cells)
{
	if (ring <= 10 || !In_Series()) {
		return false;
	}
	if (ring > WidestRing) {
		ring = WidestRing;
	}
	if (Wide == nullptr) {
		Make_Wide();
		if (Wide == nullptr) {
			return false;
		}
	}
	*count = Total[ring];
	*cells = Wide;
	return true;
}

int Widest_Ring()
{
	return WidestRing;
}

int Reveal_Cap()
{
	return In_Series() && Have_Wide() ? WidestRing - 3 : 10;
}

int Picture_Cap()
{
	return In_Series() && Have_Wide() ? WidestRing : 11;
}

int Spread_Count(int ring, int cap)
{
	if (Wide_Walk(ring, cap)) {
		return Total[ring > WidestRing ? WidestRing : ring];
	}
	return CellSpread::NumCells[ring];
}

CellStruct const * Spread_Table(int ring, int cap)
{
	return Wide_Walk(ring, cap) ? Wide : Unsorted::CellSpreadTable;
}

CellStruct const * Spread_Steps(int ring, int cap)
{
	return Wide_Walk(ring, cap) ? WideSteps : Unsorted::CellSpreadInwardStep;
}

int Sight_Circle(int radius)
{
	return radius > 10 && In_Series() ? 0x7FFF : radius;
}

} // namespace Gamma6
} // namespace Library
