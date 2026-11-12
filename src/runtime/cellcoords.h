#pragma once

#include "runtime/structures.h"

// (?) The coordinates of the middle of `cell` at height `z`: the
// executable's CoordStruct constructor from a cell and a height (0x642740),
// a free function here because the shared aggregate takes its helpers as
// free functions. Returns `result`. Named by behavior.
CoordStruct * CellToCoords(CoordStruct * result, CellStruct const & cell, int z);

// (?) The point `t` of the way from `from` to `to`: each component is
// to * t + from * (1 - t), truncated. Returns `result`. Named by
// behavior (a __fastcall helper with `result` in ecx and `from` in edx).
CoordStruct * LerpCoords(CoordStruct * result, CoordStruct const * from, CoordStruct const * to, float t);
