#include "library/gamma6.h"

#include "library/library.h"
#include "map/cellspread.h"

#include <new>

// Not game functions: library Gamma 6, Ares 0.6's CellSpread past 11
// (new/cellspread); gamma6.h.

namespace Library {
namespace Gamma6 {

namespace {

// The widest ring the table holds (a wider spread takes it).
int const WidestRing = 255;

// The cells by ring, made when first asked: gamemd's rings 0 to 10, then
// rings 11 to WidestRing by the rule, Total[r] cells through ring r.
CellStruct * Wide = nullptr;
int Total[WidestRing + 1] = {};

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

} // namespace Gamma6
} // namespace Library
