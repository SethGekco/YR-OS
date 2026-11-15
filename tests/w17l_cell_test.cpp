// VERIFIES 0x483410
// VERIFIES 0x487E00
// VERIFIES 0x484D60
// VERIFIES 0x483710
//
// Four small CellClass members on the W10a world (wave 17b, lower range).
// Expected values by hand from the disassembly: the flag's cell bit and
// owner, the cover count with and without a building during a game, the
// five cells the tunnel check looks at, and one more ore on a cell that
// can grow.
#include "w10a_world.h"

#include "overlaytype/overlaytypeclass.h"
#include "runtime/priorityqueue.h"
#include "tube/tubeclass.h"
#include "types/tiberiumclass.h"

#include <algorithm>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

unsigned const Flag = static_cast<unsigned>(CellFlag::FlagPresent);

// --- 0x483410 --------------------------------------------------------------

void TestPlaceFlag()
{
	world.Reset();
	// Track (speed 1) may cross clear ground, not water.
	float & clear = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1];
	float & water = GroundType::Array[static_cast<int>(LandType::Water)].Cost[1];
	float const savedClear = clear;
	float const savedWater = water;
	clear = 1.0f;
	water = 0.0f;

	CellClass & cell = world.At(6, 6);
	cell.Flags = 0x8;
	Check("place: on clear ground", cell.PlaceFlag(3));
	Check("place: the flag bit set, the others kept", cell.Flags == (0x8 | Flag));
	Check("place: the house in WallOwnerIndex", cell.WallOwnerIndex == 3);
	Check("place: not twice", !cell.PlaceFlag(5) && cell.WallOwnerIndex == 3 && cell.Flags == (0x8 | Flag));
	Check("place: RemoveFlag takes it away", cell.RemoveFlag() && cell.WallOwnerIndex == -1 && cell.Flags == 0x8);

	cell.OccupationFlags = 0x20; // a vehicle (no object ignored)
	Check("place: not on an occupied cell", !cell.PlaceFlag(2) && (cell.Flags & Flag) == 0 && cell.WallOwnerIndex == -1);
	cell.OccupationFlags = 0x01; // a soldier
	Check("place: not beside a soldier either", !cell.PlaceFlag(2) && (cell.Flags & Flag) == 0);
	cell.OccupationFlags = 0;

	cell.Land = LandType::Water;
	Check("place: not where a tracked vehicle cannot go", !cell.PlaceFlag(2) && (cell.Flags & Flag) == 0);
	// A bridge head over the water: the bridge counts (level -1 and
	// bridges allowed), so the water does not.
	cell.Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	Check("place: on a bridge over water", cell.PlaceFlag(4) && cell.WallOwnerIndex == 4);
	cell.Flags = 0;
	cell.Land = LandType::Clear;
	Check("place: a negative house is stored as it is", cell.PlaceFlag(-1) && cell.WallOwnerIndex == -1
		&& (cell.Flags & Flag) != 0);
	cell.Flags = 0;

	clear = savedClear;
	water = savedWater;
}

// --- 0x487E00 --------------------------------------------------------------

void TestCovered()
{
	world.Reset();
	CellClass & cell = world.At(7, 7);
	bool const savedActive = Game::IsActive;

	static FakeObject unit(AbstractType::Unit);
	static FakeObject building(AbstractType::Building);
	unit.NextObject = &building;
	building.NextObject = nullptr;

	// Outside a game the count alone decides.
	Game::IsActive = false;
	cell.FirstObject = &unit;
	cell.OccupyHeightsCoveringMe = 1;
	Check("covered: out of a game, a count of 1 with a building", cell.IsCoveredByBuilding());
	cell.OccupyHeightsCoveringMe = 0;
	Check("covered: out of a game, no count", !cell.IsCoveredByBuilding());

	Game::IsActive = true;
	cell.OccupyHeightsCoveringMe = 1;
	Check("covered: a building here covered once is not covered", !cell.IsCoveredByBuilding());
	cell.OccupyHeightsCoveringMe = 2;
	Check("covered: covered twice is", cell.IsCoveredByBuilding());
	cell.OccupyHeightsCoveringMe = -1;
	Check("covered: any count other than 0", cell.IsCoveredByBuilding());
	cell.OccupyHeightsCoveringMe = 0;
	Check("covered: a building and no count", !cell.IsCoveredByBuilding());

	unit.NextObject = nullptr;
	cell.OccupyHeightsCoveringMe = 1;
	Check("covered: no building here, a count of 1", cell.IsCoveredByBuilding());
	cell.FirstObject = nullptr;
	Check("covered: nothing here, a count of 1", cell.IsCoveredByBuilding());
	cell.OccupyHeightsCoveringMe = 0;
	Check("covered: nothing at all", !cell.IsCoveredByBuilding());

	// Only the first building counts: a second one behind it is not looked
	// for (the walk stops at the first).
	static FakeObject second(AbstractType::Building);
	building.NextObject = &second;
	second.NextObject = nullptr;
	cell.FirstObject = &building;
	cell.OccupyHeightsCoveringMe = 1;
	Check("covered: the first building stops the walk", !cell.IsCoveredByBuilding());
	building.NextObject = nullptr;

	cell.FirstObject = nullptr;
	cell.OccupyHeightsCoveringMe = 0;
	Game::IsActive = savedActive;
}

// --- 0x484D60 --------------------------------------------------------------

void MakeTunnel(int x, int y)
{
	world.At(x, y).TubeIndex = 0;
	world.At(x, y).Land = LandType::Tunnel;
}

void TestNearTunnel()
{
	int const savedTubes = TubeClass::ArrayCount;
	TubeClass::ArrayCount = 3;
	CellClass const & cell = world.At(6, 6);

	world.Reset();
	Check("tunnel: none near", !cell.IsNearTunnel());

	MakeTunnel(6, 6);
	Check("tunnel: this cell", cell.IsNearTunnel());
	world.At(6, 6).TubeIndex = -1;
	Check("tunnel: tunnel land without a tube is none", !cell.IsNearTunnel());
	world.At(6, 6).TubeIndex = 3;
	Check("tunnel: a tube past the count is none", !cell.IsNearTunnel());
	world.At(6, 6).TubeIndex = 2;
	world.At(6, 6).Land = LandType::Clear;
	Check("tunnel: a tube on other land is none", !cell.IsNearTunnel());

	// The four cells looked at beside this one: south-east, two south-east,
	// and the south-east cell's south and east neighbours.
	struct Spot
	{
		int X;
		int Y;
		bool Near;
		char const * What;
	};
	Spot const spots[] = {
		{7, 7, true, "tunnel: one south-east"},
		{8, 8, true, "tunnel: two south-east"},
		{7, 8, true, "tunnel: south of the south-east cell"},
		{8, 7, true, "tunnel: east of the south-east cell"},
		{9, 9, false, "tunnel: three south-east is not looked at"},
		{6, 7, false, "tunnel: south of this cell is not"},
		{7, 6, false, "tunnel: east of this cell is not"},
		{5, 5, false, "tunnel: north-west is not"},
		{5, 6, false, "tunnel: west is not"},
	};
	for (Spot const & spot : spots) {
		world.Reset();
		MakeTunnel(spot.X, spot.Y);
		Check(spot.What, cell.IsNearTunnel() == spot.Near);
	}
	world.Reset();
	TubeClass::ArrayCount = savedTubes;
}

// --- 0x483710 --------------------------------------------------------------

// The growth and spread queues of one ore, empty (as in the wave 11b test).
struct Queues
{
	Queues()
		: GrowBytes(static_cast<std::size_t>(SurfaceDataCount()), 0), SpreadBytes(GrowBytes.size(), 0),
		  GrowNodes(GrowBytes.size() + 8), SpreadNodes(GrowBytes.size() + 8)
	{
	}
	void Attach(TiberiumClass & ore)
	{
		std::fill(GrowBytes.begin(), GrowBytes.end(), 0);
		std::fill(SpreadBytes.begin(), SpreadBytes.end(), 0);
		GrowQueue = PriorityQueueClass{};
		SpreadQueue = PriorityQueueClass{};
		for (PriorityQueueNode *& node : GrowHeap) {
			node = nullptr;
		}
		for (PriorityQueueNode *& node : SpreadHeap) {
			node = nullptr;
		}
		GrowQueue.Capacity = 32;
		GrowQueue.Nodes = GrowHeap;
		SpreadQueue.Capacity = 32;
		SpreadQueue.Nodes = SpreadHeap;
		ore.GrowthLogic = TiberiumLogic{};
		ore.GrowthLogic.Queue = &GrowQueue;
		ore.GrowthLogic.Nodes = GrowNodes.data();
		ore.GrowthLogic.CellIndexesWithTiberium = reinterpret_cast<bool *>(GrowBytes.data());
		ore.SpreadLogic = TiberiumLogic{};
		ore.SpreadLogic.Queue = &SpreadQueue;
		ore.SpreadLogic.Nodes = SpreadNodes.data();
		ore.SpreadLogic.CellIndexesWithTiberium = reinterpret_cast<bool *>(SpreadBytes.data());
	}
	std::vector<char> GrowBytes;
	std::vector<char> SpreadBytes;
	std::vector<PriorityQueueNode> GrowNodes;
	std::vector<PriorityQueueNode> SpreadNodes;
	PriorityQueueClass GrowQueue{};
	PriorityQueueClass SpreadQueue{};
	PriorityQueueNode * GrowHeap[32] = {};
	PriorityQueueNode * SpreadHeap[32] = {};
};

struct Things
{
	OverlayTypeClass Overlays[0x20];
	OverlayTypeClass * OverlayItems[0x20];
	TiberiumClass Ore;
	TiberiumClass * OreItems[1] = {&Ore};
};

void TestGrowTiberium(Things & things)
{
	world.Reset();
	ScenarioClass & scenario = world.Scenario;
	TiberiumClass & ore = things.Ore;
	Queues queues;
	queues.Attach(ore);
	unsigned const savedSpecial = scenario.SpecialFlags;
	scenario.SpecialFlags |= static_cast<unsigned>(ScenarioFlag::TiberiumSpreads);

	CellClass & cell = world.At(6, 5);
	cell.OverlayTypeIndex = 6;
	cell.OverlayData = 5;

	scenario.TiberiumGrowthEnabled = false;
	Check("grow: not with growth off", !cell.GrowTiberium() && cell.OverlayData == 5);
	scenario.TiberiumGrowthEnabled = true;
	World::Forget();
	Check("grow: one more ore", cell.GrowTiberium() && cell.OverlayData == 6);
	Check("grow: redrawn (IncreaseTiberium)", World::DirtyCount() == 1);
	Check("grow: offered for spreading (IncreaseTiberium)", ore.SpreadLogic.Count == 1);

	cell.OverlayData = 10;
	Check("grow: one below the last frame grows to it", cell.GrowTiberium() && cell.OverlayData == 11);
	Check("grow: the last frame is full", !cell.GrowTiberium() && cell.OverlayData == 11);

	cell.OverlayData = 5;
	cell.SlopeIndex = 1;
	Check("grow: not on a slope", !cell.GrowTiberium() && cell.OverlayData == 5);
	cell.SlopeIndex = 0;

	ore.GrowthPercentage = 0.0000099;
	Check("grow: not below 0.00001", !cell.GrowTiberium() && cell.OverlayData == 5);
	ore.GrowthPercentage = 0.00001;
	Check("grow: exactly 0.00001 grows", cell.GrowTiberium() && cell.OverlayData == 6);
	ore.GrowthPercentage = 0.5;

	cell.OverlayTypeIndex = 20; // an overlay that is no ore
	Check("grow: not an ore overlay", !cell.GrowTiberium() && cell.OverlayData == 6);
	cell.OverlayTypeIndex = -1;
	Check("grow: no overlay", !cell.GrowTiberium());

	scenario.SpecialFlags = savedSpecial;
	ore.GrowthLogic = TiberiumLogic{};
	ore.SpreadLogic = TiberiumLogic{};
	world.Reset();
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	static Things things;
	for (int i = 0; i < 0x20; ++i) {
		things.Overlays[i].ArrayIndex = i;
		things.Overlays[i].Land = LandType::Clear;
		things.Overlays[i].Tiberium = i >= 4 && i < 16;
		things.OverlayItems[i] = &things.Overlays[i];
	}
	things.Ore.ArrayIndex = 0;
	things.Ore.Image = &things.Overlays[4];
	things.Ore.NumImages = 12;
	things.Ore.NumFrames = 12;
	things.Ore.GrowthPercentage = 0.5;
	things.Ore.SpreadPercentage = 0.5;
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, things.OverlayItems, 0x20);
	TiberiumClass ** const savedOre = TiberiumClass::Array.Items;
	int const savedOreCount = TiberiumClass::Array.Count;
	TiberiumClass::Array.Items = things.OreItems;
	TiberiumClass::Array.Count = 1;

	TestPlaceFlag();
	TestCovered();
	TestNearTunnel();
	TestGrowTiberium(things);

	TiberiumClass::Array.Items = savedOre;
	TiberiumClass::Array.Count = savedOreCount;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
