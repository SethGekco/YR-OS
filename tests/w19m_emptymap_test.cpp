// MapClass::CreateEmptyMap (wave 19b, middle range), on the wave 10a world
// with a cell table of the test's own (the function deletes and makes
// cells): a 3 x 3 map made over a 2 x 2 one with `reuse` set, then that
// map moved into a 4 x 3 one with `reuse` unset, then the path finder's
// tables made on both paths over a blank 8 x 8 map ((8 + 1 + 8)^2 = 289
// entries).
//
// Expected values from a small Python model of the disassembly (the walk,
// 0x578290 as converted; the diamond test; the copies out and back; the
// edge band's four conditions; the final deletions), worked by hand where
// noted:
//  - 3 x 3: the diamond holds 15 cells, made in the order (3, 1), (2, 2),
//    (3, 2), ... (the cell (2, 2) second: its new id 1002); the ids 1001 to
//    1015, then 1016 for InvalidCell; (1, 1) lies outside the 2 x 2 map's
//    diamond, so it takes the level and stays (nothing is deleted on the
//    reuse path); MapCoordBounds {1, 1, 5, 5}; MapWidth 3, MapLimit 9;
//  - 4 x 3 from {1, 0, 4, 3}: both walks start at (1, Width): the difference
//    is (1 - 1 - (1 + 0), 4 - 3 - (0 - 1)) = (-1, 2), in leptons (-256,
//    512, 0); the old walk's 15 copies land on (1, 4) .. (4, 6) (nine
//    cells) or, off the new cells, on InvalidCell; the edge band's last
//    condition is x - y > 4 - 1 + (3 - 1 - 4) * 2 = -1, so the twelve cells
//    of the new walk with x >= y are made anew in walk order (3, 2), (4, 1),
//    (3, 3), (4, 2), (4, 3), (5, 2), (4, 4), (5, 3), (5, 4), (6, 3), (5, 5),
//    (6, 4) (ids 2022 to 2033 after the 21 of the diamond, 2034 for
//    InvalidCell); the 21 cells of the diamond are left, (1, 1), (2, 2),
//    (3, 1) and (1, 3) deleted; MapWidth 4, MapLimit 10; bounds {1, 1, 6,
//    6};
//  - the bridges (by hand): the owner cell copied to (3, 5) without
//    BridgeDir lays a bridge (overlay 24) in direction 2: frame 9, the
//    flags 0x80 | 0x100 | 0x200 | 0x1000 | 0x10000, the cells east (4, 5)
//    and (5, 5) and west (2, 5) owned by it; the one copied to (2, 3) with
//    BridgeDir (overlay 48, wooden) lays in direction 0: frame 0, the flags
//    with 0x800 as well, the cell south (2, 4) owned by it;
//  - the objects (by hand): a probe from (3, 2) moves to (2, 4), inside;
//    one from (3, 3) whose foundation reaches (2, 6) (y - x = 4, not below
//    the width) and one from (2, 4) to (1, 6) are taken off the map and
//    deleted; a gas particle system there is left alone.
// VERIFIES 0x565C10
// VERIFIES 0x588C10
#include "w10a_world.h"

#include "anim/animclass.h"
#include "house/houseclass.h"
#include "mapseed/rmgcells.h"
#include "object/pointerexpirednotification.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"
#include "runtime/fixes.h"
#include "tube/tubeclass.h"

#include <set>
#include <utility>
#include <vector>

namespace {

using W10a::Check;
using W10a::CheckIs;

// What a probe saw; kept outside it, as it may be deleted.
struct Seen
{
	std::vector<MarkType> Marks;
	int Limbos = 0;
	int InitAtLimbo = -1;
	int CellsAtDown = -1; // ValidMapCellCount when put back on the map
	bool BibAsked = true;
	int Deleted = 0;
};

CellStruct const OneCell[] = {{0, 0}, {0x7FFF, 0x7FFF}};
CellStruct const TwoDown[] = {{0, 0}, {0, 1}, {0x7FFF, 0x7FFF}};

class Probe : public FakeObject
{
public:
	Probe(Seen & seen, CellStruct const * foundation) : Out(seen), Foundation(foundation) {}
	~Probe() override { ++Out.Deleted; }
	bool Mark(MarkType mark) override
	{
		Out.Marks.push_back(mark);
		if (mark == MarkType::Down) {
			Out.CellsAtDown = MapClass::Instance.ValidMapCellCount;
		}
		return true;
	}
	bool Limbo() override
	{
		++Out.Limbos;
		Out.InitAtLimbo = Unsorted::ScenarioInit;
		return true;
	}
	CellStruct * GetFoundationData(bool includeBib) const override
	{
		Out.BibAsked = includeBib;
		return const_cast<CellStruct *>(Foundation);
	}

	Seen & Out;
	CellStruct const * Foundation;
};

// A particle system that only holds its fields.
class Gas : public Concrete<ParticleSystemClass>
{
public:
	void Update() override {}
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
};

std::vector<CellClass *> Table(0x40000, nullptr);

CellClass * At(int x, int y)
{
	return Table[static_cast<std::size_t>(y * 0x200 + x)];
}

CoordStruct Centre(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

bool Listed(AbstractClass const * object)
{
	DynamicVectorClass<AbstractClass *> const & list = PointerExpiredNotification::NotifyInvalid_A8E360.Array;
	for (int i = 0; i < list.Count; ++i) {
		if (list.Items[i] == object) {
			return true;
		}
	}
	return false;
}

// The cells in the table, exactly `expected`.
bool LiveCellsAre(std::set<std::pair<int, int>> const & expected)
{
	int count = 0;
	for (int i = 0; i < 0x40000; ++i) {
		if (Table[static_cast<std::size_t>(i)] == nullptr) {
			continue;
		}
		++count;
		if (expected.count({i % 0x200, i / 0x200}) == 0) {
			return false;
		}
	}
	return count == static_cast<int>(expected.size());
}

bool PlacedRight(std::set<std::pair<int, int>> const & cells)
{
	for (auto const & [x, y] : cells) {
		CellClass const * cell = At(x, y);
		if (cell == nullptr || cell->MapCoords.X != x || cell->MapCoords.Y != y) {
			return false;
		}
	}
	return true;
}

int Marker(int x, int y)
{
	return 1000 + y * 32 + x;
}

bool MarksAre(Seen const & seen, std::vector<MarkType> const & expected)
{
	return seen.Marks == expected;
}

} // namespace

int main()
{
	static W10a::World world;
	MapClass & map = MapClass::Instance;
	ScenarioClass & scenario = world.Scenario;
	map.Cells.Items = Table.data();
	map.Cells.Capacity = 0x40000;

	// A: a 3 x 3 map made over a 2 x 2 one, reuse set.
	map.MapRect = RectangleStruct{0, 0, 2, 2};
	CellClass * const outside = new CellClass(); // (1, 1): outside both diamonds
	outside->MapCoords = CellStruct{1, 1};
	outside->IsoTileTypeIndex = 77;
	outside->Level = 7;
	Table[1 * 0x200 + 1] = outside;
	CellClass * const inside = new CellClass(); // (2, 2): inside both
	inside->MapCoords = CellStruct{2, 2};
	inside->IsoTileTypeIndex = 55;
	inside->Level = 7;
	inside->Flags = 0x80000080u;
	Table[2 * 0x200 + 2] = inside;
	MapClass::InvalidCell.Level = 9;
	MapClass::InvalidCell.IsoTileTypeIndex = 5;
	MapClass::InvalidCell.Flags = 0x80000001u;
	scenario.UniqueID = 1000;
	map.ValidMapCellCount = -5;
	map.Redraws = 0;
	Seen seenA;
	Probe * const probeA = new Probe(seenA, OneCell);
	probeA->Location = Centre(3, 2);

	map.CreateEmptyMap(RectangleStruct{5, 6, 3, 3}, true, 4, false);

	std::set<std::pair<int, int>> const diamond3 = {{3, 1}, {2, 2}, {3, 2}, {4, 2}, {1, 3}, {2, 3}, {3, 3}, {4, 3},
		{5, 3}, {2, 4}, {3, 4}, {4, 4}, {5, 4}, {3, 5}, {4, 5}};
	Check("A: MapRect the size with X and Y zero", map.MapRect.X == 0 && map.MapRect.Y == 0 && map.MapRect.Width == 3
		&& map.MapRect.Height == 3);
	Check("A: MapCoordBounds {1, 1, 5, 5}", map.MapCoordBounds.Left == 1 && map.MapCoordBounds.Top == 1
		&& map.MapCoordBounds.Right == 5 && map.MapCoordBounds.Bottom == 5);
	Check("A: the generator's width and limit", RMG::MapWidth == 3 && RMG::MapLimit == 9);
	std::set<std::pair<int, int>> liveA = diamond3;
	liveA.insert({1, 1});
	Check("A: the diamond's 15 cells and the one outside, nothing else", LiveCellsAre(liveA));
	Check("A: every cell of the diamond at its place", PlacedRight(diamond3));
	bool blank = true;
	for (auto const & [x, y] : diamond3) {
		blank = blank && At(x, y)->Level == 4 && At(x, y)->IsoTileTypeIndex == 0xFFFF;
	}
	Check("A: every cell of the diamond blank with the level", blank);
	Check("A: the cell outside kept, with the level", At(1, 1) == outside && outside->IsoTileTypeIndex == 77
		&& outside->Level == 4);
	Check("A: the cell inside made anew in place (the top flag bits kept), the second id", At(2, 2) == inside
		&& inside->IsoTileTypeIndex == 0xFFFF && inside->Level == 4 && inside->Flags == 0x80000000u
		&& inside->UniqueID == 1002);
	CheckIs("A: ids for the 15 cells and InvalidCell", scenario.UniqueID, 1016);
	Check("A: InvalidCell made anew", MapClass::InvalidCell.Level == 0 && MapClass::InvalidCell.IsoTileTypeIndex == 0xFFFF
		&& MapClass::InvalidCell.Flags == 0x80000000u && MapClass::InvalidCell.UniqueID == 1016);
	Check("A: the object taken off the map only", MarksAre(seenA, {MarkType::Up}) && seenA.Limbos == 0
		&& probeA->Location == Centre(3, 2));
	Check("A: no redraw, no path finder tables", map.Redraws == 0 && map.ValidMapCellCount == -5);

	// B: the 3 x 3 map into a 4 x 3 one, reuse unset.
	int oldId[8][8] = {};
	for (int y = 0; y < 8; ++y) {
		for (int x = 0; x < 8; ++x) {
			if (CellClass * const cell = At(x, y)) {
				cell->IsoTileTypeIndex = Marker(x, y);
				oldId[y][x] = cell->UniqueID;
			}
		}
	}
	// A fogged-objects list on (2, 2), copied to (1, 4): the executable
	// leaves it on the old cell too, which is deleted (outside the new
	// diamond) and frees it under the copy (a stale pointer, freed again
	// with (1, 4)); under FIX MapEmptyMapCellLists only.
	DynamicVectorClass<FoggedObjectClass *> * fogged = nullptr;
	if constexpr (Fixes::Enabled) {
		fogged = new DynamicVectorClass<FoggedObjectClass *>();
		At(2, 2)->FoggedObjects = fogged;
	}
	At(4, 4)->BridgeOwnerCell = At(3, 3);               // to (3, 6)
	At(4, 4)->unknown_30 = At(3, 3);
	static int unknown18;
	CellClass & rich = *At(5, 4);                       // to (4, 6)
	rich.Flags = 0xFF000001u;
	rich.AltFlags = 0xFFFFFFFFu;
	rich.SensorsOfHouses[23] = 7;
	rich.DisguiseSensorsOfHouses[0] = 9;
	rich.RadLevel = 2.5;
	rich.Intensity_Normal = 333;
	rich.Visibility = -1;
	rich.BlockedNeighbours = 3;
	rich.unknown_13C = 11;
	rich.AbstractFlags = 0x5A;
	rich.RefCount = 6;
	rich.Dirty = true;
	rich.Unknown18 = &unknown18;
	At(4, 3)->Flags = 0x80u;                            // to (3, 5): a bridge
	At(4, 3)->OverlayTypeIndex = 0x18;
	At(3, 1)->Flags = 0x880u;                           // to (2, 3): a wooden bridge the other way
	At(3, 1)->OverlayTypeIndex = 0x30;
	At(3, 1)->OverlayData = 5;

	Seen seenA2;
	Probe * const probeA2 = new Probe(seenA2, TwoDown);
	probeA2->Location = Centre(3, 3);
	Seen seenB;
	Probe * const probeB = new Probe(seenB, OneCell);
	probeB->Location = Centre(2, 4);
	static ParticleSystemTypeClass gasType;
	gasType.BehavesLike = 1;
	Gas * const gas = new Gas();
	gas->Type = &gasType;
	gas->Location = Centre(2, 4);
	FakeAnim freeAnim;
	freeAnim.Location = CoordStruct{100, 200, 30};
	FakeAnim heldAnim;
	heldAnim.Location = CoordStruct{5, 6, 7};
	heldAnim.OwnerObject = probeA;
	AnimClass::Array.AddItem(&freeAnim);
	AnimClass::Array.AddItem(&heldAnim);
	scenario.ClearWaypoints();
	scenario.SetWaypoint(5, CellStruct{2, 3});
	CellStruct const zero{0, 0};
	TubeClass * const tube = new TubeClass(&zero, 0);
	tube->EnterCell = CellStruct{2, 2};
	tube->ExitCell = CellStruct{3, 3};
	static HouseClass house;
	house.Base.BaseNodes.AddItem(BaseNodeClass(3, CellStruct{3, 3}));
	HouseClass * houses[1] = {&house};
	HouseClass ** const savedHouses = HouseClass::ArrayItems;
	int const savedHouseCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 1;
	scenario.UniqueID = 2000;
	Unsorted::ScenarioInit = 0;
	map.Redraws = 0;
	map.RedrawBitfield = 0;
	map.ValidMapCellCount = -7;
	W10a::World::Forget();

	map.CreateEmptyMap(RectangleStruct{1, 0, 4, 3}, false, 2, false);

	Check("B: MapRect", map.MapRect.X == 0 && map.MapRect.Y == 0 && map.MapRect.Width == 4 && map.MapRect.Height == 3);
	Check("B: MapCoordBounds {1, 1, 6, 6}", map.MapCoordBounds.Left == 1 && map.MapCoordBounds.Top == 1
		&& map.MapCoordBounds.Right == 6 && map.MapCoordBounds.Bottom == 6);
	Check("B: the generator's width and limit", RMG::MapWidth == 4 && RMG::MapLimit == 10);
	// Where each copy landed: new cell <- old cell.
	struct Landing
	{
		int X, Y, FromX, FromY;
	};
	Landing const landed[] = {{1, 4, 2, 2}, {2, 3, 3, 1}, {2, 4, 3, 2}, {2, 5, 3, 3}, {3, 4, 4, 2}, {3, 5, 4, 3},
		{3, 6, 4, 4}, {4, 5, 5, 3}, {4, 6, 5, 4}};
	CellStruct const edge[] = {{3, 2}, {4, 1}, {3, 3}, {4, 2}, {4, 3}, {5, 2}, {4, 4}, {5, 3}, {5, 4}, {6, 3}, {5, 5},
		{6, 4}};
	std::set<std::pair<int, int>> liveB;
	for (Landing const & land : landed) {
		liveB.insert({land.X, land.Y});
	}
	for (CellStruct const & cell : edge) {
		liveB.insert({cell.X, cell.Y});
	}
	Check("B: the 21 cells of the diamond, nothing else (the old ones outside deleted)", LiveCellsAre(liveB));
	Check("B: every cell at its place", PlacedRight(liveB));
	bool copied = true;
	for (Landing const & land : landed) {
		CellClass const * cell = At(land.X, land.Y);
		copied = copied && cell->IsoTileTypeIndex == Marker(land.FromX, land.FromY) && cell->Level == 4
			&& cell->UniqueID == oldId[land.FromY][land.FromX];
	}
	Check("B: the copies back, moved by (-1, 2), the old ids with them (0x588C10)", copied);
	bool made = true;
	for (int i = 0; i < 12; ++i) {
		CellClass const * cell = At(edge[i].X, edge[i].Y);
		made = made && cell->IsoTileTypeIndex == 0xFFFF && cell->Level == 2 && cell->OverlayTypeIndex == -1
			&& cell->SubTileIndex == 0 && cell->SlopeIndex == 0 && cell->UniqueID == 2022 + i;
	}
	Check("B: the edge band made anew, blank, in walk order", made);
	CheckIs("B: ids for the 21 cells, the 12 made anew and InvalidCell", scenario.UniqueID, 2034);
	if constexpr (Fixes::Enabled) {
		Check("B: the fogged-objects list moved with the copy (fix)", At(1, 4)->FoggedObjects == fogged);
	}
	Check("B: the copy has no bridge owner or +0x30 pointer", At(3, 6)->BridgeOwnerCell == nullptr
		&& At(3, 6)->unknown_30 == nullptr);
	CellClass const & moved = *At(4, 6);
	Check("B: the low 23 flag bits and five AltFlags bits copied", moved.Flags == 1u && moved.AltFlags == 0x1Fu);
	Check("B: the other fields copied", moved.SensorsOfHouses[23] == 7 && moved.DisguiseSensorsOfHouses[0] == 9
		&& moved.RadLevel == 2.5 && moved.Intensity_Normal == 333 && moved.Visibility == -1
		&& moved.BlockedNeighbours == 3 && moved.unknown_13C == 11);
	Check("B: AbstractClass's words copied (0x588C10)", moved.AbstractFlags == 0x5A && moved.RefCount == 6
		&& moved.Dirty && moved.Unknown18 == &unknown18);
	CellClass * const bridge = At(3, 5);
	Check("B: the bridge laid again from its owner cell", bridge->OverlayData == 9 && bridge->Flags == 0x11380u
		&& At(4, 5)->BridgeOwnerCell == bridge && At(5, 5)->BridgeOwnerCell == bridge
		&& At(2, 5)->BridgeOwnerCell == bridge);
	CellClass * const wooden = At(2, 3);
	Check("B: the wooden bridge laid the other way", wooden->OverlayData == 0 && wooden->Flags == 0x11B80u
		&& At(2, 4)->BridgeOwnerCell == wooden);
	Check("B: both bridges' cells queued on the radar", W10a::World::RadarHas(3, 5) && W10a::World::RadarHas(2, 3));
	Check("B: the waypoint moved, the undefined one left", scenario.IsDefinedWaypoint(5)
		&& scenario.Waypoints[5].X == 1 && scenario.Waypoints[5].Y == 5 && !scenario.IsDefinedWaypoint(6));
	Check("B: the tube's cells moved", tube->EnterCell.X == 1 && tube->EnterCell.Y == 4 && tube->ExitCell.X == 2
		&& tube->ExitCell.Y == 5);
	Check("B: the house's base node moved", house.Base.BaseNodes.Items[0].MapCoords.X == 2
		&& house.Base.BaseNodes.Items[0].MapCoords.Y == 5);
	Check("B: the object inside moved, taken off and put back", MarksAre(seenA, {MarkType::Up, MarkType::Up,
		MarkType::Down}) && seenA.Limbos == 0 && probeA->Location == CoordStruct{640, 1152, 0}
		&& !seenA.BibAsked && Listed(probeA));
	Check("B: the object whose foundation leaves the map taken off and deleted while ScenarioInit is up",
		MarksAre(seenA2, {MarkType::Up}) && seenA2.Limbos == 1 && seenA2.InitAtLimbo == 1 && seenA2.Deleted == 1
		&& !Listed(probeA2));
	Check("B: the object moved off the map taken off and deleted", MarksAre(seenB, {MarkType::Up})
		&& seenB.Limbos == 1 && seenB.Deleted == 1 && !Listed(probeB));
	Check("B: the gas moved off the map left alone", Listed(gas) && gas->Location == CoordStruct{384, 1664, 0});
	Check("B: the free animation moved, the held one not", freeAnim.Location == CoordStruct{-156, 712, 30}
		&& heldAnim.Location == CoordStruct{5, 6, 7});
	CheckIs("B: ScenarioInit back", Unsorted::ScenarioInit, 0);
	Check("B: the map's screen redrawn (2)", map.Redraws == 1 && map.RedrawBitfield == 2);
	CheckIs("B: no path finder's tables", map.ValidMapCellCount, -7);
	Check("B: InvalidCell made anew (the copies and the bridge that went there gone)",
		MapClass::InvalidCell.IsoTileTypeIndex == 0xFFFF && MapClass::InvalidCell.BridgeOwnerCell == nullptr
		&& MapClass::InvalidCell.UniqueID == 2034 && MapClass::InvalidCell.MapCoords.X == 0
		&& MapClass::InvalidCell.MapCoords.Y == 0);

	// C: the reuse path with the path finder's tables, on an 8 x 8 map made
	// from no cells (so the tables' builders read no tile or overlay; on a
	// map this small the third subzone level's growth step, 8 x 8 x 4 / 64,
	// is not 0). The world's own path finder arrays are not the heap's: the
	// tables InitPathfinding frees are dropped first.
	for (CellClass *& cell : Table) {
		delete cell; // the fogged-objects list of (1, 4) with it
		cell = nullptr;
	}
	map.LevelAndPassability = nullptr;
	map.LevelAndPassabilityStruct2pointer_70 = nullptr;
	map.CreateEmptyMap(RectangleStruct{0, 0, 8, 8}, true, 0, true);
	CheckIs("C: the path finder's tables for 8 x 8, (8 + 1 + 8)^2", map.ValidMapCellCount, 289);
	Check("C: the object taken off, not put back", MarksAre(seenA, {MarkType::Up, MarkType::Up, MarkType::Down,
		MarkType::Up}));

	// D: reuse unset with the path finder's tables, on the same blank map
	// (no difference, no edge band): the tables are made before the
	// objects are put back.
	map.ValidMapCellCount = -9;
	probeA->Location = Centre(8, 8); // inside the 8 x 8 diamond
	map.CreateEmptyMap(RectangleStruct{0, 0, 8, 8}, false, 0, true);
	Check("D: the tables made, then the object put back", seenA.CellsAtDown == 289 && MarksAre(seenA,
		{MarkType::Up, MarkType::Up, MarkType::Down, MarkType::Up, MarkType::Up, MarkType::Down}));
	CheckIs("D: the path finder's tables", map.ValidMapCellCount, 289);
	Check("D: nothing moved", probeA->Location == Centre(8, 8) && Listed(probeA));

	delete probeA;
	delete gas;
	delete tube;
	HouseClass::ArrayItems = savedHouses;
	HouseClass::ArrayCount = savedHouseCount;
	return W10a::failures == 0 ? 0 : 1;
}
