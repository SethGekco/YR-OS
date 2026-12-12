// The repair of the high bridges (map/maphighbridges.cpp) and the zone
// connections it joins again (map/mapzones.cpp).
// VERIFIES 0x5851B0 (MapClass::RelinkSubzonesAcross)
// VERIFIES 0x56DB70 (MapClass::ConnectBridgeAt)
// VERIFIES 0x569760 (MapClass::RepairWoodBridgeSpan)
// VERIFIES 0x568E40 (MapClass::RepairBridgeSpan)
// VERIFIES 0x570050 (MapClass::RepairWoodBridgeAt)
// VERIFIES 0x573540 (MapClass::RepairConcreteBridgeAt)
// Expected values by hand from the disassembly: each scene below writes
// out the cells the walks visit and what each gets. Two things are taken
// from the converted code itself: the screen points of a stretch's two
// ends (TacticalClass::CoordsToClient; the margin formula on top is by
// hand), and in the ConnectBridgeAt case the subzone numbers the world
// gives its cells (the expected additions are counted from them by a
// small model in the test).
//
// The test theater is wave 11a's (w11a_bridge_test): wood set 20,
// concrete set 40; BridgeMiddle1 3 (the wood middle piece along X is tile
// 22, the gap 26), BridgeMiddle2 8 (27 .. 31); the heads 13 .. 20
// (BottomRight 13, 14; TopLeft 15, 16; BottomLeft 17, 18; TopRight 19, 20).
//
// The overlays the spans lay are made for real (Game::IsActive and
// ScenarioInit set while a repair runs), so OverlayClass::Mark stamps
// them into their cells; they are deleted again after each scene.
//
// Library Alpha 2 (RockPatch 1.05, TrainBridgeSet): a third set, the rail
// set at 60, repaired as the bridge repair hut repairs it (the concrete
// functions with a rail bridge in hand), laying the rail overlays 0x3B and
// 0x3C.
//
// Not pinned: what Update_Pathfinding_1 / _2 do with the cells the
// repairs list (their own tests), and what RestoreWoodBridge does with the
// lone low bridge overlay of the early-return case (only that the high
// bridge is left alone).
#include "runtime/fixes.h"
#include "alpha2_rail.h"
#include "w10a_world.h"

#include "game/globals.h"
#include "overlay/overlayclass.h"
#include "trigger/destroyedobjects.h"

#include <cstddef>
#include <initializer_list>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

constexpr int OverlayCount = 0xF0;
constexpr int TileCount = 80;
constexpr int WoodSet = 20;
constexpr int ConcreteSet = 40;
constexpr int RailSet = 60;
constexpr int M1 = 3;
constexpr int M2 = 8;
constexpr unsigned Flag2000 = 0x2000;
constexpr unsigned OwnerFlags = 0x180; // a bridge overlay's owner cell: 0x100 and 0x80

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

// The overlays made since the scene began leave the lists and are deleted.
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
	// The connections go first: Reset numbers the subzones afresh and
	// links them across every connection, whose bridge cells it has made
	// bare (the executable reads a tunnel's exit through a null tube there).
	MapClass::Instance.ZoneConnections.Clear();
	world.Reset();
	World::Forget();
	MapClass::Instance.CellStructs1.Clear();
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			At(x, y).BridgeOwnerCell = nullptr;
		}
	}
	overlaysBefore = OverlayClass::Array.Count;
}

// Runs `call` the way the game would: active, overlays placed without the
// occupancy test.
template<class F>
void Live(F call)
{
	Game::IsActive = true;
	Unsorted::ScenarioInit = 1;
	call();
	Unsorted::ScenarioInit = 0;
	Game::IsActive = false;
}

// The overlays made in this scene, as cells and type numbers, against the
// list expected.
struct Laid
{
	int X;
	int Y;
};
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
		if (overlay->Type == nullptr || overlay->Type->ArrayIndex != type || x != cell.X || y != cell.Y
			|| At(cell.X, cell.Y).OverlayTypeIndex != type) {
			std::printf("FAIL %s: overlay %d is %d at (%d, %d), expected %d at (%d, %d)\n", what, i - overlaysBefore - 1,
				overlay->Type != nullptr ? overlay->Type->ArrayIndex : -1, x, y, type, cell.X, cell.Y);
			++failures;
		}
	}
}

// The tile number of `offset` (counted from 1, as the bridge code counts)
// in a set.
int Tile(int set, int offset)
{
	return set + offset - 1;
}

void Tile(int x, int y, int tile, int tileCell)
{
	At(x, y).IsoTileTypeIndex = tile;
	At(x, y).SubTileIndex = static_cast<char>(tileCell);
}

bool HasFlag2000(int x, int y)
{
	return (At(x, y).Flags & Flag2000) != 0;
}

Point2D Screen(int x, int y, int level)
{
	CoordStruct coords{x * 256 + 128, y * 256 + 128, level * MapClass::LevelHeight};
	Point2D point{0, 0};
	TacticalClass::Instance->CoordsToClient(&coords, &point);
	return point;
}

// The rectangle a span leaves: from its first cell to the head, 64 pixels
// round.
RectangleStruct Stretch(Point2D a, Point2D b)
{
	int const dx = a.X - b.X;
	int const dy = a.Y - b.Y;
	return RectangleStruct{(a.X < b.X ? a.X : b.X) - 0x40, (a.Y < b.Y ? a.Y : b.Y) - 0x40, (dx < 0 ? -dx : dx) + 0x80,
		(dy < 0 ? -dy : dy) + 0x80};
}

bool Same(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

bool DirtyCovers(RectangleStruct const & rect)
{
	for (int i = 0; i < World::DirtyCount(); ++i) {
		RectangleStruct const & area = World::Dirty(i);
		if (area.X <= rect.X && area.Y <= rect.Y && area.X + area.Width >= rect.X + rect.Width
			&& area.Y + area.Height >= rect.Y + rect.Height) {
			return true;
		}
	}
	return false;
}

// RelinkSubzonesAcross.
void TestRelink()
{
	MapClass & map = MapClass::Instance;
	struct Number
	{
		int X;
		int Y;
		short Subzone;
	};
	auto const prepare = [&](std::initializer_list<Number> numbers) {
		for (int level = 0; level < 3; ++level) {
			DynamicVectorClass<SubzoneTrackingStruct> & tracking = map.SubzoneTracking[level];
			tracking.SetCapacity(16, nullptr);
			tracking.Count = 16;
			for (int i = 0; i < 16; ++i) {
				tracking.Items[i].SubzoneConnections.Clear();
			}
			for (Number const & n : numbers) {
				world.SubEntry(n.X, n.Y).word_0[level] = n.Subzone;
			}
		}
	};
	// The list of `subzone` at `level`, as numbers; every flag byte 0.
	auto const list = [&](int level, int subzone, std::initializer_list<unsigned> expected) {
		DynamicVectorClass<SubzoneConnectionStruct> const & items = map.SubzoneTracking[level].Items[subzone].SubzoneConnections;
		bool ok = items.Count == static_cast<int>(expected.size());
		int i = 0;
		for (unsigned other : expected) {
			ok = ok && i < items.Count && items.Items[i].unknown_dword_0 == other && items.Items[i].unknown_byte_4 == 0;
			++i;
		}
		return ok;
	};

	// A concrete bridge along X (tile 6 of the set: the side cells are to
	// the north and the south of each end). The ends 10 and 11, the north
	// sides 12 and 13, the south sides 14 and 15, at all three levels.
	Clear();
	Tile(5, 6, ConcreteSet + 6, 4);
	ZoneConnectionClass const link(CellStruct{5, 6}, CellStruct{7, 6}, true, nullptr);
	prepare({{5, 6, 10}, {7, 6, 11}, {5, 5, 12}, {7, 5, 13}, {5, 7, 14}, {7, 7, 15}, {0, 0, 9}});
	map.RelinkSubzonesAcross(&link);
	for (int level = 0; level < 3; ++level) {
		Check("relink: the ends meet", list(level, 10, {11}) && list(level, 11, {10}));
		Check("relink: the north sides meet", list(level, 12, {13}) && list(level, 13, {12}));
		Check("relink: the south sides meet", list(level, 14, {15}) && list(level, 15, {14}));
		Check("relink: nothing else", list(level, 9, {}));
	}
	// Again: added again (no test whether they are there).
	map.RelinkSubzonesAcross(&link);
	Check("relink: twice, twice listed", list(0, 10, {11, 11}) && list(2, 15, {14, 14}) && list(1, 12, {13, 13}));

	// A first cell that is no bridge tile: the executable leaves three of
	// the side cells as its stack had them (garbage); FIX
	// MapRelinkSidesUnset makes them all the zero cell, whose subzone (9)
	// meets itself twice over.
	if constexpr (Fixes::Enabled) {
		At(5, 6).IsoTileTypeIndex = 0xFFFF;
		prepare({});
		map.RelinkSubzonesAcross(&link);
		Check("relink: no bridge tile: the ends (fix)", list(0, 10, {11}) && list(0, 11, {10}));
		Check("relink: no bridge tile: the zero cell four times (fix)", list(1, 9, {9, 9, 9, 9}) && list(1, 12, {})
			&& list(1, 15, {}));
	}

	// A wood bridge along Y (tile 3 of the set: the side cells are to the
	// east and the west).
	Clear();
	Tile(6, 5, WoodSet + 3, 0);
	ZoneConnectionClass const down(CellStruct{6, 5}, CellStruct{6, 7}, true, nullptr);
	prepare({{6, 5, 10}, {6, 7, 11}, {7, 5, 12}, {7, 7, 13}, {5, 5, 14}, {5, 7, 15}, {0, 0, 9}});
	map.RelinkSubzonesAcross(&down);
	Check("relink: wood along Y", list(2, 10, {11}) && list(2, 13, {12}) && list(2, 14, {15}) && list(2, 9, {}));
	// Library Alpha 2: a rail bridge along Y the same.
	Tile(6, 5, RailSet + 3, 0);
	Alpha2Rail::Choose(RailSet);
	prepare({{6, 5, 10}, {6, 7, 11}, {7, 5, 12}, {7, 7, 13}, {5, 5, 14}, {5, 7, 15}, {0, 0, 9}});
	map.RelinkSubzonesAcross(&down);
	Library::Clear();
	Check("relink alpha2: rail along Y", list(2, 10, {11}) && list(2, 13, {12}) && list(2, 14, {15}) && list(2, 9, {}));
	Tile(6, 5, WoodSet + 3, 0);

	// A subzone number past the tracking vector: the executable indexes
	// with it unchecked (past the items); FIX MapZoneSubzoneBound passes
	// the pair over.
	if constexpr (Fixes::Enabled) {
		world.SubEntry(6, 7).word_0[0] = 40;
		prepare({});
		world.SubEntry(6, 7).word_0[0] = 40;
		map.RelinkSubzonesAcross(&down);
		Check("relink: a number outside the vector links nothing (fix)", list(0, 10, {}) && list(0, 12, {13})
			&& list(1, 10, {11}));
	}
	Clear();
}

// ConnectBridgeAt.
void TestConnect()
{
	MapClass & map = MapClass::Instance;
	CellStruct const from{5, 6};
	CellStruct const to{7, 6};
	CellStruct const on{6, 6};
	auto const lay = [] {
		// A concrete bridge along X from (5, 6) to (7, 6) with a gap at
		// (6, 6): RebuildZoneConnections lists it out of use.
		Tile(5, 6, ConcreteSet + 6, 4);
		Tile(7, 6, ConcreteSet + 7, 4);
	};

	Clear();
	lay();
	// The subzones' list lengths the relinking should give: one more on
	// each side of the three pairs, at each level (the world's numbers).
	std::vector<int> expected[3];
	CellStruct const pairs[3][2] = {{from, to}, {{5, 5}, {7, 5}}, {{5, 7}, {7, 7}}};
	bool fits = true;
	for (int level = 0; level < 3; ++level) {
		DynamicVectorClass<SubzoneTrackingStruct> const & tracking = map.SubzoneTracking[level];
		for (int i = 0; i < tracking.Count; ++i) {
			expected[level].push_back(tracking.Items[i].SubzoneConnections.Count);
		}
		for (auto const & pair : pairs) {
			for (CellStruct const & cell : pair) {
				int const number = world.SubEntry(cell.X, cell.Y).word_0[level];
				fits = fits && number >= 0 && number < tracking.Count;
				if (number >= 0 && number < tracking.Count) {
					++expected[level][static_cast<std::size_t>(number)];
				}
			}
		}
	}
	Check("connect: the world's subzones are numbered", fits);
	Check("connect: the ends lie in one zone", map.AreCellsInSameZone(&from, &to, 0, false, false, false));
	// None listed: they are rebuilt; the one found is out of use, comes
	// into use and is linked; the ends were in one zone already: false.
	Check("connect: rebuilt, joined, one zone: false", !map.ConnectBridgeAt(&on));
	Check("connect: the connection is in use now", map.ZoneConnections.Count == 1 && map.ZoneConnections.Items[0].unknown_bool_08);
	bool counts = true;
	for (int level = 0; level < 3; ++level) {
		DynamicVectorClass<SubzoneTrackingStruct> const & tracking = map.SubzoneTracking[level];
		for (int i = 0; i < tracking.Count && i < static_cast<int>(expected[level].size()); ++i) {
			counts = counts && tracking.Items[i].SubzoneConnections.Count == expected[level][static_cast<std::size_t>(i)];
		}
	}
	Check("connect: the subzones across are linked", counts);
	// In use already: nothing more.
	Check("connect: once in use, false", !map.ConnectBridgeAt(&on) && map.ZoneConnections.Count == 1);
	counts = true;
	for (int level = 0; level < 3; ++level) {
		DynamicVectorClass<SubzoneTrackingStruct> const & tracking = map.SubzoneTracking[level];
		for (int i = 0; i < tracking.Count && i < static_cast<int>(expected[level].size()); ++i) {
			counts = counts && tracking.Items[i].SubzoneConnections.Count == expected[level][static_cast<std::size_t>(i)];
		}
	}
	Check("connect: once in use, nothing linked again", counts);
	CellStruct const away{12, 12};
	Check("connect: no bridge through the cell", !map.ConnectBridgeAt(&away));

	// The ends in two zones (a wall between them, the zones numbered
	// before the bridge is joined): true.
	Clear();
	lay();
	for (int y = 0; y < World::Side; ++y) {
		world.Entry(6, y).CellPassability = 7;
	}
	map.Update_Pathfinding_1();
	Check("connect: the wall parts the zones", !map.AreCellsInSameZone(&from, &to, 0, false, false, false));
	Check("connect: joined across two zones: true", map.ConnectBridgeAt(&on));
	Clear();
}

// RepairWoodBridgeSpan / RepairBridgeSpan.
void TestSpan()
{
	MapClass & map = MapClass::Instance;
	struct Kind
	{
		char const * Name;
		void (MapClass::*Span)(CellClass *, int, RectangleStruct *);
		int Set;
		int AlongX; // the overlay laid along X, then along Y
		int AlongY;
		bool Rail; // library Alpha 2: the concrete function with a rail bridge in hand
	};
	Kind const kinds[3] = {{"wood", &MapClass::RepairWoodBridgeSpan, WoodSet, 0xED, 0xEE, false},
		{"concrete", &MapClass::RepairBridgeSpan, ConcreteSet, 0x18, 0x19, false},
		{"rail", &MapClass::RepairBridgeSpan, RailSet, 0x3B, 0x3C, true}};
	for (Kind const & kind : kinds) {
		if (kind.Rail) {
			Alpha2Rail::Choose(RailSet);
		}
		Alpha2Rail::InHand const hand(kind.Rail);
		for (int direction : {2, 4}) {
			bool const alongX = direction == 2;
			int const middle = alongX ? M1 : M2;
			int const centre = alongX ? 4 : 2;
			int const overlay = alongX ? kind.AlongX : kind.AlongY;
			// From S, the stretch c1 .. c4: c1 a whole middle piece on a
			// tile cell that takes overlay (odd along X, above 4 along Y),
			// c2 a gap on its centre cell, c3 a whole piece on a tile cell
			// that takes none, c4 the head that ends the bridge (the near
			// one: BottomRight along X, BottomLeft along Y).
			auto const cell = [&](int i) {
				return alongX ? CellStruct{static_cast<short>(4 + i), 6} : CellStruct{6, static_cast<short>(4 + i)};
			};
			CellStruct const s = cell(0);
			CellStruct const c1 = cell(1);
			CellStruct const c2 = cell(2);
			CellStruct const c3 = cell(3);
			CellStruct const c4 = cell(4);
			// The cells across the gap.
			CellStruct const a = alongX ? CellStruct{c2.X, 5} : CellStruct{7, c2.Y};
			CellStruct const b = alongX ? CellStruct{c2.X, 7} : CellStruct{5, c2.Y};
			auto const lay = [&](bool head) {
				Clear();
				At(s.X, s.Y).Level = 1;
				Tile(c1.X, c1.Y, Tile(kind.Set, middle), alongX ? 1 : 6);
				Tile(c2.X, c2.Y, Tile(kind.Set, middle + 4), centre);
				At(c2.X, c2.Y).Level = 2;
				Tile(c3.X, c3.Y, Tile(kind.Set, middle), alongX ? 2 : 3);
				if (head) {
					Tile(c4.X, c4.Y, Tile(kind.Set, alongX ? 13 : 17), centre);
					At(c4.X, c4.Y).Level = 3;
					At(c4.X, c4.Y).Flags |= Flag2000;
				}
			};
			char what[96];
			std::snprintf(what, sizeof what, "span %s %d", kind.Name, direction);

			// The whole of it.
			lay(true);
			RectangleStruct rect{1, 2, 3, 4};
			Live([&] { (map.*kind.Span)(&At(s.X, s.Y), direction, &rect); });
			if (!(At(c2.X, c2.Y).IsoTileTypeIndex == Tile(kind.Set, middle) && At(c2.X, c2.Y).Level == 6
					&& At(a.X, a.Y).Level == 4 && At(b.X, b.Y).Level == 4)) {
				std::printf("FAIL %s: the gap: tile %d level %d, across %d %d\n", what, At(c2.X, c2.Y).IsoTileTypeIndex,
					At(c2.X, c2.Y).Level, At(a.X, a.Y).Level, At(b.X, b.Y).Level);
				++failures;
			}
			Check("span: the other pieces keep their tiles", At(c1.X, c1.Y).IsoTileTypeIndex == Tile(kind.Set, middle)
				&& At(c3.X, c3.Y).IsoTileTypeIndex == Tile(kind.Set, middle) && At(c1.X, c1.Y).Level == 0);
			Check("span: the head loses flag 0x2000", !HasFlag2000(c4.X, c4.Y));
			CheckOverlays(what, {{s.X, s.Y}, {c1.X, c1.Y}}, overlay);
			RectangleStruct const stretch = Stretch(Screen(s.X, s.Y, 1), Screen(c4.X, c4.Y, 3));
			if (!Same(rect, stretch)) {
				std::printf("FAIL %s: rect %d %d %d %d, expected %d %d %d %d\n", what, rect.X, rect.Y, rect.Width,
					rect.Height, stretch.X, stretch.Y, stretch.Width, stretch.Height);
				++failures;
			}

			// Without a rectangle: the same, the rectangle not asked for.
			lay(true);
			Live([&] { (map.*kind.Span)(&At(s.X, s.Y), direction, nullptr); });
			Check("span: without a rectangle", !HasFlag2000(c4.X, c4.Y)
				&& At(c2.X, c2.Y).IsoTileTypeIndex == Tile(kind.Set, middle));
			CheckOverlays(what, {{s.X, s.Y}, {c1.X, c1.Y}}, overlay);

			// No head within 29 cells: the gap on the way is filled (quirk:
			// the zones are not told), nothing laid, the rectangle untouched.
			lay(false);
			rect = RectangleStruct{1, 2, 3, 4};
			Live([&] { (map.*kind.Span)(&At(s.X, s.Y), direction, &rect); });
			Check("span: no head: the gap is filled all the same",
				At(c2.X, c2.Y).IsoTileTypeIndex == Tile(kind.Set, middle) && At(c2.X, c2.Y).Level == 6);
			Check("span: no head: the rectangle is left alone", Same(rect, RectangleStruct{1, 2, 3, 4}));
			CheckOverlays(what, {}, overlay);

			// The far head (TopLeft / TopRight) does not end a stretch.
			lay(false);
			Tile(c4.X, c4.Y, Tile(kind.Set, alongX ? 15 : 19), centre);
			At(c4.X, c4.Y).Flags |= Flag2000;
			Live([&] { (map.*kind.Span)(&At(s.X, s.Y), direction, nullptr); });
			Check("span: the far head is walked past", HasFlag2000(c4.X, c4.Y));
			CheckOverlays(what, {}, overlay);
		}

		// Another direction: walked to the end with nothing looked at.
		Clear();
		Tile(6, 6, Tile(kind.Set, M1 + 4), 4);
		RectangleStruct rect{1, 2, 3, 4};
		Live([&] { (map.*kind.Span)(&At(5, 5), 3, &rect); });
		Check("span: direction 3 looks at nothing", At(6, 6).IsoTileTypeIndex == Tile(kind.Set, M1 + 4)
			&& Same(rect, RectangleStruct{1, 2, 3, 4}));
		CheckOverlays("span: direction 3", {}, 0);
	}
	Clear();
	Library::Clear();
}

// RepairWoodBridgeAt / RepairConcreteBridgeAt.
void TestRepair()
{
	MapClass & map = MapClass::Instance;
	LTRBStruct const oldBounds = map.MapCoordBounds;
	struct Kind
	{
		char const * Name;
		void (MapClass::*Repair)(CellStruct const &);
		bool Concrete;
		int Set;
		int AlongX;
		int AlongY;
		int Low; // a low bridge overlay of the kind (the last), and one past it
		int PastLow;
		bool Rail; // library Alpha 2: the concrete function with a rail bridge in hand
	};
	Kind const kinds[3] = {{"wood", &MapClass::RepairWoodBridgeAt, false, WoodSet, 0xED, 0xEE, 0x65, 0x66, false},
		{"concrete", &MapClass::RepairConcreteBridgeAt, true, ConcreteSet, 0x18, 0x19, 0xE8, 0xE9, false},
		{"rail", &MapClass::RepairConcreteBridgeAt, true, RailSet, 0x3B, 0x3C, 0xE8, 0xE9, true}};
	for (Kind const & kind : kinds) {
		if (kind.Rail) {
			Alpha2Rail::Choose(RailSet);
		}
		Alpha2Rail::InHand const hand(kind.Rail);
		char what[96];
		auto const repair = [&](int x, int y) {
			CellStruct const cell{static_cast<short>(x), static_cast<short>(y)};
			Live([&] { (map.*kind.Repair)(cell); });
		};
		auto const begin = [&](char const * scene) {
			Clear();
			std::snprintf(what, sizeof what, "repair %s: %s", kind.Name, scene);
			// The concrete function walks inside this map's bounds, the
			// wood one inside the global map's diamond (the world's
			// bounds are zero, which the wood scenes thus show it ignores).
			map.MapCoordBounds = kind.Concrete ? LTRBStruct{1, 1, 13, 13} : LTRBStruct{0, 0, 0, 0};
		};

		// A: an owner cell north of the cell (5, 9): from it north to the
		// TopLeft head at (5, 6); its stretch east to the BottomRight head
		// at (8, 6).
		auto const sceneA = [&] {
			At(5, 8).Flags = OwnerFlags;
			Tile(5, 6, Tile(kind.Set, 15), 8);
			At(5, 6).Flags = Flag2000;
			Tile(8, 6, Tile(kind.Set, 13), 4);
			At(8, 6).Flags = Flag2000;
		};
		begin("a head");
		sceneA();
		repair(5, 9);
		Check(what, !HasFlag2000(5, 6) && !HasFlag2000(8, 6));
		CheckOverlays(what, {{5, 6}, {6, 6}, {7, 6}}, kind.AlongX);
		Check("repair: the stretch is redrawn", DirtyCovers(Stretch(Screen(5, 6, 0), Screen(8, 6, 0))));

		// A low bridge of the kind within two cells: that is restored and
		// nothing else; one overlay past the kind's is no low bridge.
		begin("a low bridge near");
		sceneA();
		At(4, 10).OverlayTypeIndex = kind.Low;
		repair(5, 9);
		Check(what, HasFlag2000(5, 6) && HasFlag2000(8, 6) && At(6, 6).OverlayTypeIndex == -1);
		begin("an overlay past the low bridges");
		sceneA();
		At(4, 10).OverlayTypeIndex = kind.PastLow;
		repair(5, 9);
		Check(what, !HasFlag2000(5, 6));

		// The walk's limits: the concrete function stops at this map's
		// bounds (row 6 above them), the wood one at the diamond.
		begin("the bounds");
		sceneA();
		map.MapCoordBounds = LTRBStruct{1, 7, 13, 7};
		repair(5, 9);
		Check(what, kind.Concrete ? HasFlag2000(5, 6) : !HasFlag2000(5, 6));
		begin("the diamond");
		At(9, 8).Flags = OwnerFlags;
		Tile(9, 5, Tile(kind.Set, 15), 8); // 9 - 5 = 4: off the diamond
		At(9, 5).Flags = Flag2000;
		repair(9, 9);
		Check(what, kind.Concrete ? !HasFlag2000(9, 5) : HasFlag2000(9, 5));

		// Nothing within three cells: nothing.
		begin("nothing near");
		sceneA();
		repair(12, 12);
		Check(what, HasFlag2000(5, 6) && OverlayClass::Array.Count == overlaysBefore);

		// B: a gap on tile cell 5 met first. It is filled, the cells
		// across it from the cell to its west (6, 6) come up by 4, then
		// the bridge two cells west of it is repaired first: from (5, 6)
		// the owner cell (5, 4) two cells north, north again to the
		// TopLeft head (5, 3) and east to (7, 3). Then the gap's own
		// stretch east to the head at (9, 6).
		begin("a gap and the bridge before it");
		At(7, 7).Flags = OwnerFlags;
		Tile(7, 6, Tile(kind.Set, M1 + 4), 5);
		At(7, 6).Level = 2;
		for (int y : {5, 6, 7}) {
			At(6, y).Level = 1;
		}
		Tile(9, 6, Tile(kind.Set, 14), 4);
		At(9, 6).Flags = Flag2000;
		At(5, 4).Flags = OwnerFlags;
		Tile(5, 3, Tile(kind.Set, 16), 8);
		At(5, 3).Flags = Flag2000;
		Tile(7, 3, Tile(kind.Set, 13), 4);
		At(7, 3).Flags = Flag2000;
		repair(7, 8);
		Check(what, At(7, 6).IsoTileTypeIndex == Tile(kind.Set, M1) && At(7, 6).Level == 2 && At(6, 5).Level == 5
			&& At(6, 6).Level == 5 && At(6, 7).Level == 5);
		Check("repair: both bridges' heads", !HasFlag2000(5, 3) && !HasFlag2000(7, 3) && !HasFlag2000(9, 6));
		CheckOverlays(what, {{5, 3}, {6, 3}, {7, 6}, {8, 6}}, kind.AlongX);

		// C: the same along Y (flag 0x800: west): the owner cell is the
		// cell itself; the gap at (7, 7) is filled, the cells across from
		// the cell to its north (7, 6) come up; nothing two cells north of
		// it; the stretch south to the BottomLeft head (7, 9).
		begin("a gap along Y");
		At(8, 7).Flags = OwnerFlags | 0x800;
		Tile(7, 7, Tile(kind.Set, M2 + 4), 7);
		Tile(7, 9, Tile(kind.Set, 17), 2);
		At(7, 9).Flags = Flag2000;
		repair(8, 7);
		Check(what, At(7, 7).IsoTileTypeIndex == Tile(kind.Set, M2) && At(7, 6).Level == 4 && At(6, 6).Level == 4
			&& At(8, 6).Level == 4 && At(7, 7).Level == 0 && !HasFlag2000(7, 9));
		CheckOverlays(what, {{7, 7}, {7, 8}}, kind.AlongY);

		// D: a TopRight head met going west.
		begin("a head along Y");
		At(8, 7).Flags = OwnerFlags | 0x800;
		Tile(7, 7, Tile(kind.Set, 19), 0xC);
		At(7, 7).Flags = Flag2000;
		Tile(7, 9, Tile(kind.Set, 18), 2);
		At(7, 9).Flags = Flag2000;
		repair(8, 7);
		Check(what, !HasFlag2000(7, 7) && !HasFlag2000(7, 9));
		CheckOverlays(what, {{7, 7}, {7, 8}}, kind.AlongY);

		// E: a laid-down body (0x400) along X: east past its end (three
		// more cells), two back: (6, 8); north to the head at (6, 6). A
		// decoy head in the cell's own column stays.
		auto const sceneE = [&](int bodyEnd) {
			for (int x = 4; x <= bodyEnd; ++x) {
				At(x, 8).Flags = 0x400;
			}
			Tile(6, 6, Tile(kind.Set, 15), 8);
			At(6, 6).Flags = Flag2000;
			Tile(4, 6, Tile(kind.Set, 15), 8);
			At(4, 6).Flags = Flag2000;
			Tile(8, 6, Tile(kind.Set, 13), 4);
		};
		begin("a laid-down body");
		sceneE(7);
		repair(4, 8);
		Check(what, !HasFlag2000(6, 6) && HasFlag2000(4, 6));
		CheckOverlays(what, {{6, 6}, {7, 6}}, kind.AlongX);
		// Four more body cells: given up.
		begin("a body too long");
		sceneE(8);
		repair(4, 8);
		Check(what, HasFlag2000(6, 6) && HasFlag2000(4, 6) && OverlayClass::Array.Count == overlaysBefore);

		// F: an overlay cell that is not the owner: from its owner cell.
		begin("an overlay cell's owner");
		At(5, 8).Flags = 0x100;
		At(5, 8).BridgeOwnerCell = &At(6, 8);
		Tile(6, 6, Tile(kind.Set, 15), 8);
		At(6, 6).Flags = Flag2000;
		// The decoy is the other variant: SetTileFlag2000 spreads to
		// neighbours of the same tile.
		Tile(5, 6, Tile(kind.Set, 16), 8);
		At(5, 6).Flags = Flag2000;
		Tile(8, 6, Tile(kind.Set, 13), 4);
		repair(5, 9);
		Check(what, !HasFlag2000(6, 6) && HasFlag2000(5, 6));
		// Without an owner cell: the executable reads through null (a
		// fault); FIX HighBridgeNoOwner does nothing.
		if constexpr (Fixes::Enabled) {
			begin("an overlay cell without an owner (fix)");
			At(5, 8).Flags = 0x100;
			Tile(5, 6, Tile(kind.Set, 15), 8);
			At(5, 6).Flags = Flag2000;
			repair(5, 9);
			Check(what, HasFlag2000(5, 6) && OverlayClass::Array.Count == overlaysBefore);
		}
	}
	map.MapCoordBounds = oldBounds;
	Clear();
	Library::Clear();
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

	TestRelink();
	TestConnect();
	TestSpan();
	TestRepair();

	DropOverlays();
	IsometricTileTypeClass::WoodBridgeSet = -1;
	IsometricTileTypeClass::BridgeSet = -1;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
