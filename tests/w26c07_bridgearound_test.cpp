// Wave 26 (w26c07): the repair of the first high bridge found around a
// cell (MapClass::RepairWoodBridgeAround 0x56A980, RepairBridgeAround
// 0x56A4C0; map/maphighbridges.cpp). The world and the theater are wave
// 19g's (w19g_bridgerepair_test): a 16 x 16 map, wood set 20, concrete set
// 40; BridgeMiddle1 3, BridgeMiddle2 8; the heads 13 .. 20 (BottomRight 13,
// 14; TopLeft 15, 16; BottomLeft 17, 18; TopRight 19, 20). Expected values
// by hand from the disassembly: each scene writes out the squares the
// search looks at and what the cell it stops at gets; what the span does
// from there is the span's own (its tests in w19g), checked here by the
// heads it clears and the overlays it lays.
// VERIFIES 0x56A4C0
// VERIFIES 0x56A980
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
};

// The overlays made in this scene, as cells and type numbers.
void CheckOverlays(char const * what, std::initializer_list<Laid> cells, int type)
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
		if (overlay->Type == nullptr || overlay->Type->ArrayIndex != type || x != cell.X || y != cell.Y) {
			std::printf("FAIL %s: overlay %d is %d at (%d, %d), expected %d at (%d, %d)\n", what, i - overlaysBefore - 1,
				overlay->Type != nullptr ? overlay->Type->ArrayIndex : -1, x, y, type, cell.X, cell.Y);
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

void TestAround()
{
	MapClass & map = MapClass::Instance;
	LTRBStruct const oldBounds = map.MapCoordBounds;
	struct Kind
	{
		char const * Name;
		void (MapClass::*Around)(CellStruct const *);
		int Set;
		int Other; // the other kind's set
		int AlongX;
		int AlongY;
	};
	Kind const kinds[2] = {{"wood", &MapClass::RepairWoodBridgeAround, WoodSet, ConcreteSet, 0xED, 0xEE},
		{"concrete", &MapClass::RepairBridgeAround, ConcreteSet, WoodSet, 0x18, 0x19}};
	for (Kind const & kind : kinds) {
		char what[96];
		auto const begin = [&](char const * scene) {
			Clear();
			std::snprintf(what, sizeof what, "around %s: %s", kind.Name, scene);
		};
		auto const around = [&](int x, int y) {
			CellStruct const cell{static_cast<short>(x), static_cast<short>(y)};
			Game::IsActive = true;
			Unsorted::ScenarioInit = 1;
			(map.*kind.Around)(&cell);
			Unsorted::ScenarioInit = 0;
			Game::IsActive = false;
		};

		// A TopLeft head on tile cell 8: from (7, 7) the first square
		// (-1 .. 0) holds nothing; the second (-2 .. 1) meets (5, 6) at
		// dy -1, dx -2. Its flag is cleared and its stretch east repaired
		// to the BottomRight head at (8, 6).
		begin("a TopLeft head");
		Head(5, 6, Tile(kind.Set, 15), 8);
		Head(8, 6, Tile(kind.Set, 13), 4);
		around(7, 7);
		Check(what, !HasFlag2000(5, 6) && !HasFlag2000(8, 6));
		CheckOverlays(what, {{5, 6}, {6, 6}, {7, 6}}, kind.AlongX);

		// On another tile cell: passed over; nothing anywhere.
		begin("a TopLeft head on tile cell 7");
		Head(5, 6, Tile(kind.Set, 16), 7);
		Head(8, 6, Tile(kind.Set, 13), 4);
		around(7, 7);
		Check(what, HasFlag2000(5, 6) && HasFlag2000(8, 6));
		CheckOverlays(what, {}, kind.AlongX);

		// The other kind's head: not this function's.
		begin("the other kind's head");
		Head(5, 6, Tile(kind.Other, 15), 8);
		Head(8, 6, Tile(kind.Other, 13), 4);
		around(7, 7);
		Check(what, HasFlag2000(5, 6) && HasFlag2000(8, 6));
		CheckOverlays(what, {}, kind.AlongX);

		// A gap along X on tile cell 5, the cell itself (the first square's
		// last cell): the whole piece again, the three cells across from
		// the cell to its west (5, 5), (5, 6), (5, 7) up by 4, the gap's own
		// level kept; its stretch to the BottomRight head at (8, 6).
		begin("a gap along X");
		Tile(6, 6, Tile(kind.Set, M1 + 4), 5);
		At(6, 6).Level = 2;
		for (int y : {5, 6, 7}) {
			At(5, y).Level = 1;
		}
		Head(8, 6, Tile(kind.Set, 14), 4);
		around(6, 6);
		Check(what, At(6, 6).IsoTileTypeIndex == Tile(kind.Set, M1) && At(6, 6).Level == 2 && At(5, 5).Level == 5
			&& At(5, 6).Level == 5 && At(5, 7).Level == 5 && At(7, 6).Level == 0 && !HasFlag2000(8, 6));
		CheckOverlays(what, {{6, 6}, {7, 6}}, kind.AlongX);

		// A middle piece damaged on one side: its stretch only; its tile
		// and the levels kept.
		begin("a damaged middle piece along X");
		Tile(6, 6, Tile(kind.Set, M1 + 1), 5);
		Head(8, 6, Tile(kind.Set, 13), 4);
		around(6, 6);
		Check(what, At(6, 6).IsoTileTypeIndex == Tile(kind.Set, M1 + 1) && At(5, 6).Level == 0 && !HasFlag2000(8, 6));
		CheckOverlays(what, {{6, 6}, {7, 6}}, kind.AlongX);

		// A TopRight head on tile cell 0xC: from (6, 6) the first square
		// meets (6, 5) at dy -1, dx 0; its stretch south to the BottomLeft
		// head at (6, 8).
		begin("a TopRight head");
		Head(6, 5, Tile(kind.Set, 19), 0xC);
		Head(6, 8, Tile(kind.Set, 17), 2);
		around(6, 6);
		Check(what, !HasFlag2000(6, 5) && !HasFlag2000(6, 8));
		CheckOverlays(what, {{6, 5}, {6, 6}, {6, 7}}, kind.AlongY);

		// A gap along Y on tile cell 7: the whole piece, the three cells
		// across from the cell to its north (6, 5), (7, 5), (5, 5) up by 4;
		// its stretch south to the head at (6, 8).
		begin("a gap along Y");
		Tile(6, 6, Tile(kind.Set, M2 + 4), 7);
		Head(6, 8, Tile(kind.Set, 18), 2);
		around(6, 6);
		Check(what, At(6, 6).IsoTileTypeIndex == Tile(kind.Set, M2) && At(6, 5).Level == 4 && At(7, 5).Level == 4
			&& At(5, 5).Level == 4 && At(6, 6).Level == 0 && At(5, 6).Level == 0 && !HasFlag2000(6, 8));
		CheckOverlays(what, {{6, 6}, {6, 7}}, kind.AlongY);

		// A middle piece along Y (whole) on tile cell 7: its stretch.
		begin("a middle piece along Y");
		Tile(6, 6, Tile(kind.Set, M2), 7);
		Head(6, 8, Tile(kind.Set, 17), 2);
		around(6, 6);
		Check(what, At(6, 6).IsoTileTypeIndex == Tile(kind.Set, M2) && At(6, 5).Level == 0 && !HasFlag2000(6, 8));
		CheckOverlays(what, {{6, 6}, {6, 7}}, kind.AlongY);

		// The search order (quirk kept): each square is looked at whole,
		// row by row from its low side, so from (7, 7) the head at (5, 5)
		// (two cells off) is met in the second square before the one at
		// (8, 8) (one cell off, but on the square's high side). No head
		// ends either stretch: the span gives up and lays nothing.
		begin("the search order");
		Head(8, 8, Tile(kind.Set, 15), 8);
		Head(5, 5, Tile(kind.Set, 16), 8);
		around(7, 7);
		Check(what, !HasFlag2000(5, 5) && HasFlag2000(8, 8));
		CheckOverlays(what, {}, kind.AlongX);

		// The bounds: Left 1, Top 1, Right 3, Bottom 3 (X and Y 1 .. 4);
		// the squares go on while n is below 3. From (2, 2): (0, 1) is in
		// the second square but off the bounds; (4, 2) is in bounds but two
		// cells off on the high side, which no square reaches.
		begin("the bounds");
		Head(0, 1, Tile(kind.Set, 15), 8);
		Head(4, 2, Tile(kind.Set, 15), 8);
		map.MapCoordBounds = LTRBStruct{1, 1, 3, 3};
		around(2, 2);
		Check(what, HasFlag2000(0, 1) && HasFlag2000(4, 2));
		// (1, 1) is in the first square: found.
		Head(1, 1, Tile(kind.Set, 16), 8);
		around(2, 2);
		Check(what, !HasFlag2000(1, 1) && HasFlag2000(0, 1) && HasFlag2000(4, 2));

		// The larger of Right and Bottom: Right 2, Bottom 5, so the squares
		// go on to n = 4 and reach (2, 6), three cells below (3, 3).
		begin("the larger of Right and Bottom");
		Head(2, 6, Tile(kind.Set, 15), 8);
		map.MapCoordBounds = LTRBStruct{1, 1, 2, 5};
		around(3, 3);
		Check(what, !HasFlag2000(2, 6));
		map.MapCoordBounds = LTRBStruct{1, 1, 5, 2}; // Y 1 .. 3: off the bounds
		At(2, 6).Flags |= Flag2000;
		around(3, 3);
		Check(what, HasFlag2000(2, 6));

		// A cell missing from this map's cell array is passed over.
		begin("a cell missing from the map");
		Head(5, 6, Tile(kind.Set, 15), 8);
		CellClass * const kept = map.Cells.Items[6 * 0x200 + 5];
		map.Cells.Items[6 * 0x200 + 5] = nullptr;
		around(7, 7);
		map.Cells.Items[6 * 0x200 + 5] = kept;
		Check(what, HasFlag2000(5, 6));
	}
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

	TestAround();

	DropOverlays();
	IsometricTileTypeClass::WoodBridgeSet = -1;
	IsometricTileTypeClass::BridgeSet = -1;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w26c07_bridgearound: all passed\n");
	return 0;
}
