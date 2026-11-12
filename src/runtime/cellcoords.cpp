#include "runtime/cellcoords.h"

#include "runtime/fpu.h"

// gamemd 0x642740 CoordStruct::CoordStruct(CellStruct const &, int) (?)
CoordStruct * CellToCoords(CoordStruct * result, CellStruct const & cell, int z)
{
	// The executable stores Y, then Z, then X.
	short const x = cell.X;
	result->Y = cell.Y * 0x100 + 0x80;
	result->Z = z;
	result->X = x * 0x100 + 0x80;
	return result;
}

namespace {

// One component: to * t + from * rest on the x87 (fild, fmul, fadd),
// truncated (_ftol).
int Lerp(int from, int to, float t, double rest)
{
	return FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(static_cast<double>(to), static_cast<double>(t)),
		FPU::Chop_Multiply(static_cast<double>(from), rest)));
}

} // namespace

// gamemd 0x75F540 LerpCoords(CoordStruct *, CoordStruct const *, CoordStruct const *, float) (?)
CoordStruct * LerpCoords(CoordStruct * result, CoordStruct const * from, CoordStruct const * to, float t)
{
	double const rest = FPU::Chop_Subtract(1.0, static_cast<double>(t)); // 0x7E1718, fsubr
	int const x = Lerp(from->X, to->X, t, rest);
	int const y = Lerp(from->Y, to->Y, t, rest);
	int const z = Lerp(from->Z, to->Z, t, rest);
	result->X = x;
	result->Y = y;
	result->Z = z;
	return result;
}
