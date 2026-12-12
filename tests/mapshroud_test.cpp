// VERIFIES 0x578080 (MapClass::GetZPos), VERIFIES 0x586360
// (MapClass::IsLocationShrouded), VERIFIES 0x568350
// (CoordinatesLegal(CoordStruct)), VERIFIES 0x56BC50 (GetThreatPosedIndex),
// VERIFIES 0x56D430 (GetLevelAndPassabilityIndexUnchecked), VERIFIES 0x56D3F0
// (GetLevelAndPassabilityIndex), VERIFIES 0x56DA10 (FindZoneConnection),
// VERIFIES 0x5654A0 (GetCellFromVisibleCoords), VERIFIES 0x5657E0
// (IsCellAllocated) and VERIFIES 0x578850 (ZoneIteratorReset). Expected
// values worked out by hand from the pseudocode.
#include "runtime/fixes.h"
#include "map/mapclass.h"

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
	map.MapRect = RectangleStruct{0, 0, 50, 20};
	map.VisibleRect = RectangleStruct{2, 4, 40, 10};

	// IsLocationShrouded: cells (5,7), (4,6) and (6,8) exist; (4,6) is mapped.
	CellClass c57;
	CellClass c46;
	CellClass c68;
	c57.MapCoords = CellStruct{5, 7};
	c46.MapCoords = CellStruct{4, 6};
	c68.MapCoords = CellStruct{6, 8};
	cells[Index(5, 7)] = &c57;
	cells[Index(4, 6)] = &c46;
	cells[Index(6, 8)] = &c68;
	c46.AltFlags = static_cast<unsigned>(AltCellFlag::Mapped);
	Check("LevelHeight copy is 104", MapClass::LevelHeight == 104);
	Check("on the ground: the cell under the position, unmapped", map.IsLocationShrouded(CoordStruct{5 * 256 + 3, 7 * 256 + 9, 0}));
	Check("on the ground over a mapped cell", !map.IsLocationShrouded(CoordStruct{4 * 256, 6 * 256, 50}));
	Check("two levels up: one cell back (mapped)", !map.IsLocationShrouded(CoordStruct{5 * 256, 7 * 256, 208}));
	Check("two levels up from (6,8): back to (5,7), unmapped", map.IsLocationShrouded(CoordStruct{6 * 256, 8 * 256, 208}));
	// One level up (odd): one cell back and the south-eastern neighbour too.
	Check("one level up from (5,7): (4,6) is mapped", !map.IsLocationShrouded(CoordStruct{5 * 256, 7 * 256, 104}));
	c46.AltFlags = 0;
	Check("one level up from (5,7): (4,6) unmapped, neighbour (5,7) unmapped", map.IsLocationShrouded(CoordStruct{5 * 256, 7 * 256, 104}));
	c57.AltFlags = static_cast<unsigned>(AltCellFlag::Mapped);
	Check("one level up from (5,7): the neighbour (5,7) is mapped", !map.IsLocationShrouded(CoordStruct{5 * 256, 7 * 256, 104}));
	Check("three levels up from (6,8): back two to (4,6), neighbour (5,7) mapped", !map.IsLocationShrouded(CoordStruct{6 * 256, 8 * 256, 312}));
	Check("off the map: shrouded", map.IsLocationShrouded(CoordStruct{100 * 256, 100 * 256, 0}));

	// CoordinatesLegal for leptons.
	Check("CoordinatesLegal: inside", map.CoordinatesLegal(CoordStruct{30 * 256, 30 * 256, 0}));
	Check("CoordinatesLegal: too close to the top corner", !map.CoordinatesLegal(CoordStruct{20 * 256, 20 * 256, 0}));
	Check("CoordinatesLegal: x - y too large", !map.CoordinatesLegal(CoordStruct{80 * 256, 20 * 256, 0}));
	Check("CoordinatesLegal: beyond the bottom", !map.CoordinatesLegal(CoordStruct{50 * 256, 41 * 256, 0}));
	Check("CoordinatesLegal: the bottom edge itself", map.CoordinatesLegal(CoordStruct{50 * 256, 40 * 256, 0}));

	// GetThreatPosedIndex.
	Check("threat index (9,5)", MapClass::GetThreatPosedIndex(CellStruct{9, 5}) == 263);
	Check("threat index (0,0)", MapClass::GetThreatPosedIndex(CellStruct{0, 0}) == 131);
	Check("threat index (-1,-1) divides toward zero", MapClass::GetThreatPosedIndex(CellStruct{-1, -1}) == 131);
	Check("threat index (-4,-4)", MapClass::GetThreatPosedIndex(CellStruct{-4, -4}) == 0);

	// Level/passability indices (stride 50 + 1 + 20 = 71).
	map.ValidMapCellCount = 100;
	Check("unchecked index", map.GetLevelAndPassabilityIndexUnchecked(CellStruct{3, 2}) == 145);
	Check("unchecked index negative", map.GetLevelAndPassabilityIndexUnchecked(CellStruct{-3, 0}) == -3);
	Check("checked index in range", map.GetLevelAndPassabilityIndex(CellStruct{3, 1}) == 74);
	Check("checked index clamps high", map.GetLevelAndPassabilityIndex(CellStruct{3, 2}) == 99);
	Check("checked index clamps low", map.GetLevelAndPassabilityIndex(CellStruct{-3, 0}) == 0);

	// FindZoneConnection.
	CellClass taken;
	map.ZoneConnections.AddItem(ZoneConnectionClass{CellStruct{10, 10}, CellStruct{10, 20}, false, &taken});  // 0: has a cell
	map.ZoneConnections.AddItem(ZoneConnectionClass{CellStruct{10, 10}, CellStruct{10, 20}, false, nullptr}); // 1: north-south at x 10
	map.ZoneConnections.AddItem(ZoneConnectionClass{CellStruct{30, 5}, CellStruct{40, 5}, false, nullptr});   // 2: east-west at y 5
	Check("a connection with a cell is skipped", map.FindZoneConnection(CellStruct{10, 15}, 0, 0) == 1);
	Check("north-south: within the span, across within tolerance", map.FindZoneConnection(CellStruct{12, 20}, 2, 0) == 1);
	Check("north-south: too far across", map.FindZoneConnection(CellStruct{13, 15}, 2, 0) == -1);
	Check("north-south: outside the span", map.FindZoneConnection(CellStruct{10, 21}, 5, 0) == -1);
	Check("east-west: found", map.FindZoneConnection(CellStruct{35, 7}, 2, 0) == 2);
	Check("east-west: too far", map.FindZoneConnection(CellStruct{35, 8}, 2, 0) == -1);
	Check("start skips earlier matches", map.FindZoneConnection(CellStruct{10, 15}, 0, 2) == -1);
	Check("start beyond the end", map.FindZoneConnection(CellStruct{10, 15}, 0, 7) == -1);
	map.ZoneConnections.Clear();

	// GetCellFromVisibleCoords.
	Point2D cell;
	Point2D const visible{3, 5};
	Check("GetCellFromVisibleCoords", map.GetCellFromVisibleCoords(&cell, &visible) == &cell && cell.X == 10 && cell.Y == 49);
	Point2D const origin{0, 0};
	map.GetCellFromVisibleCoords(&cell, &origin);
	Check("GetCellFromVisibleCoords at the origin", cell.X == 4 && cell.Y == 50);

	// IsCellAllocated.
	Check("IsCellAllocated", map.IsCellAllocated(CellStruct{5, 7}) && !map.IsCellAllocated(CellStruct{5, 8}));
	// Off the grid the executable reads outside Cells.Items; FIX
	// MapCellAllocatedBound answers false.
	if constexpr (Fixes::Enabled) {
		Check("IsCellAllocated: off the grid (fix)", !map.IsCellAllocated(CellStruct{0, -1}));
	}

	// ZoneIteratorReset.
	map.ZoneIteratorReset();
	Check("ZoneIteratorReset", map.ZoneIterator_X == 7 && map.ZoneIterator_Y == 52);

	// GetZPos: a flat cell two levels up, a flat cell at level 0, off the
	// map (InvalidCell, level 0 unless a test set it).
	c57.Level = 2;
	c57.SlopeIndex = 0;
	Check("GetZPos of a flat cell is its level in leptons", map.GetZPos(CoordStruct{5 * 256 + 17, 7 * 256 + 200, 999}) == 2 * 104);
	Check("GetZPos of a level-0 cell", map.GetZPos(CoordStruct{6 * 256, 8 * 256, 5}) == 0);
	MapClass::InvalidCell.Level = 0;
	MapClass::InvalidCell.SlopeIndex = 0;
	Check("GetZPos off the map asks InvalidCell", map.GetZPos(CoordStruct{200 * 256, 200 * 256, 0}) == 0
		&& MapClass::InvalidCell.MapCoords == CellStruct{200, 200});
	c57.Level = 0;

	map.Cells.Items = nullptr;
	map.Cells.Capacity = 0;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
