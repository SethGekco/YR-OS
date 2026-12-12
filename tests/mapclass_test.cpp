// VERIFIES 0x5657A0 (MapClass::GetCellAt), VERIFIES 0x565730
// (MapClass::GetTargetCell), VERIFIES 0x578350 (MapClass::CellIteratorReset),
// VERIFIES 0x578290 (MapClass::CellIteratorNext), VERIFIES 0x578460
// (MapClass::IsWithinUsableArea), VERIFIES 0x568300
// (MapClass::CoordinatesLegal), VERIFIES 0x42B1F0 (SurfaceDataCount) and
// VERIFIES 0x42B1C0 (ToSurfaceIndex). Expected values worked out by hand
// from the pseudocode; the iterator sequence by stepping its arithmetic.
// The functions that read MapClass::Instance are run on the instance.
// Also: VERIFIES 0x578540 (MapClass::IsWithinUsableArea(CellClass *, bool)),
// VERIFIES 0x5785F0 (MapClass::IsWithinUsableArea(CoordStruct const &)),
// VERIFIES 0x578390 (MapClass::InLocalRadar) and
// VERIFIES 0x5865E0 (MapClass::IsLocationFogged).
// Also VERIFIES 0x56BCD0 (MapClass::GetThreatPosed).
#include "map/mapclass.h"

#include "house/houseclass.h"

#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

int Index(int x, int y)
{
	return y * 512 + x;
}

} // namespace

int main()
{
	MapClass & map = MapClass::Instance;
	std::vector<CellClass *> cells(0x40000, nullptr);
	map.Cells.Items = cells.data();
	map.Cells.Capacity = static_cast<int>(cells.size());

	// GetCellAt / GetTargetCell
	CellClass c;
	c.MapCoords = CellStruct{7, 5};
	cells[Index(7, 5)] = &c;
	Check("GetCellAt finds the cell", map.GetCellAt(CellStruct{7, 5}) == &c);
	CellClass * invalid = map.GetCellAt(CellStruct{8, 5});
	Check("GetCellAt: missing cell gives InvalidCell", invalid == &MapClass::InvalidCell);
	Check("GetCellAt: InvalidCell takes the coordinates", invalid->MapCoords == CellStruct{8, 5});
	Check("GetCellAt: negative index", map.GetCellAt(CellStruct{0, -1}) == &MapClass::InvalidCell
		&& MapClass::InvalidCell.MapCoords == CellStruct{0, -1});

	Check("GetTargetCell: leptons to cell", map.GetTargetCell(Point2D{7 * 256 + 100, 5 * 256 + 3}) == &c);
	Check("GetTargetCell: exact cell corner", map.GetTargetCell(Point2D{7 * 256, 5 * 256}) == &c);
	Check("GetTargetCell: negative leptons round toward zero",
		map.GetTargetCell(Point2D{-1, -1}) == &MapClass::InvalidCell
		&& MapClass::InvalidCell.MapCoords == CellStruct{0, 0});
	Check("GetTargetCell: outside the array", map.GetTargetCell(Point2D{0, 600 * 256}) == &MapClass::InvalidCell
		&& MapClass::InvalidCell.MapCoords == CellStruct{0, 600});

	// CoordinatesLegal
	map.MapRect = RectangleStruct{0, 0, 10, 20};
	Check("legal inside", map.CoordinatesLegal(CellStruct{6, 5}));
	Check("legal: on the top edge is out", !map.CoordinatesLegal(CellStruct{5, 5}));
	Check("legal: too far east", !map.CoordinatesLegal(CellStruct{20, 0}));
	Check("legal: too far west", !map.CoordinatesLegal(CellStruct{0, 20}));
	Check("legal: bottom edge in", map.CoordinatesLegal(CellStruct{25, 25}));
	Check("legal: past the bottom", !map.CoordinatesLegal(CellStruct{30, 21}));

	// SurfaceDataCount / ToSurfaceIndex (on the instance's MapRect)
	Check("surface count", SurfaceDataCount() == (20 + 4) * 10 * 2);
	Check("surface index", ToSurfaceIndex(CellStruct{6, 5}) == (6 - 10 - 1 + 5) * 10 + ((6 - 5 - 1 + 10) >> 1));
	Check("surface index floors the half", ToSurfaceIndex(CellStruct{0, 12}) == (0 - 10 - 1 + 12) * 10 + (-3 >> 1));

	// IsWithinUsableArea
	map.MapRect = RectangleStruct{0, 0, 100, 0};
	map.VisibleRect = RectangleStruct{2, 3, 40, 50};
	Check("usable: inside", map.IsWithinUsableArea(CellStruct{40, 70}, false));
	Check("usable: east of the area", !map.IsWithinUsableArea(CellStruct{50, 60}, false));
	Check("usable: on the top edge", !map.IsWithinUsableArea(CellStruct{40, 66}, false));
	Check("usable: past the bottom", !map.IsWithinUsableArea(CellStruct{40, 170}, false));
	Check("usable: west of the area", !map.IsWithinUsableArea(CellStruct{10, 110}, false));
	Check("usable: just inside the top edge", map.IsWithinUsableArea(CellStruct{40, 67}, false));

	CellClass raised;
	raised.Level = 1;
	cells[Index(40, 67)] = &raised;
	Check("usable: a raised cell moves the top edge", !map.IsWithinUsableArea(CellStruct{40, 67}, true));
	raised.Level = 0;
	raised.SlopeIndex = 1;
	Check("usable: a slope near the top edge counts a level", !map.IsWithinUsableArea(CellStruct{40, 67}, true));
	raised.SlopeIndex = 0;
	Check("usable: flat cell at level 0", map.IsWithinUsableArea(CellStruct{40, 67}, true));
	Check("usable: missing cell uses InvalidCell", map.IsWithinUsableArea(CellStruct{41, 67}, true)
		&& MapClass::InvalidCell.MapCoords == CellStruct{41, 67});

	// The cell-object form reads the cell's own coordinates and level.
	CellClass object;
	object.MapCoords = CellStruct{40, 70};
	Check("usable cell: inside", map.IsWithinUsableArea(&object, false));
	object.MapCoords = CellStruct{50, 60};
	Check("usable cell: east of the area", !map.IsWithinUsableArea(&object, false));
	object.MapCoords = CellStruct{40, 67};
	Check("usable cell: on the edge", map.IsWithinUsableArea(&object, false) && map.IsWithinUsableArea(&object, true));
	object.Level = 1;
	Check("usable cell: raised", !map.IsWithinUsableArea(&object, true) && map.IsWithinUsableArea(&object, false));
	object.Level = 0;
	object.SlopeIndex = 1;
	Check("usable cell: slope near the edge", !map.IsWithinUsableArea(&object, true));
	object.SlopeIndex = 0;

	// The lepton form converts to a cell (rounding toward zero) and checks
	// the level through the map's cells.
	Check("usable coords: inside", map.IsWithinUsableArea(CoordStruct{40 * 256 + 10, 70 * 256 + 200, 0}));
	Check("usable coords: negative rounds to cell 0", !map.IsWithinUsableArea(CoordStruct{-1, -1, 0}));
	Check("usable coords: flat cell on the edge", map.IsWithinUsableArea(CoordStruct{40 * 256, 67 * 256, 0}));
	raised.Level = 1;
	Check("usable coords: raised cell", !map.IsWithinUsableArea(CoordStruct{40 * 256, 67 * 256, 0}));
	raised.Level = 0;

	// InLocalRadar: all four corners of a cell rectangle.
	RectangleStruct inside{40, 70, 3, 3};
	Check("radar: inside", map.InLocalRadar(&inside, false) && map.InLocalRadar(&inside, true));
	RectangleStruct touching{40, 66, 3, 3};
	Check("radar: a corner on the edge", !map.InLocalRadar(&touching, false));
	RectangleStruct wide{40, 70, 20, 3};
	Check("radar: a corner east of the area", !map.InLocalRadar(&wide, false));

	Check("fog is off", !map.IsLocationFogged(CoordStruct{40 * 256, 70 * 256, 0}));

	// Cell iterator: a map 3 cells wide, cells filled for a block.
	map.MapRect = RectangleStruct{0, 0, 3, 3};
	std::vector<CellClass> block(8 * 8);
	for (int y = 0; y < 8; ++y) {
		for (int x = 0; x < 8; ++x) {
			block[y * 8 + x].MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
			cells[Index(x, y)] = &block[y * 8 + x];
		}
	}
	map.CellIteratorReset();
	Check("reset: next x", map.CellIterator_NextX == 1);
	Check("reset: next y", map.CellIterator_NextY == 3);
	Check("reset: cells left", map.CellIterator_CurrentY == 2);
	Check("reset: pointer", map.CellIterator_NextCell == cells.data() + Index(1, 3));

	CellStruct const expected[] = {
		{1, 3}, {2, 2}, {3, 1}, // first diagonal
		{2, 3}, {3, 2},         // second
		{2, 4}, {3, 3}, {4, 2}, // third
		{3, 4}, {4, 3},         // fourth
	};
	bool sequence = true;
	for (CellStruct const & want : expected) {
		CellClass * got = map.CellIteratorNext();
		if (got == nullptr || !(got->MapCoords == want)) {
			std::printf("iterator gave (%d,%d) want (%d,%d)\n",
				got ? got->MapCoords.X : -1, got ? got->MapCoords.Y : -1, want.X, want.Y);
			sequence = false;
		}
	}
	Check("iterator sequence", sequence);

	// GetThreatPosed: the house's estimate for the cell's 4x4 block, read
	// at [y / 4 + 1][x / 4 + 1].
	static HouseClass house;
	house.ThreatPosedEstimates[3 + 1][2 + 1] = 77;
	house.ThreatPosedEstimates[0 + 1][0 + 1] = 9;
	Check("threat of a cell", map.GetThreatPosed(CellStruct{10, 13}, &house) == 77);
	Check("threat: the same block", map.GetThreatPosed(CellStruct{11, 15}, &house) == 77);
	Check("threat: a missing cell uses the asked coordinates", map.GetThreatPosed(CellStruct{300, 13}, &house) == 0
		&& MapClass::InvalidCell.MapCoords == CellStruct{300, 13});
	Check("threat: negative coordinates divide toward zero", map.GetThreatPosed(CellStruct{-3, -3}, &house) == 9);

	map.Cells.Items = nullptr;
	map.Cells.Capacity = 0;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
