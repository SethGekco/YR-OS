#pragma once

#include "core/basicstructures.h"

// The tables the area functions (reveal, damage, scans) walk a
// neighbourhood with: the cells around a centre in growing rings, as cell
// offsets. Both cell tables are filled by static initializers of the
// executable, hand-written lists of constants; their quirks are part of
// the data and are kept (see the definitions).

namespace CellSpread {

// How many entries of Unsorted::CellSpreadTable lie within a spread of 0
// to 11 cells (YRpp CellSpread::NumCells; the twelve ints at 0x7ED3D0):
// 1, 9, 21, 37, 61, 89, 121, 161, 205, 253, 309, 369.
extern int const NumCells[12];

} // namespace CellSpread

namespace Unsorted {

// YRpp Unsorted::CellSpreadTable (0xABD490): the offsets, ring by ring.
extern CellStruct const CellSpreadTable[369];

// (?) For each of the first 309 offsets (spreads up to 10), the step from
// that cell back toward the centre: -1, 0 or 1 in each direction (the
// table at 0xABCF60). MapClass::RevealArea2 looks one step inward with it.
// Named by behavior.
extern CellStruct const CellSpreadInwardStep[309];

} // namespace Unsorted
