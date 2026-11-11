#include "runtime/cellcoords.h"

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
