// VERIFIES 0x587410 (MapClass::IsLinkedBridgeDestroyed)
//
// Wave 14b, middle range. Expected values by hand from the pseudocode and
// the disassembly, on the wave 10a world (16 x 16 cells). The low bridges
// are overlays written straight into the cells (wood 0x4A .., concrete
// 0xCD ..); the high bridges are tiles of the two sets, here put at 20
// (WoodBridgeSet) and 40 (BridgeSet) with 80 tile types lent.
//
// Library Alpha 2 (RockPatch 1.05, TrainBridgeSet): the rail set, here at
// 60, is a third set of high bridge tiles.
#include "alpha2_rail.h"
#include "w10a_world.h"

#include <cstdio>

using namespace W10a;

namespace {

World * world = nullptr;

constexpr int TileCount = 80;
IsometricTileTypeClass Tiles[TileCount];
IsometricTileTypeClass * TileItems[TileCount];

MapClass & Map() { return MapClass::Instance; }

bool Broken(int x, int y)
{
	CellStruct const cell{static_cast<short>(x), static_cast<short>(y)};
	return Map().IsLinkedBridgeDestroyed(cell);
}

void Clean()
{
	world->Reset();
	Map().ZoneConnections.Clear();
}

void TestNothing()
{
	Clean();
	Check("nothing near: false", !Broken(6, 6));
	// A gap overlay two cells off counts; three off is outside the 5 x 5.
	world->At(9, 6).OverlayTypeIndex = 0x64;
	Check("a gap three cells off: false", !Broken(6, 6));
	world->At(8, 6).OverlayTypeIndex = 0x64;
	Check("a gap two cells off: true", Broken(6, 6));
}

void TestLowAlongX()
{
	Clean();
	for (int x = 4; x <= 8; ++x) {
		world->At(x, 7).OverlayTypeIndex = 0x4A; // wood, along X
	}
	Check("wood X: whole, false", !Broken(6, 7));
	// A gap past an empty cell is not reached.
	world->At(2, 7).OverlayTypeIndex = 0x64;
	Check("wood X: gap past an empty cell, false", !Broken(6, 7));
	// Joined by a section: the walk toward -X reaches it (outside the 5 x 5).
	world->At(3, 7).OverlayTypeIndex = 0x4B;
	Check("wood X: gap reached along X, true", Broken(6, 7));
	// The other way (+X): an end piece (0x5C) then the Y gap 0x65.
	world->At(2, 7).OverlayTypeIndex = 0x4A;
	world->At(9, 7).OverlayTypeIndex = 0x5C;
	world->At(10, 7).OverlayTypeIndex = 0x65;
	Check("wood X: gap reached toward +X, true", Broken(6, 7));
	// A gap beside the line (below the scan) is not on an X walk.
	world->At(10, 7).OverlayTypeIndex = -1;
	world->At(8, 10).OverlayTypeIndex = 0x64;
	Check("wood X: gap off the line, false", !Broken(6, 7));
}

void TestLowAlongY()
{
	Clean();
	// Concrete along Y: sections 0xD6 at (6, 5) .. (6, 8); asked at (6, 6)
	// the scan (rows 4 .. 8) finds (6, 8) last.
	for (int y = 5; y <= 8; ++y) {
		world->At(6, y).OverlayTypeIndex = 0xD6;
	}
	Check("concrete Y: whole, false", !Broken(6, 6));
	world->At(6, 9).OverlayTypeIndex = 0xE8; // below the scan
	Check("concrete Y: gap reached toward +Y, true", Broken(6, 6));
	world->At(6, 9).OverlayTypeIndex = -1;
	world->At(6, 3).OverlayTypeIndex = 0xE7;
	world->At(6, 4).OverlayTypeIndex = 0xD7;
	Check("concrete Y: gap reached toward -Y, true", Broken(6, 6));
	// The same cells as an X section (0xCD): the walk goes along X and
	// misses both.
	world->At(6, 3).OverlayTypeIndex = -1;
	world->At(6, 9).OverlayTypeIndex = 0xE8;
	world->At(6, 8).OverlayTypeIndex = 0xCD;
	Check("concrete X section: a gap along Y is missed, false", !Broken(6, 6));
	// 0xE2 (an X end) and 0xE7 (the X gap itself) walk along X too.
	world->At(6, 8).OverlayTypeIndex = 0xE2;
	Check("concrete X end: false", !Broken(6, 6));
	world->At(6, 8).OverlayTypeIndex = 0xE3; // a Y end
	Check("concrete Y end: the gap along Y, true", Broken(6, 6));
}

void TestLastWins()
{
	Clean();
	// A broken wood bridge at row 5, a whole concrete one at row 8: asked
	// at (6, 6) the scan meets row 8 last.
	world->At(6, 5).OverlayTypeIndex = 0x64;
	world->At(6, 8).OverlayTypeIndex = 0xCD;
	Check("last found decides: the whole one, false", !Broken(6, 6));
	world->At(6, 8).OverlayTypeIndex = -1;
	Check("only the broken one: true", Broken(6, 6));
	// A high tile later in the scan takes over (piece 6 has no direction).
	world->At(7, 7).IsoTileTypeIndex = 26;
	Tiles[26].CellsAcross = 3;
	Check("a later high tile without a direction: false", !Broken(6, 6));
}

void TestHigh()
{
	Clean();
	for (IsometricTileTypeClass & tile : Tiles) {
		tile.CellsAcross = 3;
	}
	// Tile 20 is piece 0 of the wood set: start (1, 2) from the tile's
	// first cell, direction 2 (+X). The cell (6, 6) is cell 4 of its tile:
	// the first is (6 - 4 % 3, 6 - 4 / 3) = (5, 5), the start (6, 7).
	world->At(6, 6).IsoTileTypeIndex = 20;
	world->At(6, 6).SubTileIndex = 4;
	Check("high: no connection, false", !Broken(6, 6));
	// A flagged connection covering (6, 7) along X, then nothing at (11, 7).
	Map().ZoneConnections.AddItem(ZoneConnectionClass(CellStruct{6, 7}, CellStruct{10, 7}, true, nullptr));
	Check("high: one flagged connection, false", !Broken(6, 6));
	Map().ZoneConnections.Items[0].unknown_bool_08 = false;
	Check("high: an unflagged connection, true", Broken(6, 6));
	Map().ZoneConnections.Items[0].unknown_bool_08 = true;
	// The next, found from (11, 7), shares the end (10, 7): followed to
	// (14, 7), then nothing from (15, 7).
	Map().ZoneConnections.AddItem(ZoneConnectionClass(CellStruct{10, 7}, CellStruct{14, 7}, true, nullptr));
	Check("high: two flagged connections, false", !Broken(6, 6));
	Map().ZoneConnections.Items[1].unknown_bool_08 = false;
	Check("high: the second unflagged, true", Broken(6, 6));
	// Quirk: the next connection's ends are compared with (10, 7), not the
	// cell searched (11, 7): one starting at (11, 7) is taken as broken.
	Map().ZoneConnections.Items[1] = ZoneConnectionClass(CellStruct{11, 7}, CellStruct{14, 7}, true, nullptr);
	Check("high: next connection not joined at the end, true", Broken(6, 6));
	// Reached at its To end: on to From (2, 7), searched (3, 7), the same
	// connection again, now at its From: on to To (6, 7), searched (7, 7):
	// none.
	Map().ZoneConnections.Clear();
	Map().ZoneConnections.AddItem(ZoneConnectionClass(CellStruct{2, 7}, CellStruct{6, 7}, true, nullptr));
	Check("high: back and forth over one connection, false", !Broken(6, 6));
	// A connection with a cell is passed over by FindZoneConnection.
	Map().ZoneConnections.Clear();
	Map().ZoneConnections.AddItem(ZoneConnectionClass(CellStruct{6, 7}, CellStruct{10, 7}, false, &world->At(1, 1)));
	Check("high: a connection with a cell is not found, false", !Broken(6, 6));

	// The concrete set: tile 42 is piece 2, start (0, 2), direction 6
	// (-X). Cell 0 of its tile: start (6, 8).
	Clean();
	world->At(6, 6).IsoTileTypeIndex = 42;
	world->At(6, 6).SubTileIndex = 0;
	Map().ZoneConnections.AddItem(ZoneConnectionClass(CellStruct{2, 8}, CellStruct{6, 8}, true, nullptr));
	Map().ZoneConnections.AddItem(ZoneConnectionClass(CellStruct{0, 8}, CellStruct{2, 8}, false, nullptr));
	// (6, 8) is To: on from From (2, 8), searched (1, 8): the second, whose
	// To is (2, 8), unflagged.
	Check("high concrete: through To, the next unflagged, true", Broken(6, 6));
	Map().ZoneConnections.Items[1].unknown_bool_08 = true;
	// Flagged: on to its From (0, 8), searched (-1, 8): none.
	Check("high concrete: both flagged, false", !Broken(6, 6));
	// Pieces 6 .. 15 have no direction.
	world->At(6, 6).IsoTileTypeIndex = 47;
	Map().ZoneConnections.Items[1].unknown_bool_08 = false;
	Check("high concrete: piece 7, false", !Broken(6, 6));
	// A tile of no cells across: false (the executable divides by zero).
	world->At(6, 6).IsoTileTypeIndex = 42;
	Tiles[42].CellsAcross = 0;
	Check("high: no cells across, false", !Broken(6, 6));
	Tiles[42].CellsAcross = 3;

	// Library Alpha 2: tile 62 is piece 2 of the rail set, as tile 42 of
	// the concrete set above; without the library it is no bridge tile and
	// the broken low bridge met before it decides. (The connections go
	// before the world is reset: Reset links the subzones across them.)
	Map().ZoneConnections.Clear();
	Clean();
	world->At(6, 5).OverlayTypeIndex = 0x64;
	world->At(6, 6).IsoTileTypeIndex = 62;
	world->At(6, 6).SubTileIndex = 0;
	Map().ZoneConnections.AddItem(ZoneConnectionClass(CellStruct{2, 8}, CellStruct{6, 8}, true, nullptr));
	Map().ZoneConnections.AddItem(ZoneConnectionClass(CellStruct{0, 8}, CellStruct{2, 8}, true, nullptr));
	Check("high rail: no library, the low bridge decides: true", Broken(6, 6));
	Alpha2Rail::Choose(60);
	Check("high rail alpha2: the rail tile later in the scan, both flagged: false", !Broken(6, 6));
	Map().ZoneConnections.Items[1].unknown_bool_08 = false;
	Check("high rail alpha2: the next unflagged: true", Broken(6, 6));
	world->At(6, 6).IsoTileTypeIndex = 67;
	Check("high rail alpha2: piece 7 has no direction: false", !Broken(6, 6));
	Library::Clear();
}

} // namespace

int main()
{
	world = new World;
	for (int i = 0; i < TileCount; ++i) {
		Tiles[i].ArrayIndex = i;
		TileItems[i] = &Tiles[i];
	}
	LentArray<IsometricTileTypeClass *> lentTiles(IsometricTileTypeClass::Array, TileItems, TileCount);
	int const savedWood = IsometricTileTypeClass::WoodBridgeSet;
	int const savedConcrete = IsometricTileTypeClass::BridgeSet;
	IsometricTileTypeClass::WoodBridgeSet = 20;
	IsometricTileTypeClass::BridgeSet = 40;

	TestNothing();
	TestLowAlongX();
	TestLowAlongY();
	TestLastWins();
	TestHigh();

	IsometricTileTypeClass::WoodBridgeSet = savedWood;
	IsometricTileTypeClass::BridgeSet = savedConcrete;
	Map().ZoneConnections.Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
