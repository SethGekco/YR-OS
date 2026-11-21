// InfantryClass::MoveTo (slot 319, wave 20b, lower range), read in the
// disassembly of 0x51DBD0.
#include "infantry/infantryclass.h"

#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "map/mapclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/structures.h"

namespace {

// The zero position (this file's copy at 0xA8F200) is "no room".
bool IsZero(CoordStruct const & coords)
{
	return coords.X == InitialValues::g_a8f200 && coords.Y == InitialValues::g_a8f204
		&& coords.Z == InitialValues::g_a8f208;
}

// `radius` leptons from `around` (X and Y; Z kept), on the line of the
// direction from `from` to `toward` (Direction_Between, inlined with its
// SameXY call): the raw facing plus 0x7FFF as a short, less 0x3FFF, times
// -2 pi / 65536 (0x7E2810) is the angle; Y less its sine x radius and X
// plus its cosine x radius, each cut (0x7C5F00), the sine first.
CoordStruct Beside(CoordStruct const & from, CoordStruct const & toward, CoordStruct const & around, double radius)
{
	DirStruct facing;
	Direction_Between(&facing, from, toward);
	int const units = static_cast<short>(static_cast<unsigned short>(facing.Raw + 0x7FFF)) - 0x3FFF;
	double const angle = FPU::Chop_Multiply(static_cast<double>(units), -0x1.9222d989f5e57p-14); // 0x7E2810
	int const y = FPU::Ftol(
		FPU::Chop_Subtract(static_cast<double>(around.Y), FPU::Chop_Multiply(Math::sin(angle), radius))); // 0x4CACB0
	int const x = FPU::Ftol(
		FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), radius), static_cast<double>(around.X))); // 0x4CAD00
	return CoordStruct{x, y, around.Z};
}

// The sub-position of the cell under `at` (0x565730, asked once for the
// bridge-head bit and once for the search) nearest `near`; the bridge head
// bit (+0x140, 0x100) is the search's `alt`.
CoordStruct SubpositionNear(CoordStruct const & at, CoordStruct const & near, bool ignoreContents)
{
	bool const bridgeHead
		= (MapClass::Instance.GetTargetCell(Point2D{at.X, at.Y})->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0;
	CoordStruct found;
	MapClass::Instance.GetTargetCell(Point2D{at.X, at.Y})
		->FindInfantrySubposition(&found, near, ignoreContents, bridgeHead, false); // 0x481180
	return found;
}

} // namespace

// gamemd 0x51DBD0 InfantryClass::MoveTo(CoordStruct *)
bool InfantryClass::MoveTo(CoordStruct const * coords)
{
	// The executable's slot takes a pointer it writes the sub-position it
	// found back through; FootClass's declaration keeps it const (its own
	// body only reads), so the write goes through a cast. The callers pass
	// their own position.
	CoordStruct * const where = const_cast<CoordStruct *>(coords);
	CoordStruct const asked = *where;

	CoordStruct here;
	GetCoords(&here); // slot 18
	*where = SubpositionNear(asked, Beside(here, asked, asked, 124.0), false); // 0x7EB5C0
	if (IsZero(*where)) {
		// No room near that spot: when the cell itself may be entered (slot
		// 107: no facing, any level, no source, alt), the search again 128
		// leptons out (0x7E2808), taking any position. The direction this
		// time is toward the zero position the first search left behind.
		CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{asked.X, asked.Y});
		if (IsCellOccupied(cell, static_cast<FacingType>(-1), -1, nullptr, true) == 0) {
			GetCoords(&here);
			*where = SubpositionNear(asked, Beside(here, *where, asked, 128.0), true);
		}
	}
	if (IsZero(*where)) {
		return false;
	}
	if (!FootClass::MoveTo(where) || !IsAlive) { // 0x4D55F0; +0x90
		return false;
	}
	CoordStruct const location = Location; // +0x9C
	UnmarkAllOccupationBits(location); // slot 61
	MarkAllOccupationBits(*where);     // slot 60
	return true;
}
