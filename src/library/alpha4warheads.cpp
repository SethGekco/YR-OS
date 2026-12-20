#include "library/alpha4.h"

#include "empulse/empulseclass.h"
#include "library/beta4.h"
#include "library/library.h"
#include "map/cellspread.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "types/warheadtypeclass.h"

#include <cstdlib>
#include <new>

// Not game functions: library Alpha 4's warhead changes (alpha4.h).

namespace Library {
namespace Alpha4 {

namespace {

bool In_Series()
{
	return Alpha_Series() >= 4;
}

int const WidestRing = 100;

// The cells of gamemd's table and the rings past it, made when first
// asked: Total[r] cells for ring r (12 to 100).
CellStruct * Wide = nullptr;
int Total[WidestRing + 1] = {};

// The ring of a cell offset by the rule gamemd's table follows: the
// longer side and half the shorter, truncated.
int Ring_Of(int x, int y)
{
	int const a = std::abs(x);
	int const b = std::abs(y);
	int const longer = a > b ? a : b;
	int const shorter = a > b ? b : a;
	return (2 * longer + shorter) / 2;
}

bool In_Table(int x, int y)
{
	for (int index = 0; index < CellSpread::NumCells[11]; ++index) {
		if (Unsorted::CellSpreadTable[index].X == x && Unsorted::CellSpreadTable[index].Y == y) {
			return true;
		}
	}
	return false;
}

void Make_Wide()
{
	int count = CellSpread::NumCells[11];
	for (int y = -WidestRing; y <= WidestRing; ++y) {
		for (int x = -WidestRing; x <= WidestRing; ++x) {
			if (Ring_Of(x, y) <= WidestRing) {
				++count;
			}
		}
	}
	// (At most every cell of the square more than gamemd's own.)
	Wide = new (std::nothrow) CellStruct[static_cast<unsigned>(count)];
	if (Wide == nullptr) {
		return;
	}
	int made = 0;
	for (; made < CellSpread::NumCells[11]; ++made) {
		Wide[made] = Unsorted::CellSpreadTable[made];
	}
	for (int ring = 12; ring <= WidestRing; ++ring) {
		for (int y = -ring; y <= ring; ++y) {
			for (int x = -ring; x <= ring; ++x) {
				int const of = Ring_Of(x, y);
				// This ring's cells, and (in ring 12) those of the rings
				// before it gamemd's table lacks.
				bool const take = ring == 12 ? of <= 12 && !In_Table(x, y) : of == ring;
				if (take) {
					Wide[made].X = static_cast<short>(x);
					Wide[made].Y = static_cast<short>(y);
					++made;
				}
			}
		}
		Total[ring] = made;
	}
}

} // namespace

bool Spread_Cells(int ring, int * count, CellStruct const ** cells)
{
	if (ring <= 11 || !In_Series()) {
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

bool Pulse(WarheadTypeClass const * warhead, CoordStruct const & coords, int damage, TechnoClass * firer)
{
	// Beta 4 (NPatch Extended): its own EMP, in MapClass::DamageArea.
	if (warhead == nullptr || !warhead->EMEffect || !In_Series() || Beta4::Emp_Rewritten()) {
		return false;
	}
	// Leptons to cells toward zero, as gamemd's blasts take their cell.
	CellStruct const cell{static_cast<short>((coords.X + ((coords.X >> 31) & 0xFF)) >> 8),
		static_cast<short>((coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8)};
	int const spread = FPU::Ftol(static_cast<double>(warhead->CellSpread));
	// gamemd's constructor lists the pulse and pulses; LogicClass ends it.
	GameNew<EMPulseClass>(cell, spread, damage, firer);
	return true;
}

} // namespace Alpha4
} // namespace Library
