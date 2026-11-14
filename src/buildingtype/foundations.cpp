// The two foundation tables of the building types (wave 15b, lower range):
// per Foundation the cells a building covers and the cells around it, as
// the C runtime's start-up list builds them. BuildingTypeClass::Load
// (0x465010) and the INI reader (0x45FE50) point FoundationData and
// FoundationOutside into them.
#include "buildingtype/buildingtypeclass.h"

namespace {

// The end of a list, (0x7FFF, 0x7FFF).
CellStruct const End{0x7FFF, 0x7FFF};

} // namespace

// The static initializer the start-up list holds as the jump at 0x45B1B0:
// 22 lists of 30 cells (0x78 bytes each, rows of the footprint from the
// top, cells of a row from the left), each ended by (0x7FFF, 0x7FFF) and
// zero after the end (the stores of zero, then CellStruct's empty default
// constructor over the last five cells of the 6x4 list and the 29 after
// the 0x0 list's end, 0x4068F0 with 0x465D80, which leaves them zero). The
// 3x3 refinery has no (2, 1): its dock. Built from the stores of the
// pseudocode by a small Python model (/tmp/w15l/w15l_foundations.py).
// gamemd 0x45B1B0 BuildingTypeClass::FoundationCells initializer entry (?)
// gamemd 0x45B1C0 BuildingTypeClass::FoundationCells initializer (?)
CellStruct BuildingTypeClass::FoundationCells[22][30] = { // 0x89C900
	{{0, 0}, End}, // 1x1
	{{0, 0}, {1, 0}, End}, // 2x1
	{{0, 0}, {0, 1}, End}, // 1x2
	{{0, 0}, {1, 0}, {0, 1}, {1, 1}, End}, // 2x2
	{{0, 0}, {1, 0}, {0, 1}, {1, 1}, {0, 2}, {1, 2}, End}, // 2x3
	{{0, 0}, {1, 0}, {2, 0}, {0, 1}, {1, 1}, {2, 1}, End}, // 3x2
	// 3x3
	{{0, 0}, {1, 0}, {2, 0}, {0, 1}, {1, 1}, {2, 1}, {0, 2}, {1, 2},
		{2, 2}, End},
	// 3x5
	{{0, 0}, {1, 0}, {2, 0}, {0, 1}, {1, 1}, {2, 1}, {0, 2}, {1, 2},
		{2, 2}, {0, 3}, {1, 3}, {2, 3}, {0, 4}, {1, 4}, {2, 4}, End},
	// 4x2
	{{0, 0}, {1, 0}, {2, 0}, {3, 0}, {0, 1}, {1, 1}, {2, 1}, {3, 1},
		End},
	// 3x3Refinery
	{{0, 0}, {1, 0}, {2, 0}, {0, 1}, {1, 1}, {0, 2}, {1, 2}, {2, 2},
		End},
	{{0, 0}, {0, 1}, {0, 2}, End}, // 1x3
	{{0, 0}, {1, 0}, {2, 0}, End}, // 3x1
	// 4x3
	{{0, 0}, {1, 0}, {2, 0}, {3, 0}, {0, 1}, {1, 1}, {2, 1}, {3, 1},
		{0, 2}, {1, 2}, {2, 2}, {3, 2}, End},
	{{0, 0}, {0, 1}, {0, 2}, {0, 3}, End}, // 1x4
	{{0, 0}, {0, 1}, {0, 2}, {0, 3}, {0, 4}, End}, // 1x5
	// 2x6
	{{0, 0}, {1, 0}, {0, 1}, {1, 1}, {0, 2}, {1, 2}, {0, 3}, {1, 3},
		{0, 4}, {1, 4}, {0, 5}, {1, 5}, End},
	// 2x5
	{{0, 0}, {1, 0}, {0, 1}, {1, 1}, {0, 2}, {1, 2}, {0, 3}, {1, 3},
		{0, 4}, {1, 4}, End},
	// 5x3
	{{0, 0}, {1, 0}, {2, 0}, {3, 0}, {4, 0}, {0, 1}, {1, 1}, {2, 1},
		{3, 1}, {4, 1}, {0, 2}, {1, 2}, {2, 2}, {3, 2}, {4, 2}, End},
	// 4x4
	{{0, 0}, {1, 0}, {2, 0}, {3, 0}, {0, 1}, {1, 1}, {2, 1}, {3, 1},
		{0, 2}, {1, 2}, {2, 2}, {3, 2}, {0, 3}, {1, 3}, {2, 3}, {3, 3},
		End},
	// 3x4
	{{0, 0}, {1, 0}, {2, 0}, {0, 1}, {1, 1}, {2, 1}, {0, 2}, {1, 2},
		{2, 2}, {0, 3}, {1, 3}, {2, 3}, End},
	// 6x4
	{{0, 0}, {1, 0}, {2, 0}, {3, 0}, {4, 0}, {5, 0}, {0, 1}, {1, 1},
		{2, 1}, {3, 1}, {4, 1}, {5, 1}, {0, 2}, {1, 2}, {2, 2}, {3, 2},
		{4, 2}, {5, 2}, {0, 3}, {1, 3}, {2, 3}, {3, 3}, {4, 3}, {5, 3},
		End},
	{End}, // 0x0
};

// The static initializer the start-up list holds as the jump at 0x45C2F0:
// the cells around each footprint, 22 lists of 30 cells laid out as
// FoundationCells. Compared with the ring of cells around each footprint
// (kept quirks): the 3x3 refinery's list is the one cell (0, 0), inside
// the footprint; the 6x4 list is the one cell (2, -1); the 4x3 list is the
// 3x3 one (its right side at x = 3, inside the footprint, none at x = 4);
// the 2x6 and 2x5 lists have no side cells in the row y = 4, the 3x4 list
// none in the row y = 3; the 4x4 list holds (-1, 4) and (4, 4) twice. The
// other lists are their rings exactly. Built from the stores of the
// pseudocode by the same model.
// gamemd 0x45C2F0 BuildingTypeClass::FoundationOutsideCells initializer entry (?)
// gamemd 0x45C300 BuildingTypeClass::FoundationOutsideCells initializer (?)
CellStruct BuildingTypeClass::FoundationOutsideCells[22][30] = { // 0x89D368
	// 1x1
	{{0, 1}, {-1, 1}, {1, 1}, {-1, 0}, {1, 0}, {0, -1}, {-1, -1}, {1, -1},
		End},
	// 2x1
	{{0, 1}, {1, 1}, {-1, 1}, {2, 1}, {-1, 0}, {2, 0}, {0, -1}, {1, -1},
		{-1, -1}, {2, -1}, End},
	// 1x2
	{{0, 2}, {1, 2}, {-1, 2}, {-1, 1}, {1, 1}, {-1, 0}, {1, 0}, {0, -1},
		{-1, -1}, {1, -1}, End},
	// 2x2
	{{0, 2}, {1, 2}, {-1, 2}, {2, 2}, {-1, 1}, {2, 1}, {-1, 0}, {2, 0},
		{0, -1}, {1, -1}, {-1, -1}, {2, -1}, End},
	// 2x3
	{{0, 3}, {1, 3}, {-1, 3}, {2, 3}, {-1, 2}, {2, 2}, {-1, 1}, {2, 1},
		{-1, 0}, {2, 0}, {0, -1}, {1, -1}, {-1, -1}, {2, -1}, End},
	// 3x2
	{{0, 2}, {1, 2}, {2, 2}, {-1, 2}, {3, 2}, {-1, 1}, {3, 1}, {-1, 0},
		{3, 0}, {0, -1}, {1, -1}, {2, -1}, {-1, -1}, {3, -1}, End},
	// 3x3
	{{0, 3}, {1, 3}, {2, 3}, {-1, 3}, {3, 3}, {-1, 2}, {3, 2}, {-1, 1},
		{3, 1}, {-1, 0}, {3, 0}, {0, -1}, {1, -1}, {2, -1}, {-1, -1}, {3, -1},
		End},
	// 3x5
	{{-1, -1}, {0, -1}, {1, -1}, {2, -1}, {3, -1}, {-1, 0}, {3, 0}, {-1, 1},
		{3, 1}, {-1, 2}, {3, 2}, {-1, 3}, {3, 3}, {-1, 4}, {3, 4}, {-1, 5},
		{0, 5}, {1, 5}, {2, 5}, {3, 5}, End},
	// 4x2
	{{0, 2}, {1, 2}, {2, 2}, {3, 2}, {-1, 2}, {4, 2}, {-1, 1}, {4, 1},
		{-1, 0}, {4, 0}, {0, -1}, {1, -1}, {2, -1}, {3, -1}, {-1, -1}, {4, -1},
		End},
	{{0, 0}, End}, // 3x3Refinery
	// 1x3
	{{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {1, 1}, {-1, 2},
		{1, 2}, {-1, 3}, {0, 3}, {1, 3}, End},
	// 3x1
	{{-1, -1}, {0, -1}, {1, -1}, {2, -1}, {3, -1}, {-1, 0}, {3, 0}, {-1, 1},
		{0, 1}, {1, 1}, {2, 1}, {3, 1}, End},
	// 4x3
	{{0, 3}, {1, 3}, {2, 3}, {-1, 3}, {3, 3}, {-1, 2}, {3, 2}, {-1, 1},
		{3, 1}, {-1, 0}, {3, 0}, {0, -1}, {1, -1}, {2, -1}, {-1, -1}, {3, -1},
		End},
	// 1x4
	{{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {1, 1}, {-1, 2},
		{1, 2}, {-1, 3}, {1, 3}, {-1, 4}, {0, 4}, {1, 4}, End},
	// 1x5
	{{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {1, 1}, {-1, 2},
		{1, 2}, {-1, 3}, {1, 3}, {-1, 4}, {1, 4}, {-1, 5}, {0, 5}, {1, 5},
		End},
	// 2x6
	{{-1, -1}, {0, -1}, {1, -1}, {2, -1}, {-1, 0}, {2, 0}, {-1, 1}, {2, 1},
		{-1, 2}, {2, 2}, {-1, 3}, {2, 3}, {-1, 5}, {2, 5}, {-1, 6}, {0, 6},
		{1, 6}, {2, 6}, End},
	// 2x5
	{{-1, -1}, {0, -1}, {1, -1}, {2, -1}, {-1, 0}, {2, 0}, {-1, 1}, {2, 1},
		{-1, 2}, {2, 2}, {-1, 3}, {2, 3}, {-1, 5}, {0, 5}, {1, 5}, {2, 5},
		End},
	// 5x3
	{{-1, -1}, {0, -1}, {1, -1}, {2, -1}, {3, -1}, {4, -1}, {5, -1}, {-1, 0},
		{5, 0}, {-1, 1}, {5, 1}, {-1, 2}, {5, 2}, {-1, 3}, {0, 3}, {1, 3},
		{2, 3}, {3, 3}, {4, 3}, {5, 3}, End},
	// 4x4
	{{-1, -1}, {0, -1}, {1, -1}, {2, -1}, {3, -1}, {4, -1}, {-1, 4}, {0, 4},
		{1, 4}, {2, 4}, {3, 4}, {4, 4}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 3},
		{-1, 4}, {4, 0}, {4, 1}, {4, 2}, {4, 3}, {4, 4}, End},
	// 3x4
	{{0, 4}, {1, 4}, {2, 4}, {-1, 4}, {3, 4}, {-1, 2}, {3, 2}, {-1, 1},
		{3, 1}, {-1, 0}, {3, 0}, {0, -1}, {1, -1}, {2, -1}, {-1, -1}, {3, -1},
		End},
	{{2, -1}, End}, // 6x4
	{End}, // 0x0
};
