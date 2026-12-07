// HouseClass::PlanNavalYard (wave 26, w26c05): the naval yard of a base
// plan's node placed on a water spot reached by a harvester's way, with
// dummy nodes along that way.
// VERIFIES 0x5048A0 (HouseClass::PlanNavalYard (?))
// VERIFIES 0x504C40 (part of 0x5048A0)
//
// On the wave 10a world (rules, scenario, view; the game not running, so
// the harvester's Unlimbo answers false and it searches from limbo) with
// its map pointed at a bigger one of 128 x 128 cells (MapRect 0, 0, 63,
// 64: 128 entries a row; VisibleRect 0, 0, 63, 62: the usable cells are
// those with 63 < X + Y <= 189 and X, Y less than 63 apart). The ground:
// a lake (X + Y >= 135, 3,437 cells), a channel along Y = 40 from X = 52 to
// it and a 2 x 2 pool at (50..51, 40..41); a corridor along Y = 40 from
// X = 30 to 49 walled with rock on Y = 39 and 41, and rock at (50, 39) and
// (51, 39), so that the only land next to the pool's corner (50, 40), the
// one 2 x 2 water spot within 25 rings of (40, 40), is the corridor's end
// (49, 40). The rest of the usable area is clear land. Expected values by
// hand from the disassembly: the way from (40, 40) to (49, 40) is the
// corridor (nine steps east, facing 2, then the end mark).
#include "w10a_world.h"
#include "w24l_standinlocomotor.h"

#include "astar/astarclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <vector>

using W10a::Check;
using W10a::CheckIs;

namespace {

enum class Ground : char { Land, Water, Rock };

// The bigger map: its cells go into the world's pointer table, its
// passability entries replace the world's (taken back at exit, before the
// map's destructor would free them).
struct BigMap
{
	static constexpr int Side = 128;
	std::vector<CellClass> Storage;
	std::vector<CellLevelPassabilityStruct> Entries;
	std::vector<LevelAndPassabilityStruct2> Sub;
	std::vector<Ground> Kinds;

	explicit BigMap(W10a::World & world)
		: Storage(Side * Side), Entries(Side * Side), Sub(Side * Side), Kinds(Side * Side, Ground::Land)
	{
		MapClass & map = MapClass::Instance;
		for (int y = 0; y < Side; ++y) {
			for (int x = 0; x < Side; ++x) {
				At(x, y).MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
				world.Pointers[static_cast<std::size_t>(y * 0x200 + x)] = &At(x, y);
			}
		}
		map.MapRect = RectangleStruct{0, 0, 63, 64};
		map.VisibleRect = RectangleStruct{0, 0, 63, 62};
		map.LevelAndPassability = Entries.data();
		map.ValidMapCellCount = Side * Side;
		map.LevelAndPassabilityStruct2pointer_70 = Sub.data();
		// A tracked mover's ground (SpeedType 0) for the planner's
		// searches; the world gives the wheeled one.
		GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0] = 1.0f;
		Last = this;
		static bool const registered = std::atexit(&BigMap::Release) == 0;
		static_cast<void>(registered);
	}
	static void Release()
	{
		MapClass & map = MapClass::Instance;
		if (Last != nullptr && map.LevelAndPassability == Last->Entries.data()) {
			map.LevelAndPassability = nullptr;
		}
		if (Last != nullptr && map.LevelAndPassabilityStruct2pointer_70 == Last->Sub.data()) {
			map.LevelAndPassabilityStruct2pointer_70 = nullptr;
		}
	}
	static inline BigMap * Last = nullptr;

	CellClass & At(int x, int y) { return Storage[static_cast<std::size_t>(y * Side + x)]; }
	Ground & Kind(int x, int y) { return Kinds[static_cast<std::size_t>(y * Side + x)]; }
	static bool Usable(int x, int y)
	{
		int const s = x + y;
		int const d = x - y;
		return 63 < s && s <= 189 && d < 63 && -d < 63;
	}

	// The ground described at the top; `lake` adds the lake, `rockAt40`
	// puts rock on (40, 40).
	void Lay(bool lake, bool rockAt40)
	{
		for (Ground & kind : Kinds) {
			kind = Ground::Land;
		}
		for (int y = 0; y < Side; ++y) {
			for (int x = 0; x < Side; ++x) {
				if (lake && x + y >= 135) {
					Kind(x, y) = Ground::Water;
				}
			}
		}
		for (int x = 52; x <= 94; ++x) {
			Kind(x, 40) = Ground::Water;
		}
		Kind(50, 40) = Kind(51, 40) = Kind(50, 41) = Kind(51, 41) = Ground::Water;
		for (int x = 30; x <= 49; ++x) {
			Kind(x, 39) = Ground::Rock;
			Kind(x, 41) = Ground::Rock;
		}
		Kind(50, 39) = Kind(51, 39) = Ground::Rock;
		if (rockAt40) {
			Kind(40, 40) = Ground::Rock;
		}
		Apply();
	}

	// The cells as Kinds says (outside the usable area OutsideMap for the
	// zone code), the zones and subzones made, the path finder sized.
	void Apply()
	{
		for (int y = 0; y < Side; ++y) {
			for (int x = 0; x < Side; ++x) {
				CellClass & cell = At(x, y);
				cell.IsoTileTypeIndex = 0xFFFF;
				cell.OverlayTypeIndex = -1;
				cell.OverlayData = 0;
				cell.SlopeIndex = 0;
				cell.Level = 0;
				cell.SubTileIndex = 0;
				cell.Flags = 0;
				cell.TubeIndex = -1;
				cell.WallOwnerIndex = -1;
				cell.BlockedNeighbours = 0;
				cell.unknown_11D = 0;
				cell.FirstObject = nullptr;
				cell.AltObject = nullptr;
				cell.BaseSpacerOfHouses = 0;
				CellLevelPassabilityStruct & entry = Entries[static_cast<std::size_t>(y * Side + x)];
				entry = CellLevelPassabilityStruct{};
				Sub[static_cast<std::size_t>(y * Side + x)] = LevelAndPassabilityStruct2{};
				switch (Kind(x, y)) {
				case Ground::Land:
					cell.Land = LandType::Clear;
					cell.Passability = 0;
					break;
				case Ground::Water:
					cell.Land = LandType::Water;
					cell.Passability = 4;
					break;
				case Ground::Rock:
					cell.Land = LandType::Rock;
					cell.Passability = 6;
					break;
				}
				entry.CellPassability = static_cast<char>(cell.Passability);
				if (!Usable(x, y)) {
					cell.Land = LandType::Clear;
					cell.Passability = 0;
					entry.CellPassability = 7;
				}
			}
		}
		MapClass & map = MapClass::Instance;
		map.Update_Pathfinding_1();
		for (int level = 0; level < 3; ++level) {
			map.RebuildSubzones(level);
		}
		AStarClass::Instance.SetMapDimensions(map.MapRect);
		AStarClass::Instance.AllocateLevelTables();
	}
};

BigMap * big = nullptr;

template<class T>
T * Named(char const * id, int index)
{
	T * const type = new T;
	std::strcpy(type->ID, id);
	type->ArrayIndex = index;
	return type;
}

// A house of side 1 with the plan [7 at (1, 1), the yard (21), 9 at
// (2, 2)], the rules' naval yards [side 0, 3 x 3; side 1, 1 x 1] and
// dummies [side 0 (32); none (33)], and a HARV.
struct Rig
{
	HouseTypeClass Country;
	HouseClass House;
	BuildingTypeClass * Yards[2];
	BuildingTypeClass * Dummies[2];
	UnitTypeClass * Units[1];
	W10a::LentArray<BuildingTypeClass *> YardLent;
	W10a::LentArray<BuildingTypeClass *> DummyLent;
	W10a::LentArray<UnitTypeClass *> UnitLent;

	explicit Rig(W10a::World & world, int dummies = 2)
		: Yards{Named<BuildingTypeClass>("OTHERYRD", 20), Named<BuildingTypeClass>("YARD", 21)},
		  Dummies{Named<BuildingTypeClass>("OTHERDUM", 32), Named<BuildingTypeClass>("DUMMY", 33)},
		  Units{Named<UnitTypeClass>("HARV", 0)},
		  YardLent(world.Rules.BuildNavalYard, Yards, 2),
		  DummyLent(world.Rules.BuildDummy, Dummies, dummies),
		  UnitLent(UnitTypeClass::Array, Units, 1)
	{
		Country.SideIndex = 1;
		House.Type = &Country;
		House.ArrayIndex = 34; // the spacer bit 1 << 2
		House.NodeLogic_1F0 = true;
		Yards[0]->AIBasePlanningSide = 0;
		Yards[0]->Shape = Foundation::_3x3;
		Yards[1]->AIBasePlanningSide = 1;
		Yards[1]->Shape = Foundation::_1x1;
		Dummies[0]->AIBasePlanningSide = 0;
		Dummies[1]->AIBasePlanningSide = -1;
		Units[0]->SpeedType = 0;
		// The game registers its locomotor classes at start-up; the
		// harvester's constructor makes the type's (Drive) and raises a
		// COM error without one, as the executable does (FIX
		// UnitNewNoLocomotor).
		Platform_RegisterComClass(Units[0]->Locomotor, MakeStandInLocomotor);
		DynamicVectorClass<BaseNodeClass> & nodes = House.Base.BaseNodes;
		nodes.AddItem(BaseNodeClass{7, CellStruct{1, 1}, true, 3});
		nodes.AddItem(BaseNodeClass{21, CellStruct{0, 0}, false, 0});
		nodes.AddItem(BaseNodeClass{9, CellStruct{2, 2}, false, 1});
	}
	void Center(int x, int y) { House.BaseCenter = CellStruct{static_cast<short>(x), static_cast<short>(y)}; }
	void Spawn(int x, int y) { House.BaseSpawnCell = CellStruct{static_cast<short>(x), static_cast<short>(y)}; }
};

struct Node
{
	int Type;
	int X;
	int Y;
};

bool NodesAre(HouseClass const & house, std::initializer_list<Node> expected)
{
	DynamicVectorClass<BaseNodeClass> const & nodes = house.Base.BaseNodes;
	if (nodes.Count != static_cast<int>(expected.size())) {
		std::printf("  %d nodes:", nodes.Count);
		for (int i = 0; i < nodes.Count; ++i) {
			std::printf(" %d@(%d,%d)", nodes.Items[i].BuildingTypeIndex, nodes.Items[i].MapCoords.X,
				nodes.Items[i].MapCoords.Y);
		}
		std::printf("\n");
		return false;
	}
	int i = 0;
	for (Node const & node : expected) {
		BaseNodeClass const & got = nodes.Items[i++];
		if (got.BuildingTypeIndex != node.Type || got.MapCoords.X != node.X || got.MapCoords.Y != node.Y) {
			std::printf("  node %d: %d@(%d,%d)\n", i - 1, got.BuildingTypeIndex, got.MapCoords.X, got.MapCoords.Y);
			return false;
		}
	}
	return true;
}

bool DummiesFresh(HouseClass const & house)
{
	DynamicVectorClass<BaseNodeClass> const & nodes = house.Base.BaseNodes;
	for (int i = 0; i < nodes.Count; ++i) {
		BaseNodeClass const & node = nodes.Items[i];
		if ((node.BuildingTypeIndex == 33 || node.BuildingTypeIndex == -1) && (node.Placed || node.Attempts != 0)) {
			return false;
		}
	}
	return true;
}

int Made()
{
	return ScenarioClass::Instance->UniqueID;
}

// Too little water: the node goes, nothing is made. An index past the
// plan removes nothing but still clears the flag.
void TestLittleWater(W10a::World & world)
{
	big->Lay(false, false);
	int zone = 0;
	Check("setup: the channel and the pool, 47 water cells", MapClass::Instance.LargestWaterZone(&zone) == 47);
	Rig rig(world);
	rig.Center(40, 40);
	int const made = Made();
	rig.House.PlanNavalYard(1);
	Check("little water: the node goes", NodesAre(rig.House, {{7, 1, 1}, {9, 2, 2}}));
	Check("little water: the flag cleared", !rig.House.NodeLogic_1F0);
	Check("little water: no harvester", Made() == made);
	rig.House.NodeLogic_1F0 = true;
	rig.House.PlanNavalYard(5);
	Check("little water, index past the plan: kept, the flag cleared",
		NodesAre(rig.House, {{7, 1, 1}, {9, 2, 2}}) && !rig.House.NodeLogic_1F0);
}

void TestLake(W10a::World & world)
{
	big->Lay(true, false);
	int zone = 0;
	Check("setup: the lake, the channel and the pool", MapClass::Instance.LargestWaterZone(&zone) == 3437 + 47);
	int const units = UnitClass::Array.Count;

	// No spot within 25 rings of the centre (20, 50) (the start cell
	// (40, 40) would have one): the node goes, nothing is made.
	{
		Rig rig(world);
		rig.Center(20, 50);
		rig.Spawn(40, 40);
		int const made = Made();
		rig.House.PlanNavalYard(1);
		Check("no spot: the node goes", NodesAre(rig.House, {{7, 1, 1}, {9, 2, 2}}) && !rig.House.NodeLogic_1F0);
		Check("no spot: no harvester", Made() == made);
	}

	// The way along the corridor: dummies at its third and seventh cells
	// (42, 40) and (46, 40) before the yard, which gets the spot (50, 40).
	{
		Rig rig(world);
		rig.Center(40, 40);
		int const made = Made();
		rig.House.PlanNavalYard(1);
		Check("way: two dummies, the yard on the spot",
			NodesAre(rig.House, {{7, 1, 1}, {33, 42, 40}, {33, 46, 40}, {21, 50, 40}, {9, 2, 2}}));
		Check("way: the dummies new, the others kept", DummiesFresh(rig.House)
			&& rig.House.Base.BaseNodes.Items[0].Placed && rig.House.Base.BaseNodes.Items[0].Attempts == 3
			&& rig.House.Base.BaseNodes.Items[4].Attempts == 1);
		Check("way: the flag kept", rig.House.NodeLogic_1F0);
		Check("way: one harvester made and deleted", Made() == made + 1 && UnitClass::Array.Count == units);
	}

	// The centre the zero cell: from the house's start (40, 40). A spacer
	// of this house (bit 2, ArrayIndex 34 modulo 32) at (44, 40), one of
	// another (bit 1) at (45, 40): from (44, 40), one dummy at (46, 40).
	// No dummy of the side or of none: -1.
	{
		Rig rig(world, 1);
		rig.Center(0, 0);
		rig.Spawn(40, 40);
		big->At(44, 40).BaseSpacerOfHouses = 1u << 2;
		big->At(45, 40).BaseSpacerOfHouses = 1u << 1;
		rig.House.PlanNavalYard(1);
		Check("spacer: from it, one dummy of no type",
			NodesAre(rig.House, {{7, 1, 1}, {-1, 46, 40}, {21, 50, 40}, {9, 2, 2}}) && DummiesFresh(rig.House));
		big->At(44, 40).BaseSpacerOfHouses = 0;
		big->At(45, 40).BaseSpacerOfHouses = 0;
	}

	// A spacer at the cell one step past the way's end along the end mark
	// (-1 read as 7: (48, 39), a wall's rock): no dummy.
	{
		Rig rig(world);
		rig.Center(40, 40);
		big->At(48, 39).BaseSpacerOfHouses = 1u << 2;
		rig.House.PlanNavalYard(1);
		Check("spacer past the end: no dummy", NodesAre(rig.House, {{7, 1, 1}, {21, 50, 40}, {9, 2, 2}}));
		big->At(48, 39).BaseSpacerOfHouses = 0;
	}

	// The yard first in the plan, the nodes after it moved up.
	{
		Rig rig(world);
		rig.Center(40, 40);
		rig.House.Base.BaseNodes.RemoveItem(0);
		rig.House.PlanNavalYard(0);
		Check("way, first node: the dummies before it",
			NodesAre(rig.House, {{33, 42, 40}, {33, 46, 40}, {21, 50, 40}, {9, 2, 2}}));
	}

	// From (40, 30) the way enters the corridor at its west end: longer
	// than 25 cells. The spot goes, then the node.
	{
		Rig rig(world);
		rig.Center(40, 30);
		int const made = Made();
		rig.House.PlanNavalYard(1);
		Check("long way: the node goes", NodesAre(rig.House, {{7, 1, 1}, {9, 2, 2}}) && !rig.House.NodeLogic_1F0);
		Check("long way: one harvester made and deleted", Made() == made + 1 && UnitClass::Array.Count == units);
	}

	// No HARV in the rules: the executable reads the type list's entry -1.
	if constexpr (Fixes::Enabled) {
		Rig rig(world);
		rig.Center(40, 40);
		std::strcpy(rig.Units[0]->ID, "MINER");
		int const made = Made();
		rig.House.PlanNavalYard(1);
		Check("no HARV: the node goes (fix)", NodesAre(rig.House, {{7, 1, 1}, {9, 2, 2}})
			&& !rig.House.NodeLogic_1F0 && Made() == made);
	}
}

// Rock at (40, 40): its zone (none) has no land cell, so the land next to
// the spot is the zero cell and no way is looked for.
void TestNoShore(W10a::World & world)
{
	big->Lay(true, true);
	Rig rig(world);
	rig.Center(40, 40);
	int const units = UnitClass::Array.Count;
	int const made = Made();
	rig.House.PlanNavalYard(1);
	Check("no shore: the node goes", NodesAre(rig.House, {{7, 1, 1}, {9, 2, 2}}) && !rig.House.NodeLogic_1F0);
	Check("no shore: one harvester made and deleted", Made() == made + 1 && UnitClass::Array.Count == units);
}

} // namespace

int main()
{
	static W10a::World world;
	Game::IsActive = false;
	big = new BigMap(world);
	TestLittleWater(world);
	TestLake(world);
	TestNoShore(world);
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
