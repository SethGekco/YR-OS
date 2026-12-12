// Wave 26 (w26c09): the repair of every concrete high bridge on the map
// (MapClass::RepairAllBridges 0x56A080; map/maphighbridges.cpp). The world
// and the theater are wave 19g's (w19g_bridgerepair_test): a 16 x 16 map,
// wood set 20, concrete set 40; BridgeMiddle1 3, BridgeMiddle2 8; the
// heads 13 .. 20 (BottomRight 13, 14; TopLeft 15, 16; BottomLeft 17, 18;
// TopRight 19, 20). Expected values by hand from the disassembly: each
// scene writes out the cells the walk tests and what each gets; what the
// span does from there is the span's own (its tests in w19g), checked here
// by the heads it clears and the overlays it lays (as in w26c07, which
// tests RepairBridgeAround on the same scenes).
// VERIFIES 0x56A080
#include "w10a_world.h"

#include "game/globals.h"
#include "overlay/overlayclass.h"
#include "trigger/destroyedobjects.h"

#include <cstdio>
#include <initializer_list>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

constexpr int OverlayCount = 0xF0;
constexpr int TileCount = 60;
constexpr int WoodSet = 20;
constexpr int ConcreteSet = 40;
constexpr int M1 = 3;
constexpr int M2 = 8;
constexpr unsigned Flag2000 = 0x2000;
constexpr int AlongX = 0x18; // the concrete overlays
constexpr int AlongY = 0x19;

// A tile file of sixteen cells in a row, every cell with flag 4 (so that
// SetTileFlag2000 takes it).
struct WideTile
{
	IsoTileFile Header;
	IsoTileCellImage * Cells[16];
	IsoTileCellImage Images[16];

	WideTile()
	{
		Header.CellsAcross = 16;
		Header.CellsDown = 1;
		Header.CellWidth = 60;
		Header.CellHeight = 30;
		for (int i = 0; i < 16; ++i) {
			Images[i] = IsoTileCellImage{};
			Images[i].Flags = 4;
			Cells[i] = &Images[i];
		}
	}
	SHPStruct * AsImage() { return reinterpret_cast<SHPStruct *>(&Header); }
};

struct Things
{
	OverlayTypeClass Overlays[OverlayCount];
	OverlayTypeClass * OverlayItems[OverlayCount];
	IsometricTileTypeClass Tiles[TileCount];
	IsometricTileTypeClass * TileItems[TileCount];
	WideTile Wide;
};
Things * thingsPointer = nullptr;
#define things (*thingsPointer)

CellClass & At(int x, int y)
{
	return world.At(x, y);
}

int overlaysBefore = 0;

void DropOverlays()
{
	bool const active = Game::IsActive;
	Game::IsActive = false; // no Limbo from the destructor
	while (OverlayClass::Array.Count > overlaysBefore) {
		OverlayClass * const last = OverlayClass::Array.Items[OverlayClass::Array.Count - 1];
		int const listed = DestroyedObjects.FindItemIndex(static_cast<AbstractClass *>(last));
		if (listed != -1) {
			DestroyedObjects.RemoveItem(listed);
		}
		delete last; // leaves Array
	}
	Game::IsActive = active;
}

void Clear()
{
	DropOverlays();
	MapClass::Instance.ZoneConnections.Clear();
	world.Reset();
	World::Forget();
	MapClass::Instance.CellStructs1.Clear();
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			At(x, y).BridgeOwnerCell = nullptr;
		}
	}
	MapClass::Instance.MapCoordBounds = LTRBStruct{1, 1, 13, 13};
	overlaysBefore = OverlayClass::Array.Count;
}

struct Laid
{
	int X;
	int Y;
	int Type;
};

// The overlays made in this scene, as cells and type numbers, in order.
void CheckOverlays(char const * what, std::initializer_list<Laid> cells)
{
	int const made = OverlayClass::Array.Count - overlaysBefore;
	if (made != static_cast<int>(cells.size())) {
		std::printf("FAIL %s: %d overlay(s) made, expected %d\n", what, made, static_cast<int>(cells.size()));
		++failures;
		return;
	}
	int i = overlaysBefore;
	for (Laid const & cell : cells) {
		OverlayClass const * const overlay = OverlayClass::Array.Items[i++];
		int const x = overlay->Location.X / 256;
		int const y = overlay->Location.Y / 256;
		if (overlay->Type == nullptr || overlay->Type->ArrayIndex != cell.Type || x != cell.X || y != cell.Y) {
			std::printf("FAIL %s: overlay %d is %d at (%d, %d), expected %d at (%d, %d)\n", what, i - overlaysBefore - 1,
				overlay->Type != nullptr ? overlay->Type->ArrayIndex : -1, x, y, cell.Type, cell.X, cell.Y);
			++failures;
		}
	}
}

int Tile(int set, int offset)
{
	return set + offset - 1;
}

void Tile(int x, int y, int tile, int tileCell)
{
	At(x, y).IsoTileTypeIndex = tile;
	At(x, y).SubTileIndex = static_cast<char>(tileCell);
}

void Head(int x, int y, int tile, int tileCell)
{
	Tile(x, y, tile, tileCell);
	At(x, y).Flags |= Flag2000;
}

bool HasFlag2000(int x, int y)
{
	return (At(x, y).Flags & Flag2000) != 0;
}

// Runs the repair the way the game would: active, overlays placed without
// the occupancy test.
void RepairAll()
{
	Game::IsActive = true;
	Unsorted::ScenarioInit = 1;
	MapClass::Instance.RepairAllBridges();
	Unsorted::ScenarioInit = 0;
	Game::IsActive = false;
}

void TestAll()
{
	MapClass & map = MapClass::Instance;
	LTRBStruct const oldBounds = map.MapCoordBounds;

	// A TopLeft head on tile cell 8: its stretch east repaired to the
	// BottomRight head at (8, 6), which the span clears; unlike
	// RepairBridgeAround the TopLeft head keeps its flag 0x2000.
	Clear();
	Head(5, 6, Tile(ConcreteSet, 15), 8);
	Head(8, 6, Tile(ConcreteSet, 13), 4);
	RepairAll();
	Check("a TopLeft head: the flags", HasFlag2000(5, 6) && !HasFlag2000(8, 6));
	CheckOverlays("a TopLeft head", {{5, 6, AlongX}, {6, 6, AlongX}, {7, 6, AlongX}});

	// On another tile cell: passed over; nothing anywhere.
	Clear();
	Head(5, 6, Tile(ConcreteSet, 16), 7);
	Head(8, 6, Tile(ConcreteSet, 13), 4);
	RepairAll();
	Check("a TopLeft head on tile cell 7", HasFlag2000(5, 6) && HasFlag2000(8, 6));
	CheckOverlays("a TopLeft head on tile cell 7", {});

	// The wood set: not this function's.
	Clear();
	Head(5, 6, Tile(WoodSet, 15), 8);
	Head(8, 6, Tile(WoodSet, 13), 4);
	Tile(6, 9, Tile(WoodSet, M2 + 4), 7);
	RepairAll();
	Check("the wood set", HasFlag2000(5, 6) && HasFlag2000(8, 6) && At(6, 9).IsoTileTypeIndex == Tile(WoodSet, M2 + 4));
	CheckOverlays("the wood set", {});

	// A gap along X on tile cell 5: the whole piece again, the three cells
	// across from the cell to its west (5, 5), (5, 6), (5, 7) up by 4, the
	// gap's own level kept; its stretch to the BottomRight head at (8, 6).
	Clear();
	Tile(6, 6, Tile(ConcreteSet, M1 + 4), 5);
	At(6, 6).Level = 2;
	for (int y : {5, 6, 7}) {
		At(5, y).Level = 1;
	}
	Head(8, 6, Tile(ConcreteSet, 14), 4);
	RepairAll();
	Check("a gap along X", At(6, 6).IsoTileTypeIndex == Tile(ConcreteSet, M1) && At(6, 6).Level == 2
		&& At(5, 5).Level == 5 && At(5, 6).Level == 5 && At(5, 7).Level == 5 && At(7, 6).Level == 0
		&& !HasFlag2000(8, 6));
	CheckOverlays("a gap along X", {{6, 6, AlongX}, {7, 6, AlongX}});

	// A middle piece damaged on one side: its stretch only; its tile and
	// the levels kept.
	Clear();
	Tile(6, 6, Tile(ConcreteSet, M1 + 1), 5);
	Head(8, 6, Tile(ConcreteSet, 13), 4);
	RepairAll();
	Check("a damaged middle piece along X", At(6, 6).IsoTileTypeIndex == Tile(ConcreteSet, M1 + 1)
		&& At(5, 6).Level == 0 && !HasFlag2000(8, 6));
	CheckOverlays("a damaged middle piece along X", {{6, 6, AlongX}, {7, 6, AlongX}});

	// A TopRight head on tile cell 0xC: its stretch south to the
	// BottomLeft head at (6, 8); the TopRight head keeps its flag.
	Clear();
	Head(6, 5, Tile(ConcreteSet, 19), 0xC);
	Head(6, 8, Tile(ConcreteSet, 17), 2);
	RepairAll();
	Check("a TopRight head: the flags", HasFlag2000(6, 5) && !HasFlag2000(6, 8));
	CheckOverlays("a TopRight head", {{6, 5, AlongY}, {6, 6, AlongY}, {6, 7, AlongY}});

	// A gap along Y on tile cell 7: the whole piece, the three cells across
	// from the cell to its north (6, 5), (7, 5), (5, 5) up by 4; its
	// stretch south to the head at (6, 8).
	Clear();
	Tile(6, 6, Tile(ConcreteSet, M2 + 4), 7);
	Head(6, 8, Tile(ConcreteSet, 18), 2);
	RepairAll();
	Check("a gap along Y", At(6, 6).IsoTileTypeIndex == Tile(ConcreteSet, M2) && At(6, 5).Level == 4
		&& At(7, 5).Level == 4 && At(5, 5).Level == 4 && At(6, 6).Level == 0 && At(5, 6).Level == 0
		&& !HasFlag2000(6, 8));
	CheckOverlays("a gap along Y", {{6, 6, AlongY}, {6, 7, AlongY}});

	// A whole middle piece along Y on tile cell 7: its stretch.
	Clear();
	Tile(6, 6, Tile(ConcreteSet, M2), 7);
	Head(6, 8, Tile(ConcreteSet, 17), 2);
	RepairAll();
	Check("a middle piece along Y", At(6, 6).IsoTileTypeIndex == Tile(ConcreteSet, M2) && At(6, 5).Level == 0
		&& !HasFlag2000(6, 8));
	CheckOverlays("a middle piece along Y", {{6, 6, AlongY}, {6, 7, AlongY}});

	// The walk goes on after a repair: two bridges in one call, row 3
	// before row 4.
	Clear();
	Head(2, 3, Tile(ConcreteSet, 15), 8);
	Head(5, 3, Tile(ConcreteSet, 13), 4);
	Head(10, 4, Tile(ConcreteSet, 20), 0xC);
	Head(10, 7, Tile(ConcreteSet, 17), 2);
	RepairAll();
	Check("two bridges: the flags", HasFlag2000(2, 3) && !HasFlag2000(5, 3) && HasFlag2000(10, 4) && !HasFlag2000(10, 7));
	CheckOverlays("two bridges", {{2, 3, AlongX}, {3, 3, AlongX}, {4, 3, AlongX}, {10, 4, AlongY}, {10, 5, AlongY},
		{10, 6, AlongY}});

	// The bounds: Left 1, Top 1, Right 5, Bottom 5 give X and Y 1 .. 5,
	// the far edges (6) left out (RepairBridgeAround keeps them). Heads at
	// (1, 1) and (5, 2) are repaired; those at (6, 3), (2, 6) and (0, 4)
	// are not (their BottomRight heads keep their flags).
	Clear();
	map.MapCoordBounds = LTRBStruct{1, 1, 5, 5};
	Head(1, 1, Tile(ConcreteSet, 15), 8);
	Head(3, 1, Tile(ConcreteSet, 13), 4);
	Head(5, 2, Tile(ConcreteSet, 16), 8);
	Head(7, 2, Tile(ConcreteSet, 14), 4);
	Head(6, 3, Tile(ConcreteSet, 15), 8);
	Head(8, 3, Tile(ConcreteSet, 13), 4);
	Head(2, 6, Tile(ConcreteSet, 15), 8);
	Head(4, 6, Tile(ConcreteSet, 13), 4);
	Head(0, 4, Tile(ConcreteSet, 15), 8);
	Head(2, 4, Tile(ConcreteSet, 13), 4);
	RepairAll();
	Check("the bounds: inside", !HasFlag2000(3, 1) && !HasFlag2000(7, 2));
	Check("the bounds: the far edges and below Left", HasFlag2000(8, 3) && HasFlag2000(4, 6) && HasFlag2000(2, 4));
	CheckOverlays("the bounds", {{1, 1, AlongX}, {2, 1, AlongX}, {5, 2, AlongX}, {6, 2, AlongX}});

	// A cell missing from this map's cell array is passed over.
	Clear();
	Head(5, 6, Tile(ConcreteSet, 15), 8);
	Head(8, 6, Tile(ConcreteSet, 13), 4);
	CellClass * const kept = map.Cells.Items[6 * 0x200 + 5];
	map.Cells.Items[6 * 0x200 + 5] = nullptr;
	RepairAll();
	map.Cells.Items[6 * 0x200 + 5] = kept;
	Check("a cell missing from the map", HasFlag2000(8, 6));
	CheckOverlays("a cell missing from the map", {});

	map.MapCoordBounds = oldBounds;
	Clear();
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	static Things theThings;
	thingsPointer = &theThings;
	for (int i = 0; i < OverlayCount; ++i) {
		things.Overlays[i].ArrayIndex = i;
		things.Overlays[i].Land = LandType::Clear;
		things.OverlayItems[i] = &things.Overlays[i];
	}
	for (int i = 0; i < TileCount; ++i) {
		things.Tiles[i].ArrayIndex = i;
		things.TileItems[i] = &things.Tiles[i];
		things.Tiles[i].Image = things.Wide.AsImage();
	}
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, things.OverlayItems, OverlayCount);
	LentArray<IsometricTileTypeClass *> lentTiles(IsometricTileTypeClass::Array, things.TileItems, TileCount);
	IsometricTileTypeClass::WoodBridgeSet = WoodSet;
	IsometricTileTypeClass::BridgeSet = ConcreteSet;
	IsometricTileTypeClass::BridgeMiddle1 = M1;
	IsometricTileTypeClass::BridgeMiddle2 = M2;
	IsometricTileTypeClass::BridgeBottomRight1 = 13;
	IsometricTileTypeClass::BridgeBottomRight2 = 14;
	IsometricTileTypeClass::BridgeTopLeft1 = 15;
	IsometricTileTypeClass::BridgeTopLeft2 = 16;
	IsometricTileTypeClass::BridgeBottomLeft1 = 17;
	IsometricTileTypeClass::BridgeBottomLeft2 = 18;
	IsometricTileTypeClass::BridgeTopRight1 = 19;
	IsometricTileTypeClass::BridgeTopRight2 = 20;
	overlaysBefore = OverlayClass::Array.Count;

	TestAll();

	DropOverlays();
	IsometricTileTypeClass::WoodBridgeSet = -1;
	IsometricTileTypeClass::BridgeSet = -1;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w26c09_bridgesall: all passed\n");
	return 0;
}
