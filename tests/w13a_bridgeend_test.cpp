// VERIFIES 0x5833F0 (MapClass::BridgeEndToward (?))
//
// Wave 13a, foundation: the bridge end a unit heads for (the one callee of
// UnitClass 0x7447B0 that was not converted). Expected values by hand from
// the pseudocode and the disassembly, on the bridge of w11m_map_test: heads
// (6, 7) to (8, 7) along X, its ends the bridge tiles (5, 7) and (9, 7);
// the distances are whole cells.
#include "w10a_world.h"

#include "game/initialvalues.h"

#include <cstdio>

using namespace W10a;

namespace {

World * world = nullptr;

MapClass & Map() { return MapClass::Instance; }

bool At(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

// A bridge along X on rows 7 to `row`: heads (6, r) to (8, r) (flag 0x800),
// its ends the bridge tiles (5, r) and (9, r) on clear land. Along Y
// instead: heads (7, 6) to (7, 8), ends (7, 5) and (7, 9).
struct Bridge
{
	explicit Bridge(int row = 7, bool alongY = false)
	{
		SavedSet = IsometricTileTypeClass::BridgeSet;
		IsometricTileTypeClass::BridgeSet = 100;
		if (alongY) {
			for (int y = 6; y <= 8; ++y) {
				world->At(7, y).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
			}
			world->At(7, 5).IsoTileTypeIndex = 100;
			world->At(7, 9).IsoTileTypeIndex = 105;
			return;
		}
		for (int r = 7; r <= row; ++r) {
			for (int x = 6; x <= 8; ++x) {
				world->At(x, r).Flags = static_cast<unsigned>(CellFlag::BridgeHead) | 0x800u;
			}
			world->At(5, r).IsoTileTypeIndex = 100;
			world->At(9, r).IsoTileTypeIndex = 105;
		}
	}
	~Bridge()
	{
		IsometricTileTypeClass::BridgeSet = SavedSet;
		Map().ZoneConnections.Clear();
		world->Reset();
	}
	int SavedSet;
};

void TestNoConnection()
{
	world->Reset();
	Bridge bridge;
	CellStruct result{99, 99};
	CellStruct const start{7, 7};
	CellStruct const east{10, 7};
	CellStruct const west{4, 7};
	Check("toward: no connection, from the east, the east end",
		Map().BridgeEndToward(&result, &start, &east) == &result && At(result, 9, 7));
	Map().BridgeEndToward(&result, &start, &west);
	Check("toward: no connection, from the west, the west end", At(result, 5, 7));
	CellStruct const off{3, 3};
	Map().BridgeEndToward(&result, &off, &east);
	Check("toward: a cell off the bridge answers itself", At(result, 3, 3));
	// No end at all: the cell itself, not the "no cell" value.
	world->At(5, 7).IsoTileTypeIndex = 0xFFFF;
	world->At(9, 7).IsoTileTypeIndex = 0xFFFF;
	Map().BridgeEndToward(&result, &start, &east);
	Check("toward: no end, the cell itself", At(result, 7, 7));
}

void TestConnection()
{
	world->Reset();
	Bridge bridge(8);
	Map().ZoneConnections.AddItem(ZoneConnectionClass(CellStruct{5, 7}, CellStruct{9, 7}, false, nullptr));
	CellStruct result{99, 99};
	CellStruct const west{4, 7};
	CellStruct const start{7, 7};
	// Unflagged: walked east off the heads to a bridge end, To; wherever
	// it comes from.
	Check("toward: walked to a bridge end, the To cell", Map().BridgeEndToward(&result, &start, &west) == &result
		&& At(result, 9, 7));
	// One row down is within the connection's reach; the cell is not moved
	// into that row's lane.
	CellStruct const below{7, 8};
	Map().BridgeEndToward(&result, &below, &west);
	Check("toward: a row down, the connection's own To", At(result, 9, 7));
	// Two rows down is out of reach: no connection, and off the bridge.
	CellStruct const further{7, 9};
	Map().BridgeEndToward(&result, &further, &west);
	Check("toward: two rows down, no connection, the cell itself", At(result, 7, 9));
	// Rock land past the heads: From.
	world->At(9, 7).Land = LandType::Rock;
	Map().BridgeEndToward(&result, &start, &west);
	Check("toward: no end past the heads, the From cell", At(result, 5, 7));
	world->At(9, 7).Land = LandType::Clear;

	// Flagged: the nearer to `from` (From only when strictly nearer).
	Map().ZoneConnections.Items[0].unknown_bool_08 = true;
	Map().BridgeEndToward(&result, &start, &west);
	Check("toward: flagged, from the west, From", At(result, 5, 7));
	CellStruct const east{10, 7};
	Map().BridgeEndToward(&result, &start, &east);
	Check("toward: flagged, from the east, To", At(result, 9, 7));
	Map().BridgeEndToward(&result, &start, &start);
	Check("toward: flagged, as near both ways, To", At(result, 9, 7));
	// Measured from `from` alone: a cell beside the From end, far from the
	// bridge's middle.
	CellStruct const nearFrom{5, 12};
	Map().BridgeEndToward(&result, &start, &nearFrom);
	Check("toward: flagged, nearer From by the diagonal", At(result, 5, 7));
}

void TestAlongY()
{
	world->Reset();
	Bridge bridge(7, true);
	Map().ZoneConnections.AddItem(ZoneConnectionClass(CellStruct{7, 5}, CellStruct{7, 9}, false, nullptr));
	CellStruct result{99, 99};
	CellStruct const start{7, 6};
	CellStruct const north{7, 2};
	Map().BridgeEndToward(&result, &start, &north);
	Check("toward: along Y, walked south to a bridge end, To", At(result, 7, 9));
	world->At(7, 9).IsoTileTypeIndex = 0xFFFF;
	Map().BridgeEndToward(&result, &start, &north);
	Check("toward: along Y, no bridge tile past the heads, From", At(result, 7, 5));
}

} // namespace

int main()
{
	world = new World;
	TestNoConnection();
	TestConnection();
	TestAlongY();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
