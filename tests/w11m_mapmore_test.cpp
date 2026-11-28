// More of the map: the shroud lifted around a position, the visible
// rectangle, the nearest cell of a tile and a crate taken away (wave 11b,
// middle range).
// VERIFIES 0x568140 (MapClass::UnshroudArea)
// VERIFIES 0x567230 (MapClass::SetVisibleRect)
// VERIFIES 0x586FC0 (MapClass::NearestTileCell)
// VERIFIES 0x56C020 (MapClass::RemoveCrate)
// VERIFIES 0x580B20 (MapClass::IsOverlay74To101)
// VERIFIES 0x580B70 (MapClass::IsOverlay205To232)
// VERIFIES 0x586720 (MapClass::CleanFogEverywhere)
// VERIFIES 0x582D30 (MapClass::LinkAllConnections)
// VERIFIES 0x588990 (MapClass::LowestCellLevel)
// VERIFIES 0x586BF0 (MapClass::MarkBridgeBodies)
//
// Expected values by hand from the disassembly; the crate's redraw
// rectangle is compared with CellClass::ShapeRect / GetContainingRect
// joined by Drawing::Union (each separately verified), as the disassembly
// joins them; the linked subzones are compared with LinkSubzonesAcross
// asked for the same connection (a model, separately verified).
// Drawing::Intersect, IsWithinUsableArea, Math::sqrt, Crate::Take,
// CellClass::CleanFog and the cell walk are separately verified.
#include "runtime/fixes.h"
#include "w10a_world.h"

#include "crate/crate.h"
#include "drawing/drawing.h"
#include "housetype/housetypeclass.h"
#include "session/sessionclass.h"
#include "unittype/unittypeclass.h"

#include <cstdint>
#include <memory>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

MapClass & Map() { return MapClass::Instance; }

bool At(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

bool Same(RectangleStruct const & a, int x, int y, int w, int h)
{
	return a.X == x && a.Y == y && a.Width == w && a.Height == h;
}

unsigned const MappedNoFog = static_cast<unsigned>(AltCellFlag::Mapped) | static_cast<unsigned>(AltCellFlag::NoFog);

// --- 0x568140 ---------------------------------------------------------------

void TestUnshroud()
{
	world.Reset();
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).ShroudCounter = 3;
			world.At(x, y).GapsCoveringThisCell = 2;
			world.At(x, y).AltFlags = 0x1u;
		}
	}
	// Radius 1 around (6, 6): the 3 x 3 block (dx^2 + dy^2 < 4), every
	// cell of it whatever covers it.
	CoordStruct const centre{6 * 256 + 128, 6 * 256 + 128, 0};
	Map().UnshroudArea(&centre, 1);
	bool ok = true;
	int lifted = 0;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			CellClass const & cell = world.At(x, y);
			bool const inside = x >= 5 && x <= 7 && y >= 5 && y <= 7;
			if (inside) {
				++lifted;
				ok = ok && cell.ShroudCounter == 0 && cell.GapsCoveringThisCell == 0 && cell.AltFlags == (MappedNoFog | 0x1u);
			} else {
				ok = ok && cell.ShroudCounter == 3 && cell.GapsCoveringThisCell == 2 && cell.AltFlags == 0x1u;
			}
		}
	}
	Check("unshroud: the 3 x 3 block lifted, Mapped and NoFog set", ok && lifted == 9);

	// A raised position moves back: 480 leptons at 0.125 pixels each are
	// 60 pixels, -2 cells each way. Radius 0: the cell itself.
	double const savedFactor = TacticalClass::HeightToPixelFactor;
	TacticalClass::HeightToPixelFactor = 0.125;
	world.At(7, 6).ShroudCounter = 5;
	CoordStruct const high{9 * 256 + 128, 8 * 256 + 128, 480};
	Map().UnshroudArea(&high, 0);
	TacticalClass::HeightToPixelFactor = savedFactor;
	Check("unshroud: a raised position is moved back two cells", world.At(7, 6).ShroudCounter == 0
		&& world.At(9, 8).ShroudCounter == 3);

	// Off the map InvalidCell takes the writes; the last cell off the map
	// around (0, 0) is (1, -1) (dx outer, dy inner).
	MapClass::InvalidCell.ShroudCounter = 4;
	MapClass::InvalidCell.GapsCoveringThisCell = 4;
	MapClass::InvalidCell.AltFlags = 0;
	CoordStruct const corner{128, 128, 0};
	Map().UnshroudArea(&corner, 1);
	Check("unshroud: off the map, InvalidCell", MapClass::InvalidCell.ShroudCounter == 0
		&& MapClass::InvalidCell.GapsCoveringThisCell == 0 && MapClass::InvalidCell.AltFlags == MappedNoFog
		&& At(MapClass::InvalidCell.MapCoords, 1, -1));
	MapClass::InvalidCell.AltFlags = 0;
	world.Reset();
}

// --- 0x567230 ---------------------------------------------------------------

// A unit that counts what slot 72 is told.
class Watcher : public FakeUnit
{
public:
	void See(unsigned a, unsigned b) override
	{
		++Seen;
		LastA = a;
		LastB = b;
	}
	int Seen = 0;
	unsigned LastA = 99;
	unsigned LastB = 99;
};

void TestVisibleRect()
{
	world.Reset();
	World::Forget();
	RectangleStruct const savedMap = Map().MapRect;
	RectangleStruct const savedVisible = Map().VisibleRect;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	Map().MapRect = RectangleStruct{0, 0, 40, 30};
	TacticalClass::Instance->Redrawing = false;
	MapClass::InvalidCell.Level = 0;
	MapClass::InvalidCell.SlopeIndex = 0;

	// {1, 3, 50, 20} cut to the map is {1, 3, 39, 20}; X raised to 2; the
	// width held to 40 - 2 - 2 = 36; the height 20 within 30 - 3 - 6 = 21.
	Map().SetVisibleRect(RectangleStruct{1, 3, 50, 20});
	Check("visible: cut and held", Same(Map().VisibleRect, 2, 3, 36, 20));
	// {5, 1, 10, 40}: cut {5, 1, 10, 29}; Y raised to 2; width 10 within
	// 33; height held to 30 - 2 - 6 = 22.
	Map().SetVisibleRect(RectangleStruct{5, 1, 10, 40});
	Check("visible: the height held", Same(Map().VisibleRect, 5, 2, 10, 22));
	// Off the map entirely: Intersect answers zeros; X and Y become 2, the
	// width and height stay 0.
	Map().SetVisibleRect(RectangleStruct{100, 100, 5, 5});
	Check("visible: nothing in common", Same(Map().VisibleRect, 2, 2, 0, 0));
	Check("visible: the map flagged for a redraw", TacticalClass::Instance->Redrawing);

	// The playfield flags. With MapRect.Width 40 and the rectangle
	// {2, 3, 36, 20} a cell is inside when 46 < x + y <= 88, x - y < 36 and
	// y - x < 36 (level 0 off the 16 x 16 cells).
	Map().SetVisibleRect(RectangleStruct{1, 3, 50, 20});
	HouseTypeClass country;
	auto player = std::make_unique<HouseClass>();
	auto enemy = std::make_unique<HouseClass>();
	player->Type = &country;
	enemy->Type = &country;
	player->IsHumanPlayer = true;
	UnitTypeClass type;
	Watcher arriving;  // comes in, the player's: told
	Watcher inside;    // was in already: not told
	Watcher outside;   // stays out
	Watcher foreign;   // comes in, not the player's
	Watcher limbo;     // comes in, in limbo
	Watcher dead;      // comes in, not alive
	Watcher leaving;   // goes out
	Watcher * const all[7] = {&arriving, &inside, &outside, &foreign, &limbo, &dead, &leaving};
	for (Watcher * w : all) {
		w->Type = &type;
		w->Owner = player.get();
		w->IsAlive = true;
		w->InLimbo = false;
		w->IsInPlayfield = false;
		w->Location = CoordStruct{30 * 256 + 128, 20 * 256 + 128, 0}; // (30, 20): in
	}
	inside.IsInPlayfield = true;
	outside.Location = CoordStruct{5 * 256, 5 * 256, 0};
	foreign.Owner = enemy.get();
	limbo.InLimbo = true;
	dead.IsAlive = false;
	leaving.IsInPlayfield = true;
	leaving.Location = CoordStruct{20 * 256, 20 * 256, 0}; // 40 is not above 46
	TechnoClass * listed[7] = {&arriving, &inside, &outside, &foreign, &limbo, &dead, &leaving};
	{
		LentArray<TechnoClass *> lent(TechnoClass::Array, listed, 7);
		Map().SetVisibleRect(RectangleStruct{1, 3, 50, 20});
	}
	Check("playfield: the flags worked out anew", arriving.IsInPlayfield && inside.IsInPlayfield && !outside.IsInPlayfield
		&& foreign.IsInPlayfield && limbo.IsInPlayfield && dead.IsInPlayfield && !leaving.IsInPlayfield);
	Check("playfield: the player's newcomer is told (0, 0)", arriving.Seen == 1 && arriving.LastA == 0 && arriving.LastB == 0);
	Check("playfield: nobody else is told", inside.Seen == 0 && outside.Seen == 0 && foreign.Seen == 0 && limbo.Seen == 0
		&& dead.Seen == 0 && leaving.Seen == 0);
	// A multiplayer game: the player is CurrentPlayer.
	SessionClass::Instance.GameMode = 1;
	HouseClass::CurrentPlayer = player.get();
	arriving.IsInPlayfield = false;
	foreign.IsInPlayfield = false;
	{
		LentArray<TechnoClass *> lent(TechnoClass::Array, listed, 7);
		Map().SetVisibleRect(RectangleStruct{1, 3, 50, 20});
	}
	Check("playfield: in a multiplayer game the current player's", arriving.Seen == 2 && foreign.Seen == 0);
	HouseClass::CurrentPlayer = nullptr;
	for (Watcher * w : all) {
		w->Owner = nullptr;
	}

	SessionClass::Instance.GameMode = savedMode;
	Map().MapRect = savedMap;
	Map().VisibleRect = savedVisible;
	World::Forget();
}

// --- 0x586FC0 ---------------------------------------------------------------

// A tile file: the header and six picture pointers (the fifth missing).
struct TileFile
{
	IsoTileFile Header;
	IsoTileCellImage * Cells[6];
};

void TestNearestTileCell()
{
	world.Reset();
	static TileFile file;
	IsoTileCellImage * const picture = reinterpret_cast<IsoTileCellImage *>(static_cast<std::uintptr_t>(0x100));
	for (int i = 0; i < 6; ++i) {
		file.Cells[i] = i == 4 ? nullptr : picture;
	}
	static IsometricTileTypeClass tile;
	tile.CellsAcross = 3;
	tile.CellsDown = 2;
	tile.Image = reinterpret_cast<SHPStruct *>(&file);
	IsometricTileTypeClass * tiles[1] = {&tile};
	LentArray<IsometricTileTypeClass *> lent(IsometricTileTypeClass::Array, tiles, 1);

	// (6, 6) is place 4 of the tile (4 % 3 = 1 across, 4 / 3 = 1 down): the
	// tile starts at (5, 5); (6, 6) itself has no picture.
	world.At(6, 6).IsoTileTypeIndex = 0;
	world.At(6, 6).SubTileIndex = 4;
	CellStruct result{-1, -1};
	CellStruct const cell{6, 6};
	// Toward (9, 6): (7, 6) at 2 beats (7, 5) at sqrt 5.
	Check("tile: answers its buffer", Map().NearestTileCell(&result, cell, CellStruct{9, 6}) == &result);
	Check("tile: the nearest", At(result, 7, 6));
	Map().NearestTileCell(&result, cell, CellStruct{7, 4});
	Check("tile: toward (7, 4)", At(result, 7, 5));
	// Toward (6, 6) itself: it has no picture; of the three cells at 1 the
	// first, (6, 5), wins.
	Map().NearestTileCell(&result, cell, CellStruct{6, 6});
	Check("tile: the cell without a picture is skipped", At(result, 6, 5));
	// Toward (6, 7): (5, 6) and (7, 6) both at sqrt 2; the first listed.
	Map().NearestTileCell(&result, cell, CellStruct{6, 7});
	Check("tile: of equals the first", At(result, 5, 6));
	// Everything 10000 or more away: the zero cell.
	Map().NearestTileCell(&result, cell, CellStruct{12000, 0});
	Check("tile: too far, the zero cell", At(result, 0, 0));

	// Outside the usable area: (0, 0) (x + y not above 0) is passed over.
	world.At(1, 1).IsoTileTypeIndex = 0;
	world.At(1, 1).SubTileIndex = 4;
	Map().NearestTileCell(&result, CellStruct{1, 1}, CellStruct{0, 0});
	Check("tile: a cell outside the usable area is passed over", At(result, 1, 0));

	// No tile: the cell itself.
	world.At(6, 6).IsoTileTypeIndex = -1;
	Map().NearestTileCell(&result, cell, CellStruct{9, 6});
	Check("tile: no tile, the cell itself", At(result, 6, 6));
	// Off the map: InvalidCell's tile (none here) and its place noted.
	MapClass::InvalidCell.IsoTileTypeIndex = -1;
	Map().NearestTileCell(&result, CellStruct{-1, 300}, CellStruct{9, 6});
	Check("tile: off the map", At(result, -1, 300) && At(MapClass::InvalidCell.MapCoords, -1, 300));
	// A tile of no width: the executable divides by it (a fault); FIX
	// MapNearestTileNoWidth answers the zero cell.
	if constexpr (Fixes::Enabled) {
		world.At(6, 6).IsoTileTypeIndex = 0;
		tile.CellsAcross = 0;
		Map().NearestTileCell(&result, cell, CellStruct{9, 6});
		Check("tile: no width, the zero cell (fix)", At(result, 0, 0));
	}

	tile.Image = nullptr;
	MapClass::InvalidCell.IsoTileTypeIndex = 0;
	world.Reset();
}

// --- 0x56C020 ---------------------------------------------------------------

void TestRemoveCrate()
{
	world.Reset();
	World::Forget();
	int const savedMode = SessionClass::Instance.GameMode;

	// A multiplayer game: the crates' list.
	SessionClass::Instance.GameMode = 1;
	for (Crate & crate : Map().Crates) {
		crate.Location = CellStruct{0, 0};
	}
	Map().Crates[3].Location = CellStruct{6, 6};
	Map().Crates[5].Location = CellStruct{6, 6};
	Map().Crates[3].CrateTimer.StartTime = -1;
	Check("crate: none on (7, 6)", !Map().RemoveCrate(CellStruct{7, 6}));
	Check("crate: the zero cell is nowhere", !Map().RemoveCrate(CellStruct{0, 0}));
	Check("crate: the first on the cell is taken", Map().RemoveCrate(CellStruct{6, 6})
		&& At(Map().Crates[3].Location, 0, 0) && At(Map().Crates[5].Location, 6, 6));
	Check("crate: then the next", Map().RemoveCrate(CellStruct{6, 6}) && At(Map().Crates[5].Location, 0, 0));
	Check("crate: then none", !Map().RemoveCrate(CellStruct{6, 6}));

	// A campaign: the cell's overlay.
	SessionClass::Instance.GameMode = 0;
	OverlayTypeClass plain;
	OverlayTypeClass crate;
	crate.Crate = true;
	OverlayTypeClass * overlays[2] = {&plain, &crate};
	LentArray<OverlayTypeClass *> lent(OverlayTypeClass::Array, overlays, 2);
	Check("crate: no overlay", !Map().RemoveCrate(CellStruct{6, 6}));
	world.At(6, 6).OverlayTypeIndex = 0;
	world.At(6, 6).OverlayData = 7;
	Check("crate: an overlay that is no crate", !Map().RemoveCrate(CellStruct{6, 6})
		&& world.At(6, 6).OverlayTypeIndex == 0 && World::DirtyCount() == 0);
	world.At(6, 6).OverlayTypeIndex = 1;
	RectangleStruct shape;
	world.At(6, 6).ShapeRect(&shape);
	RectangleStruct containing;
	world.At(6, 6).GetContainingRect(&containing);
	RectangleStruct both;
	Drawing::Union(&both, containing, shape);
	Check("crate: a crate overlay goes", Map().RemoveCrate(CellStruct{6, 6}) && world.At(6, 6).OverlayTypeIndex == -1
		&& world.At(6, 6).OverlayData == 0);
	Check("crate: its picture redrawn", World::DirtyCount() == 1
		&& Same(World::Dirty(0), both.X, both.Y - DSurface::ViewBounds.Y, both.Width, both.Height));
	// Off the map: InvalidCell's overlay (none).
	MapClass::InvalidCell.OverlayTypeIndex = -1;
	Check("crate: off the map", !Map().RemoveCrate(CellStruct{-3, 2}) && At(MapClass::InvalidCell.MapCoords, -3, 2));

	SessionClass::Instance.GameMode = savedMode;
	World::Forget();
	world.Reset();
}

// --- 0x580B20, 0x580B70 -----------------------------------------------------

void TestOverlayRanges()
{
	world.Reset();
	CellStruct const cell{6, 6};
	int const values[8] = {73, 74, 101, 102, 204, 205, 232, 233};
	bool const low[8] = {false, true, true, false, false, false, false, false};
	bool const high[8] = {false, false, false, false, false, true, true, false};
	bool ok = true;
	for (int i = 0; i < 8; ++i) {
		world.At(6, 6).OverlayTypeIndex = values[i];
		ok = ok && MapClass::IsOverlay74To101(cell) == low[i] && MapClass::IsOverlay205To232(cell) == high[i];
	}
	Check("overlay ranges: 74..101 and 205..232", ok);
	world.At(6, 6).OverlayTypeIndex = -1;
	Check("overlay ranges: none", !MapClass::IsOverlay74To101(cell) && !MapClass::IsOverlay205To232(cell));
	MapClass::InvalidCell.OverlayTypeIndex = 80;
	Check("overlay ranges: off the map, InvalidCell's", MapClass::IsOverlay74To101(CellStruct{-2, 3})
		&& At(MapClass::InvalidCell.MapCoords, -2, 3));
	MapClass::InvalidCell.OverlayTypeIndex = 210;
	Check("overlay ranges: InvalidCell's, the second range", MapClass::IsOverlay205To232(CellStruct{-2, 4}));
	MapClass::InvalidCell.OverlayTypeIndex = -1;
}

// --- 0x586720 ---------------------------------------------------------------

// The cells the map's cell walk visits on the test map (as in
// w11m_map_test.cpp): 4 < x + y <= 28 and x and y less than 4 apart.
bool Walked(int x, int y)
{
	return x + y > 4 && x + y <= 28 && x - y < 4 && y - x < 4;
}

void TestCleanFog()
{
	world.Reset();
	unsigned const fogged = static_cast<unsigned>(CellFlag::Fogged);
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).Flags = fogged | 0x1u;
		}
	}
	Map().CleanFogEverywhere();
	bool ok = true;
	int cleaned = 0;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			// Level 0 everywhere: each walked cell cleans itself (its six
			// cells down the screen want levels 1 and up).
			unsigned const want = Walked(x, y) ? 0x1u : (fogged | 0x1u);
			ok = ok && world.At(x, y).Flags == want;
			cleaned += Walked(x, y) ? 1 : 0;
		}
	}
	Check("clean fog: every walked cell, no other", ok && cleaned == 84);
	world.Reset();
}

// --- 0x582D30 ---------------------------------------------------------------

int Total(HashTable<unsigned, SubzoneConnectionStruct> const * table)
{
	int total = 0;
	for (int i = 0; i < table->BucketCount; ++i) {
		total += table->Buckets[i].Count;
	}
	return total;
}

void Empty(HashTable<unsigned, SubzoneConnectionStruct> * table)
{
	for (int i = 0; i < table->BucketCount; ++i) {
		table->Buckets[i].Clear();
	}
}

void TestLinkAll()
{
	world.Reset();
	HashTable<unsigned, SubzoneConnectionStruct> * const table = Map().unknown_80[0];
	// A bridge on tile 3 of the set from (5, 5) to (9, 5).
	int const savedSet = IsometricTileTypeClass::BridgeSet;
	IsometricTileTypeClass::BridgeSet = 100;
	world.At(5, 5).IsoTileTypeIndex = 103;
	ZoneConnectionClass bridge{};
	bridge.FromMapCoords = CellStruct{5, 5};
	bridge.ToMapCoords = CellStruct{9, 5};
	Empty(table);
	Map().LinkSubzonesAcross(&bridge, 0);
	int const model = Total(table);
	Check("link all: the model links something", model > 0);
	Empty(table);

	Map().ZoneConnections.Clear();
	bridge.unknown_bool_08 = false;
	Map().ZoneConnections.AddItem(bridge);
	Map().LinkAllConnections(0);
	Check("link all: a connection without the flag, nothing", Total(table) == 0);
	Map().ZoneConnections.Items[0].unknown_bool_08 = true;
	Map().LinkAllConnections(0);
	Check("link all: a flagged one is linked", Total(table) == model);
	Map().ZoneConnections.Clear();
	Empty(table);
	Map().LinkAllConnections(0);
	Check("link all: none", Total(table) == 0);

	IsometricTileTypeClass::BridgeSet = savedSet;
	world.Reset();
}

// --- 0x588990 ---------------------------------------------------------------

void TestLowestLevel()
{
	world.Reset();
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).Level = 3;
		}
	}
	world.At(9, 4).Level = 2;
	Map().LowestLevel = 13;
	Check("lowest: worked out", Map().LowestCellLevel() == 2 && Map().LowestLevel == 2);
	// Below 13 it is answered as it is.
	world.At(9, 4).Level = 1;
	Check("lowest: kept", Map().LowestCellLevel() == 2);
	Map().LowestLevel = 5;
	Check("lowest: any kept value", Map().LowestCellLevel() == 5);
	// A level below 0 makes it 0.
	Map().LowestLevel = 20;
	world.At(2, 7).Level = -2;
	Check("lowest: not below 0", Map().LowestCellLevel() == 0);
	Map().LowestLevel = 13;
	world.Reset();
}

// --- 0x586BF0 ---------------------------------------------------------------

void TestBridgeBodies()
{
	world.Reset();
	unsigned const body = static_cast<unsigned>(CellFlag::BridgeBody);
	unsigned const dir = static_cast<unsigned>(CellFlag::BridgeDir);
	unsigned const head = static_cast<unsigned>(CellFlag::BridgeHead);
	world.At(4, 5).Flags = dir | 0x1u; // loses BridgeDir
	world.At(5, 6).Flags = head;       // its row is left alone
	Map().ZoneConnections.Clear();
	// Along Y, (5, 4) to (5, 8): (5, 5), (5, 6) and (5, 7) are walked (step
	// 4, south-west on screen), each marking x 3..6 of its row.
	Map().ZoneConnections.AddItem(ZoneConnectionClass{CellStruct{5, 4}, CellStruct{5, 8}, false, nullptr});
	// Along X, (9, 12) to (6, 12): (8, 12) and (7, 12) walked (step 6),
	// each marking y 10..13 of its column.
	Map().ZoneConnections.AddItem(ZoneConnectionClass{CellStruct{9, 12}, CellStruct{6, 12}, false, nullptr});
	// Flagged, or with a cell: passed over.
	Map().ZoneConnections.AddItem(ZoneConnectionClass{CellStruct{10, 2}, CellStruct{10, 5}, true, nullptr});
	Map().ZoneConnections.AddItem(ZoneConnectionClass{CellStruct{11, 2}, CellStruct{11, 5}, false, &world.At(0, 0)});
	Map().MarkBridgeBodies();
	bool ok = true;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			unsigned want = 0;
			if (x == 4 && y == 5) {
				want = 0x1u;
			}
			if (x == 5 && y == 6) {
				want = head;
			}
			if ((y == 5 || y == 7) && x >= 3 && x <= 6) {
				want = (want & ~dir) | body;
			}
			if ((x == 7 || x == 8) && y >= 10 && y <= 13) {
				want |= body | dir;
			}
			if (world.At(x, y).Flags != want) {
				ok = false;
				std::printf("bridge bodies: (%d, %d) %x, wanted %x\n", x, y, world.At(x, y).Flags, want);
			}
		}
	}
	Check("bridge bodies: the rows and columns across the walks", ok);
	Map().ZoneConnections.Clear();
	world.Reset();
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	TestUnshroud();
	TestVisibleRect();
	TestNearestTileCell();
	TestRemoveCrate();
	TestOverlayRanges();
	TestCleanFog();
	TestLinkAll();
	TestLowestLevel();
	TestBridgeBodies();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
