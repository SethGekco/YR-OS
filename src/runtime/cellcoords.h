#pragma once

#include "runtime/structures.h"

// (?) The coordinates of the middle of `cell` at height `z`: the
// executable's CoordStruct constructor from a cell and a height (0x642740),
// a free function here because the shared aggregate takes its helpers as
// free functions. Returns `result`. Named by behavior.
CoordStruct * CellToCoords(CoordStruct * result, CellStruct const & cell, int z);
