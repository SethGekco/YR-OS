// MapClass: the shroud, the whole-map passes of the map actions and the
// ends of a low bridge (wave 11b, middle range).
// VERIFIES 0x567F70 (MapClass::ReshroudArea (?))
// VERIFIES 0x577C90 (MapClass::ReshroudMap (?))
// VERIFIES 0x578100 (MapClass::ApplyReshroud (?))
// VERIFIES 0x578710 (MapClass::ZoneIteratorNext (?))
// VERIFIES 0x57B790 (MapClass::ReduceTiberiumAround (?))
// VERIFIES 0x581F50 (MapClass::RebuildAllSubzones (?))
// VERIFIES 0x586AC0 (MapClass::PickEdgeCell (?))
// VERIFIES 0x588AC0 (MapClass::ClearAllSmudges (?))
// VERIFIES 0x5835D0 (MapClass::NearerBridgeEnd (?))
// VERIFIES 0x583180 (MapClass::BridgeExitFor (?))
// VERIFIES 0x583820 (MapClass::BridgeEndInZone (?))
//
// Expected values by hand from the pseudocode and the disassembly, except
// where a test says it uses a small Python model: the zone walk
// (ZoneIteratorReset + ZoneIteratorNext), the edge cell (PickEdgeCell) and the cell walk's coverage of
// the 16 x 16 test map (CellIteratorNext). Converted callees the functions
// use (TacticalClass::AdjustForZ and GetOcclusion, CellClass::ReduceTiberium,
// MapClass::RebuildSubzones) are separately verified.
#include "alpha2_rail.h"
#include "w10a_world.h"

#include "astar/astarclass.h"
#include "display/displayclass.h"
#include "game/initialvalues.h"
#include "housetype/housetypeclass.h"
#include "smudge/smudgetypeclass.h"
#include "types/tiberiumclass.h"

#include <utility>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

MapClass & Map() { return MapClass::Instance; }

bool At(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

unsigned const MappedNoFog = static_cast<unsigned>(AltCellFlag::Mapped) | static_cast<unsigned>(AltCellFlag::NoFog);

// The cells the map's cell walk visits on the test map, up to the first
// cell outside the 16 x 16 storage (null, the end): every cell with
// 4 < x + y <= 28 and x and y less than 4 apart (from a Python model of
// CellIteratorReset / CellIteratorNext: 84 cells).
bool Walked(int x, int y)
{
	return x + y > 4 && x + y <= 28 && x - y < 4 && y - x < 4;
}

// --- 0x567F70 ---------------------------------------------------------------

void TestReshroudArea()
{
	world.Reset();
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).ShroudCounter = 0;
			world.At(x, y).AltFlags = MappedNoFog | 0x1u;
		}
	}
	// A gap generator still covers (7, 6): it is left alone.
	world.At(7, 6).ShroudCounter = 2;
	CoordStruct const centre{6 * 256 + 128, 6 * 256 + 128, 0};
	Map().ReshroudArea(&centre, 1);
	// Radius 1: the offsets with dx^2 + dy^2 < 4, the 3 x 3 block.
	int covered = 0;
	bool ok = true;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			CellClass const & cell = world.At(x, y);
			bool const inside = x >= 5 && x <= 7 && y >= 5 && y <= 7 && !(x == 7 && y == 6);
			if (inside) {
				++covered;
				ok = ok && cell.ShroudCounter == 1 && cell.AltFlags == 0x1u;
			} else if (!(x == 7 && y == 6)) {
				ok = ok && cell.ShroudCounter == 0 && cell.AltFlags == (MappedNoFog | 0x1u);
			}
		}
	}
	Check("reshroud area: the 3 x 3 block is covered, Mapped and NoFog cleared", ok && covered == 8);
	Check("reshroud area: a cell a gap generator covers is left alone",
		world.At(7, 6).ShroudCounter == 2 && world.At(7, 6).AltFlags == (MappedNoFog | 0x1u));
	// Two cells straight out is outside radius 1 (4 is not below 4).
	Check("reshroud area: (8, 6) is outside", world.At(8, 6).ShroudCounter == 0);

	// A raised position moves back by its rise on screen: with 0.125
	// pixels a lepton, 480 leptons rise 60 pixels (+0.5, truncated), and
	// 60 / -30 = -2 cells in X and in Y. Radius 0: only the cell itself
	// (dx^2 + dy^2 < 1).
	double const savedFactor = TacticalClass::HeightToPixelFactor;
	TacticalClass::HeightToPixelFactor = 0.125;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).ShroudCounter = 0;
		}
	}
	CoordStruct const high{9 * 256 + 128, 8 * 256 + 128, 480};
	Map().ReshroudArea(&high, 0);
	TacticalClass::HeightToPixelFactor = savedFactor;
	int count = 0;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			count += world.At(x, y).ShroudCounter != 0 ? 1 : 0;
		}
	}
	Check("reshroud area: a raised position is moved back two cells", count == 1 && world.At(7, 6).ShroudCounter == 1);
}

// --- 0x577C90 ---------------------------------------------------------------

void TestReshroudMap()
{
	world.Reset();
	HouseTypeClass country;
	HouseClass player;
	HouseClass other;
	player.Type = &country;
	other.Type = &country;
	player.ArrayIndex = 0;
	other.ArrayIndex = 1;
	HouseClass * items[2] = {&player, &other};
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = items;
	HouseClass::ArrayCount = 2;
	HouseClass::CurrentPlayer = &player;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			CellClass & cell = world.At(x, y);
			cell.ShroudCounter = -1;
			cell.GapsCoveringThisCell = 0;
			cell.AltFlags = MappedNoFog | 0x1u;
			cell.Flags = static_cast<unsigned>(CellFlag::CenterRevealed) | static_cast<unsigned>(CellFlag::EdgeRevealed) | 0x40u;
		}
	}
	// One cell under a gap generator's ceiling of 2.
	world.At(6, 6).GapsCoveringThisCell = 2;

	// Another house: only its MapIsClear goes.
	other.MapIsClear = true;
	player.MapIsClear = true;
	player.Visionary = 1;
	Map().ReshroudMap(&other);
	Check("reshroud map: another house loses MapIsClear only", !other.MapIsClear && player.MapIsClear
		&& player.Visionary == 1 && world.At(6, 6).AltFlags == (MappedNoFog | 0x1u) && world.At(6, 6).ShroudCounter == -1);

	// The player: every walked cell is covered once more and loses Mapped,
	// NoFog and the two revealed flags; the player stops being Visionary.
	Map().ReshroudMap(&player);
	bool ok = true;
	int walked = 0;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			CellClass const & cell = world.At(x, y);
			if (!Walked(x, y)) {
				ok = ok && cell.ShroudCounter == -1 && cell.AltFlags == (MappedNoFog | 0x1u);
				continue;
			}
			++walked;
			if (x == 6 && y == 6) {
				continue;
			}
			// -1 becomes 0, plus one, held to the ceiling of 0.
			ok = ok && cell.ShroudCounter == 0 && cell.AltFlags == 0x1u && cell.Flags == 0x40u;
		}
	}
	Check("reshroud map: the walked cells are covered, the others not", ok && walked == 84);
	CellClass const & gap = world.At(6, 6);
	Check("reshroud map: a cell under a generator counts 1 and is flagged to shroud",
		gap.ShroudCounter == 1 && gap.AltFlags == 0x1u
			&& gap.Flags == (static_cast<unsigned>(CellFlag::FlagToShroud) | 0x40u));
	Check("reshroud map: the player is no Visionary and keeps MapIsClear", player.Visionary == 0 && !player.MapIsClear);

	HouseClass::CurrentPlayer = nullptr;
	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
}

// --- 0x578100 ---------------------------------------------------------------

void TestApplyReshroud()
{
	world.Reset();
	HouseClass player;
	HouseClass::CurrentPlayer = &player;
	// Every cell seen without fog: its picture is the plain -1 already.
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			CellClass & cell = world.At(x, y);
			cell.AltFlags = static_cast<unsigned>(AltCellFlag::NoFog);
			cell.Flags = 0;
			cell.Visibility = -1;
			cell.VisibilityChanged = false;
		}
	}
	// (6, 6) is flagged to be shrouded again.
	CellClass & flagged = world.At(6, 6);
	flagged.AltFlags = MappedNoFog | 0x1u;
	flagged.Flags = static_cast<unsigned>(CellFlag::FlagToShroud) | static_cast<unsigned>(CellFlag::CenterRevealed)
		| static_cast<unsigned>(CellFlag::EdgeRevealed) | 0x40u;
	// (9, 9) shows a stale picture.
	world.At(9, 9).Visibility = 5;
	Map().ApplyReshroud();
	Check("apply reshroud: the flagged cell loses Mapped, NoFog and the three flags",
		flagged.AltFlags == 0x1u && flagged.Flags == 0x40u && flagged.VisibilityChanged);
	// Nothing of the shroud left: completely covered (-2).
	Check("apply reshroud: the flagged cell's picture is the covered one", flagged.Visibility == -2);
	Check("apply reshroud: a stale picture is replaced", world.At(9, 9).Visibility == -1 && world.At(9, 9).VisibilityChanged);
	Check("apply reshroud: an unchanged cell is left alone", world.At(7, 7).Visibility == -1 && !world.At(7, 7).VisibilityChanged);
	// Every walked cell ends with the picture the view answers for it.
	bool ok = true;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			if (Walked(x, y)) {
				CellStruct const at{static_cast<short>(x), static_cast<short>(y)};
				ok = ok && world.At(x, y).Visibility == TacticalClass::Instance->GetOcclusion(at, false);
			}
		}
	}
	Check("apply reshroud: every walked cell has the view's picture", ok);
	HouseClass::CurrentPlayer = nullptr;
}

// --- 0x578710 ---------------------------------------------------------------

void TestZoneIterator()
{
	world.Reset();
	RectangleStruct const saved = Map().VisibleRect;
	Map().VisibleRect = RectangleStruct{0, 0, 3, 2};
	Map().ZoneIteratorReset();
	std::vector<std::pair<int, int>> got;
	for (CellClass * cell = Map().ZoneIteratorNext(); cell != nullptr && got.size() < 40; cell = Map().ZoneIteratorNext()) {
		int const x = cell->MapCoords.X;
		int const y = cell->MapCoords.Y;
		Check("zone walk: the map's own cell", x >= 0 && x < World::Side && y >= 0 && y < World::Side && cell == &world.At(x, y));
		got.emplace_back(cell->MapCoords.X, cell->MapCoords.Y);
	}
	// From the Python model of 0x578850 and 0x578710 (with 0x578460).
	std::vector<std::pair<int, int>> const expected = {
		{1, 4}, {2, 3}, {3, 2}, {2, 4}, {3, 3}, {2, 5}, {3, 4}, {4, 3},
		{3, 5}, {4, 4}, {3, 6}, {4, 5}, {5, 4}, {4, 6}, {5, 5},
	};
	Check("zone walk: the usable cells diagonal by diagonal, then null", got == expected);
	Check("zone walk: null again at the end", Map().ZoneIteratorNext() == nullptr);
	Map().VisibleRect = saved;
}

// --- 0x57B790 ---------------------------------------------------------------

void TestReduceTiberiumAround()
{
	world.Reset();
	static OverlayTypeClass overlays[5];
	static OverlayTypeClass * overlayItems[5];
	for (int i = 0; i < 5; ++i) {
		overlays[i].ArrayIndex = i;
		overlayItems[i] = &overlays[i];
	}
	overlays[4].Tiberium = true;
	LentArray<OverlayTypeClass *> lent(OverlayTypeClass::Array, overlayItems, 5);
	static TiberiumClass ore;
	ore.ArrayIndex = 0;
	ore.Image = &overlays[4];
	ore.NumImages = 1;
	TiberiumClass * oreItems[1] = {&ore};
	TiberiumClass ** const savedOre = TiberiumClass::Array.Items;
	int const savedOreCount = TiberiumClass::Array.Count;
	TiberiumClass::Array.Items = oreItems;
	TiberiumClass::Array.Count = 1;

	for (int x = 5; x <= 7; ++x) {
		world.At(x, 6).OverlayTypeIndex = 4;
		world.At(x, 6).OverlayData = 200;
	}
	CellStruct const cell{6, 6};
	Map().ReduceTiberiumAround(&cell);
	// Quirk kept: the given cell loses one step for every offset within
	// five cells (truncated root of dx^2 + dy^2 at most 5: 109 offsets of
	// the 11 x 11 square), the cells around nothing.
	CheckIs("reduce around: the cell itself loses 109 steps", world.At(6, 6).OverlayData, 200 - 109);
	Check("reduce around: the neighbours keep theirs", world.At(5, 6).OverlayData == 200 && world.At(7, 6).OverlayData == 200);

	TiberiumClass::Array.Items = savedOre;
	TiberiumClass::Array.Count = savedOreCount;
	world.Reset();
}

// --- 0x581F50 ---------------------------------------------------------------

void TestRebuildAllSubzones()
{
	world.Reset();
	// What each level holds numbered afresh (World::Reset numbers on top
	// of what is there).
	int counts[3];
	for (int level = 0; level < 3; ++level) {
		Map().SubzoneTracking[level].Clear();
		Map().RebuildSubzones(level);
		counts[level] = Map().SubzoneTracking[level].Count;
	}
	// A stale entry on level 1 and a dirty cost table.
	SubzoneTrackingStruct stale;
	Map().SubzoneTracking[1].AddItem(stale);
	AStarClass & astar = AStarClass::Instance;
	delete[] astar.GCostArray[0];
	astar.GCostArray[0] = new float[4]{5.0f, 5.0f, 5.0f, 5.0f};
	Map().RebuildAllSubzones();
	bool same = true;
	for (int level = 0; level < 3; ++level) {
		same = same && Map().SubzoneTracking[level].Count == counts[level];
	}
	Check("rebuild all subzones: each level emptied and numbered afresh", same);
	Check("rebuild all subzones: the path finder's tables made again, zeroed",
		Map().unknown_74 > 0 && astar.GCostArray[0] != nullptr && astar.GCostArray[0][0] == 0.0f
			&& astar.LevelVisitedMarkers[2] != nullptr);
}

// --- 0x586AC0 ---------------------------------------------------------------

void TestPickEdgeCell()
{
	world.Reset();
	// From a Python model of the pseudocode, on the test map's MapRect
	// width 4 and VisibleRect {-10, -2, 30, 30}.
	struct Case
	{
		CellStruct Cell;
		bool Inside;
		CellStruct Expected;
	};
	Case const cases[] = {
		{{5, 5}, false, {-7, 17}}, {{5, 5}, true, {-6, 16}},
		{{3, 20}, false, {7, 25}}, {{3, 20}, true, {7, 24}},
		{{20, 3}, false, {30, -7}}, {{20, 3}, true, {29, -6}},
		{{12, 13}, false, {1, 24}}, {{12, 13}, true, {2, 23}},
		{{1, 1}, false, {-11, 13}}, {{1, 1}, true, {-10, 12}},
	};
	bool ok = true;
	for (Case const & each : cases) {
		CellStruct result{99, 99};
		CellStruct * const answer = Map().PickEdgeCell(&result, &each.Cell, each.Inside);
		ok = ok && answer == &result && result.X == each.Expected.X && result.Y == each.Expected.Y;
	}
	Check("edge cell: the nearer coordinate moved to its edge (one in with inside)", ok);
}

// --- 0x588AC0 ---------------------------------------------------------------

void TestClearAllSmudges()
{
	world.Reset();
	static SmudgeTypeClass square;
	static SmudgeTypeClass single;
	square.Width = 2;
	square.Height = 2;
	single.Width = 1;
	single.Height = 1;
	SmudgeTypeClass * items[2] = {&square, &single};
	LentArray<SmudgeTypeClass *> lent(SmudgeTypeClass::Array, items, 2);
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).SmudgeTypeIndex = -1;
			world.At(x, y).SmudgeData = 0;
		}
	}
	// A whole 2 x 2 smudge at (6, 6).
	for (int piece = 0; piece < 4; ++piece) {
		CellClass & cell = world.At(6 + piece % 2, 6 + piece / 2);
		cell.SmudgeTypeIndex = 0;
		cell.SmudgeData = static_cast<unsigned char>(piece);
	}
	// Only the last piece of another one at (10, 10): its origin is
	// (9, 9), and the single smudge at (9, 10) lies inside its square.
	world.At(10, 10).SmudgeTypeIndex = 0;
	world.At(10, 10).SmudgeData = 3;
	world.At(9, 10).SmudgeTypeIndex = 1;
	// A single smudge far away.
	world.At(4, 4).SmudgeTypeIndex = 1;
	Map().ClearAllSmudges();
	bool ok = true;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			ok = ok && world.At(x, y).SmudgeTypeIndex == -1;
		}
	}
	Check("clear smudges: every smudge cell is cleared", ok);
	Check("clear smudges: SmudgeData is left", world.At(7, 7).SmudgeData == 3 && world.At(10, 10).SmudgeData == 3);
	world.At(4, 4).SmudgeData = 0;
}

// --- 0x5835D0, 0x583180, 0x583820 ------------------------------------------

// A bridge along X on row 7: heads (6, 7) to (8, 7) (flag 0x800), its ends
// the bridge tiles (5, 7) and (9, 7) on clear land.
struct Bridge
{
	explicit Bridge(int row = 7)
	{
		SavedSet = IsometricTileTypeClass::BridgeSet;
		IsometricTileTypeClass::BridgeSet = 100;
		for (int r = 7; r <= row; ++r) {
			for (int x = 6; x <= 8; ++x) {
				world.At(x, r).Flags = static_cast<unsigned>(CellFlag::BridgeHead) | 0x800u;
			}
			world.At(5, r).IsoTileTypeIndex = 100;
			world.At(9, r).IsoTileTypeIndex = 105;
		}
	}
	~Bridge()
	{
		IsometricTileTypeClass::BridgeSet = SavedSet;
		Map().ZoneConnections.Clear();
		world.Reset();
	}
	int SavedSet;
};

void TestNearerBridgeEnd()
{
	world.Reset();
	Bridge bridge;
	CellStruct result{99, 99};
	CellStruct const start{7, 7};
	CellStruct const east{10, 7};
	CellStruct const west{4, 7};
	Check("nearer end: from the east, the east end", Map().NearerBridgeEnd(&result, &start, &east) == &result && At(result, 9, 7));
	Map().NearerBridgeEnd(&result, &start, &west);
	Check("nearer end: from the west, the west end", At(result, 5, 7));
	Map().NearerBridgeEnd(&result, &start, &start);
	Check("nearer end: as near both ways, the first (east) end", At(result, 9, 7));
	CellStruct const off{3, 3};
	Map().NearerBridgeEnd(&result, &off, &east);
	Check("nearer end: a cell off the bridge answers itself", At(result, 3, 3));
	// A wood bridge tile ends it too; rock land does not.
	world.At(9, 7).IsoTileTypeIndex = 0xFFFF;
	int const savedWood = IsometricTileTypeClass::WoodBridgeSet;
	IsometricTileTypeClass::WoodBridgeSet = 200;
	world.At(9, 7).IsoTileTypeIndex = 210;
	Map().NearerBridgeEnd(&result, &start, &east);
	Check("nearer end: a wood bridge tile is an end", At(result, 9, 7));
	world.At(9, 7).Land = LandType::Rock;
	Map().NearerBridgeEnd(&result, &start, &east);
	Check("nearer end: rock land is no end, the other one is answered", At(result, 5, 7));
	world.At(9, 7).Land = LandType::Clear;
	IsometricTileTypeClass::WoodBridgeSet = savedWood;
	// Library Alpha 2 (RockPatch 1.05, TrainBridgeSet): a tile of the rail
	// set (here at 300) ends it too; rock land does not.
	world.At(9, 7).IsoTileTypeIndex = 310;
	Map().NearerBridgeEnd(&result, &start, &east);
	Check("nearer end: a rail tile without the library is no end", At(result, 5, 7));
	Alpha2Rail::Choose(300);
	Map().NearerBridgeEnd(&result, &start, &east);
	Check("nearer end alpha2: a rail tile is an end", At(result, 9, 7));
	world.At(9, 7).Land = LandType::Rock;
	Map().NearerBridgeEnd(&result, &start, &east);
	Check("nearer end alpha2: rock land under it is no end", At(result, 5, 7));
	world.At(9, 7).Land = LandType::Clear;
	Library::Clear();
	world.At(9, 7).IsoTileTypeIndex = 105;
	// The east end outside the usable area (x - y below 2 there): the
	// west one, however far.
	RectangleStruct const saved = Map().VisibleRect;
	Map().VisibleRect.Width = 13;
	Map().NearerBridgeEnd(&result, &start, &east);
	Check("nearer end: an end outside the usable area is not used", At(result, 5, 7));
	Map().VisibleRect = saved;
	// No end at all: the "no cell" value (0, 0).
	world.At(5, 7).IsoTileTypeIndex = 0xFFFF;
	world.At(9, 7).IsoTileTypeIndex = 0xFFFF;
	result = CellStruct{99, 99};
	Map().NearerBridgeEnd(&result, &start, &east);
	Check("nearer end: no end, no cell", At(result, InitialValues::g_abd480, InitialValues::g_abd482));
}

void TestBridgeEndInZone()
{
	world.Reset();
	Bridge bridge;
	// The six candidates in order: (9, 7), (9, 8), (9, 6), (5, 7), (5, 8),
	// (5, 6) (the first end, then a step to each side of the bridge).
	CellStruct const candidates[6] = {{9, 7}, {9, 8}, {9, 6}, {5, 7}, {5, 8}, {5, 6}};
	for (CellStruct const & c : candidates) {
		world.SubEntry(c.X, c.Y).word_0[1] = 7;
	}
	world.SubEntry(5, 8).word_0[1] = 42;
	world.SubEntry(9, 6).word_0[3] = 42;
	CellStruct result{99, 99};
	CellStruct const start{7, 7};
	Check("end in zone: the first candidate in the zone", Map().BridgeEndInZone(&result, &start, 1, 42) == &result
		&& At(result, 5, 8));
	Map().BridgeEndInZone(&result, &start, 1, 7);
	Check("end in zone: the first end itself first", At(result, 9, 7));
	Map().BridgeEndInZone(&result, &start, 3, 42);
	Check("end in zone: another word of the entry", At(result, 9, 6));
	Map().BridgeEndInZone(&result, &start, 1, 99);
	Check("end in zone: none in the zone, no cell", At(result, InitialValues::g_abd480, InitialValues::g_abd482));
	CellStruct const off{3, 3};
	Map().BridgeEndInZone(&result, &off, 1, 99);
	Check("end in zone: a cell off the bridge answers itself", At(result, 3, 3));
}

void TestBridgeExitFor()
{
	world.Reset();
	Bridge bridge(8);
	CellStruct result{99, 99};
	// Not on the bridge, or not a head: the cell itself.
	Check("bridge exit: not on the bridge", Map().BridgeExitFor(&result, &world.At(7, 7), false) == &result
		&& At(result, 7, 7));
	Map().BridgeExitFor(&result, &world.At(3, 3), true);
	Check("bridge exit: not a bridge head", At(result, 3, 3));
	// No connection: the nearer end from the cell itself (both as near:
	// the first, east).
	Map().ZoneConnections.Clear();
	Map().BridgeExitFor(&result, &world.At(7, 7), true);
	Check("bridge exit: no connection, the nearer end", At(result, 9, 7));
	// A connection from (5, 7) to (9, 7) found within 2 rows; the cell's
	// lane is its row's offset from the From cell.
	Map().ZoneConnections.AddItem(ZoneConnectionClass(CellStruct{5, 7}, CellStruct{9, 7}, false, nullptr));
	Map().BridgeExitFor(&result, &world.At(7, 7), true);
	Check("bridge exit: walked east to a bridge end, the To cell", At(result, 9, 7));
	Map().BridgeExitFor(&result, &world.At(7, 8), true);
	Check("bridge exit: the lane one row down", At(result, 9, 8));
	world.At(9, 7).Land = LandType::Rock;
	Map().BridgeExitFor(&result, &world.At(7, 7), true);
	Check("bridge exit: no end past the heads, the From cell", At(result, 5, 7));
	world.At(9, 7).Land = LandType::Clear;
	// The flag: the nearer of From and To; From only when strictly nearer.
	Map().ZoneConnections.Items[0].unknown_bool_08 = true;
	Map().BridgeExitFor(&result, &world.At(7, 7), true);
	Check("bridge exit: flagged, as near both ways, To", At(result, 9, 7));
	Map().BridgeExitFor(&result, &world.At(6, 7), true);
	Check("bridge exit: flagged, From nearer", At(result, 5, 7));
	Map().BridgeExitFor(&result, &world.At(6, 8), true);
	Check("bridge exit: flagged, the lane's From", At(result, 5, 8));
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	TestReshroudArea();
	TestReshroudMap();
	TestApplyReshroud();
	TestZoneIterator();
	TestReduceTiberiumAround();
	TestRebuildAllSubzones();
	TestPickEdgeCell();
	TestClearAllSmudges();
	TestNearerBridgeEnd();
	TestBridgeEndInZone();
	TestBridgeExitFor();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
