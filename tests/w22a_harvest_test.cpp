// UnitClass::Mission_Harvest (wave 22a), run by its qualified name on the
// wave 10a ground with a vehicle whose storage (slot 173), ore scan (slot
// 206), dock search (slot 330), radio (slot 158), destination (slot 288)
// and queued missions (slot 122) the test scripts or records: a slave
// miner relocating (0x6B0DB0, real), the early answers (no harvester, no
// dock owned), and each step of MissionStatus: 0 the ore looked for (the
// archive target gone back to, a teleport locomotor's destination
// dropped, through its IPersist), 1 the load animation and the next ore,
// 2 the docks (near enough and linked, or any dock with its queueing
// cell's free spot; a chrono miner's motion aborted), 3 Enter, 4 Repair
// or Hunt and off a refinery. Expected values by hand from the
// disassembly: the harvest rate 0.5 gives 450 frames, the 0-2 frames are
// drawn from a copy of the scenario's generator, and the two cell
// searches (MapClass::NearByLocation, TechnoClass::NearbyLocation, both
// verified) are replayed with the arguments the disassembly passes.
// VERIFIES 0x73E5E0
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ground/groundtype.h"
#include "housetype/housetypeclass.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "spawn/slavemanagerclass.h"

#include <cstdio>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

struct DockAsk
{
	DynamicVectorClass<BuildingTypeClass *> const * Types;
	int Unknown2;
	int Unknown3;
	int ScenarioInit;
};

struct Harvester : FakeUnit
{
	double GetStoragePercentage() const override { return Storage; }
	CellStruct * ScanForTiberium(CellStruct * result, int range, int unknown) const override
	{
		Scans.push_back(range);
		ScanUnknown = unknown;
		*result = Ore;
		return result;
	}
	BuildingClass * TryNearestDockBuilding(DynamicVectorClass<BuildingTypeClass *> const * types, int unknown2,
		int unknown3) override
	{
		Docks.push_back(DockAsk{types, unknown2, unknown3, Unsorted::ScenarioInit});
		if (types == &RulesClass::Instance->RepairBay) {
			return RepairBay;
		}
		return unknown3 == 0 ? Near : Any;
	}
	RadioCommand SendCommand(RadioCommand command, TechnoClass * target) override
	{
		Sent.push_back(target);
		LastCommand = command;
		return Answer;
	}
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		Destinations.push_back(destination);
		DestinationFlag = unknown;
		Destination = destination;
	}
	void QueueMission(Mission mission, bool start) override
	{
		Queued.push_back(mission);
		QueueStart = start;
	}

	double Storage = 0.0;
	CellStruct Ore{};
	mutable std::vector<int> Scans;
	mutable int ScanUnknown = -1;
	std::vector<DockAsk> Docks;
	BuildingClass * Near = nullptr;
	BuildingClass * Any = nullptr;
	BuildingClass * RepairBay = nullptr;
	std::vector<TechnoClass *> Sent;
	RadioCommand LastCommand = RadioCommand::AnswerInvalid;
	RadioCommand Answer = RadioCommand::AnswerNegative;
	std::vector<AbstractClass *> Destinations;
	bool DestinationFlag = false;
	std::vector<Mission> Queued;
	bool QueueStart = true;
};

// A dock whose coordinates are its Location.
struct Dock : FakeBuilding
{
	CoordStruct * GetCoords(CoordStruct * coords) const override
	{
		*coords = Location;
		return coords;
	}
};

BuildingTypeClass & RefineryType()
{
	static BuildingTypeClass * type = [] {
		BuildingTypeClass * const made = new BuildingTypeClass;
		made->ArrayIndex = 3;
		made->Refinery = true;
		made->QueueingCell = Point2D{1, 2};
		return made;
	}();
	return *type;
}

struct Rig
{
	HouseTypeClass Country;
	HouseClass House;
	UnitTypeClass Type;
	Harvester Unit;
	Motor Loco;

	Rig()
	{
		House.Type = &Country;
		House.ArrayIndex = 0;
		Type.ArrayIndex = 0;
		Type.Harvester = true;
		Type.Dock.AddItem(&RefineryType());
		House.OwnedBuildingTypes.Increment(3);
		Unit.Type = &Type;
		Unit.Owner = &House;
		Place(Unit, Centre(5, 5));
		Unit.CurrentMission = Mission::Harvest;
		Unit.QueuedMission = Mission::None;
		Loco.RefCount = 5;
		// A locomotor of no teleport kind: the search for ore asks it for
		// its class id unchecked (FIX UnitHarvestNoPersist).
		Unit.Locomotor = &Loco;
		// Linked as the game's locomotors are: the base's slot 6 (0x55ACA0)
		// answers the linked object's Location, read unchecked.
		Loco.LinkedTo = &Unit;
	}
	~Rig()
	{
		Loco.LinkedTo = nullptr;
		Unit.Locomotor = nullptr;
		Unit.Destination = nullptr;
		Unit.ArchiveTarget = nullptr;
		RetireVehicle(Unit);
	}

	// The 0-2 frames the next draw gives.
	static int NextChance()
	{
		Randomizer copy = ScenarioClass::Instance->Random;
		return copy.RandomRanged(0, 2);
	}
	void Clear()
	{
		Unit.Scans.clear();
		Unit.ScanUnknown = -1;
		Unit.Docks.clear();
		Unit.Sent.clear();
		Unit.Destinations.clear();
		Unit.Queued.clear();
	}
};

CellClass * CellAt(int x, int y)
{
	return MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(x), static_cast<short>(y)});
}

bool Same(CellStruct const & a, CellStruct const & b)
{
	return a.X == b.X && a.Y == b.Y;
}

void TestEarly()
{
	Rig r;
	// A slave miner with its manager: Relocate (the owner has no
	// destination and is no building: Guard queued, the manager ready).
	r.Type.ResourceGatherer = true;    // +0x5EC
	r.Type.ResourceDestination = true; // +0x5ED
	SlaveManagerClass manager;
	manager.Owner = &r.Unit;
	manager.State = SlaveManagerClass::Scanning;
	manager.LastScanFrame = 0;
	r.Unit.SlaveManager = &manager;
	int chance = Rig::NextChance();
	int result = r.Unit.UnitClass::Mission_Harvest();
	Check("slave miner: rate and chance", result == 450 + chance);
	Check("slave miner: relocated", manager.State == SlaveManagerClass::Ready
		&& manager.LastScanFrame == Unsorted::CurrentFrame && r.Unit.Queued == std::vector<Mission>{Mission::Guard});
	r.Unit.SlaveManager = nullptr;
	r.Type.ResourceGatherer = false;
	r.Type.ResourceDestination = false;

	// Neither harvester nor weeder: 450, no draw.
	r.Clear();
	r.Type.Harvester = false;
	Randomizer const before = ScenarioClass::Instance->Random;
	Check("no harvester: 450", r.Unit.UnitClass::Mission_Harvest() == 450 && r.Unit.Queued.empty());
	Randomizer copy = before;
	Check("no harvester: no draw", copy.Random() == Randomizer(ScenarioClass::Instance->Random).Random());
	r.Type.Harvester = true;

	// No dock type, a computer house: Guard; a human house: Guard (no
	// dock in the loop).
	r.Clear();
	r.Type.Dock.Clear();
	Check("no dock type: 1", r.Unit.UnitClass::Mission_Harvest() == 1 && r.Unit.Queued == std::vector<Mission>{Mission::Guard}
		&& !r.Unit.QueueStart);
	r.Clear();
	r.House.IsHumanPlayer = true;
	Check("no dock type, human: 1", r.Unit.UnitClass::Mission_Harvest() == 1
		&& r.Unit.Queued == std::vector<Mission>{Mission::Guard});
	r.House.IsHumanPlayer = false;
	r.Type.Dock.AddItem(&RefineryType());

	// A dock type its house owns none of.
	r.Clear();
	r.House.OwnedBuildingTypes.Decrement(3);
	r.Unit.MissionStatus = 3;
	Check("no dock owned: Guard", r.Unit.UnitClass::Mission_Harvest() == 1
		&& r.Unit.Queued == std::vector<Mission>{Mission::Guard} && r.Unit.MissionStatus == 3);
}

void TestLookForOre()
{
	Rig r;
	CellStruct const none = Jumpjet_NoCell;

	// Full: off to a dock.
	r.Unit.Storage = 1.0;
	Check("0 full: 1", r.Unit.UnitClass::Mission_Harvest() == 1 && r.Unit.MissionStatus == 2 && r.Unit.Scans.empty());

	// With an archive target: it is gone back to; MoveToTiberium then
	// finds a destination set and answers false (no scan); not useless.
	r.Clear();
	r.Unit.MissionStatus = 0;
	r.Unit.Storage = 0.5;
	r.Unit.IsUseless = true;
	CellClass * const back = CellAt(9, 9);
	r.Unit.ArchiveTarget = back;
	int chance = Rig::NextChance();
	int result = r.Unit.UnitClass::Mission_Harvest();
	Check("0 archive: rate", result == 450 + chance);
	Check("0 archive: gone back", r.Unit.Destinations == std::vector<AbstractClass *>{back} && r.Unit.DestinationFlag
		&& r.Unit.ArchiveTarget == nullptr && r.Unit.Scans.empty());
	Check("0 archive: not useless, still 0", !r.Unit.IsUseless && r.Unit.MissionStatus == 0 && !r.Unit.IsHarvesting);

	// Ore under it (long scan 8192 / 256 = 32 cells, no archive: true).
	r.Clear();
	r.Unit.Destination = nullptr;
	r.Unit.Ore = CellStruct{5, 5};
	r.Unit.Animation.Value = 4;
	r.Unit.Animation.Rate = 0;
	r.Unit.Animation.Timer.TimeLeft = 0;
	Check("0 on ore: 1", r.Unit.UnitClass::Mission_Harvest() == 1);
	Check("0 on ore: scanned", r.Unit.Scans == std::vector<int>{32} && r.Unit.ScanUnknown == 1);
	Check("0 on ore: loading", r.Unit.IsHarvesting && r.Unit.MissionStatus == 1 && r.Unit.Animation.Value == 0
		&& r.Unit.Animation.Rate == 2 && r.Unit.Animation.Timer.TimeLeft == 2
		&& r.Unit.Animation.Timer.StartTime == Unsorted::CurrentFrame);

	// Ore elsewhere: it heads there.
	r.Clear();
	r.Unit.MissionStatus = 0;
	r.Unit.IsUseless = true;
	r.Unit.Ore = CellStruct{8, 5};
	chance = Rig::NextChance();
	result = r.Unit.UnitClass::Mission_Harvest();
	Check("0 ore elsewhere: rate", result == 450 + chance && r.Unit.MissionStatus == 0);
	Check("0 ore elsewhere: heading there", r.Unit.Destinations == std::vector<AbstractClass *>{CellAt(8, 5)}
		&& !r.Unit.IsUseless && !r.Unit.IsHarvesting);

	// No ore: useless, its house short of ore, 105.
	r.Clear();
	r.Unit.Destination = nullptr;
	r.Unit.Ore = none;
	Check("0 no ore: 105", r.Unit.UnitClass::Mission_Harvest() == 105);
	Check("0 no ore: useless", r.Unit.MissionStatus == 4 && r.Unit.IsUseless && r.House.IsTiberiumShort);

	// A teleport locomotor with a destination drops it, then finds the ore
	// under it; the IPersist reference is given back.
	r.Clear();
	r.House.IsTiberiumShort = false;
	r.Unit.MissionStatus = 0;
	r.Unit.Destination = CellAt(2, 2);
	r.Loco.Id = ClassID{0x4A582747u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	r.Unit.Locomotor = &r.Loco;
	r.Unit.Ore = CellStruct{5, 5};
	Check("0 teleport: 1", r.Unit.UnitClass::Mission_Harvest() == 1 && r.Unit.MissionStatus == 1);
	Check("0 teleport: destination dropped", r.Unit.Destinations == std::vector<AbstractClass *>{nullptr}
		&& r.Unit.Scans == std::vector<int>{32} && r.Loco.RefCount == 5);
	// Another locomotor keeps the destination (MoveToTiberium: false).
	r.Clear();
	r.Unit.MissionStatus = 0;
	r.Unit.Destination = CellAt(2, 2);
	r.Loco.Id = ClassID{};
	chance = Rig::NextChance();
	result = r.Unit.UnitClass::Mission_Harvest();
	Check("0 other locomotor: kept", result == 450 + chance && r.Unit.Destinations.empty()
		&& r.Unit.Destination == CellAt(2, 2) && r.Unit.Scans.empty() && r.Loco.RefCount == 5);

	// A weeder (full or not) looks for weeds: none on this ground; no
	// shortage of ore for its house. The weed search asks the locomotor
	// for the destination (FootClass 0x4D4F30, unchecked): it keeps the
	// rig's.
	r.Clear();
	r.Unit.Destination = nullptr;
	r.Unit.MissionStatus = 0;
	r.Unit.Storage = 1.0;
	r.Unit.IsUseless = false;
	r.Type.Harvester = false;
	r.Type.Weeder = true;
	Check("0 weeder, no weeds: 105", r.Unit.UnitClass::Mission_Harvest() == 105 && r.Unit.MissionStatus == 4
		&& r.Unit.IsUseless && !r.House.IsTiberiumShort && r.Unit.Scans.empty());
}

void TestLoad()
{
	Rig r;
	RulesClass::Instance->HarvesterLoadRate = 7; // +0x1520
	r.Unit.MissionStatus = 1;
	r.Unit.IsHarvesting = true;

	// The animation not running: started at HarvesterLoadRate; stage 0.
	r.Unit.Animation.Rate = 0;
	r.Unit.Animation.Value = 6;
	Check("1 start: 1", r.Unit.UnitClass::Mission_Harvest() == 1 && r.Unit.MissionStatus == 1);
	Check("1 start: animation", r.Unit.Animation.Value == 0 && r.Unit.Animation.Rate == 7
		&& r.Unit.Animation.Timer.TimeLeft == 7 && r.Unit.Animation.Timer.StartTime == Unsorted::CurrentFrame);

	// Stage 8: still loading.
	r.Unit.Animation.Value = 8;
	Check("1 stage 8: 1", r.Unit.UnitClass::Mission_Harvest() == 1 && r.Unit.IsHarvesting && r.Unit.Scans.empty());

	// Stage 9 with a destination: Harvesting answers true.
	r.Unit.Animation.Value = 9;
	r.Unit.Destination = CellAt(2, 2);
	Check("1 harvesting: 1", r.Unit.UnitClass::Mission_Harvest() == 1 && r.Unit.IsHarvesting && r.Unit.MissionStatus == 1);

	// Done (clear ground: Harvesting false), full: off to a dock with the
	// best ore of the short scan (1536 / 256 = 6) remembered.
	r.Unit.Destination = nullptr;
	r.Unit.Animation.Value = 9;
	r.Unit.Storage = 1.0;
	r.Unit.Ore = CellStruct{8, 6};
	Check("1 full: 1", r.Unit.UnitClass::Mission_Harvest() == 1 && r.Unit.MissionStatus == 2 && !r.Unit.IsHarvesting);
	Check("1 full: ore remembered", r.Unit.Scans == std::vector<int>{6} && r.Unit.ScanUnknown == 0
		&& r.Unit.ArchiveTarget == CellAt(8, 6));
	// The zero cell: no archive target.
	// (Harvesting's false answer restarted the animation at rate 0: a
	// rate again, or the step starts loading anew.)
	r.Clear();
	r.Unit.MissionStatus = 1;
	r.Unit.Animation.Value = 9;
	r.Unit.Animation.Rate = 7;
	r.Unit.Ore = CellStruct{0, 0};
	Check("1 full, zero cell: no archive", r.Unit.UnitClass::Mission_Harvest() == 1 && r.Unit.ArchiveTarget == nullptr
		&& r.Unit.MissionStatus == 2);

	// Not full: ore under it, loading again.
	r.Clear();
	r.Unit.MissionStatus = 1;
	r.Unit.Animation.Value = 9;
	r.Unit.Animation.Rate = 7;
	r.Unit.Storage = 0.25;
	r.Unit.Ore = CellStruct{5, 5};
	Check("1 more ore here: 1", r.Unit.UnitClass::Mission_Harvest() == 1 && r.Unit.MissionStatus == 1
		&& r.Unit.IsHarvesting && r.Unit.Scans == std::vector<int>{6} && r.Unit.ScanUnknown == 0);
	// Ore elsewhere: heads there, still step 1.
	r.Clear();
	r.Unit.Animation.Value = 9;
	r.Unit.Animation.Rate = 7;
	r.Unit.Ore = CellStruct{8, 6};
	Check("1 ore elsewhere: 1", r.Unit.UnitClass::Mission_Harvest() == 1 && r.Unit.MissionStatus == 1
		&& r.Unit.IsHarvesting && r.Unit.Destinations == std::vector<AbstractClass *>{CellAt(8, 6)});
	// No ore and no destination: archive target dropped, step 2.
	r.Clear();
	r.Unit.Destination = nullptr;
	r.Unit.ArchiveTarget = CellAt(3, 3);
	r.Unit.Animation.Value = 9;
	r.Unit.Animation.Rate = 7;
	r.Unit.Ore = Jumpjet_NoCell;
	Check("1 no ore: 1", r.Unit.UnitClass::Mission_Harvest() == 1 && r.Unit.MissionStatus == 2
		&& r.Unit.ArchiveTarget == nullptr && !r.Unit.IsHarvesting);
	RulesClass::Instance->HarvesterLoadRate = 2;
}

void TestDocks()
{
	RulesClass & rules = *RulesClass::Instance;
	rules.HarvesterTooFarDistance = 5;   // +0xD78
	rules.ChronoHarvTooFarDistance = 50; // +0xD7C
	Rig r;
	Dock near;
	near.Type = &RefineryType();
	near.Owner = &r.House;
	near.Location = Centre(7, 5); // 512 leptons away
	Dock far;
	far.Type = &RefineryType();
	far.Owner = &r.House;
	far.Location = Centre(12, 5); // 1792 leptons away

	// Near enough and linked: Enter next.
	r.Unit.MissionStatus = 2;
	r.Unit.Near = &near;
	r.Unit.Any = &near;
	r.Unit.Answer = RadioCommand::AnswerPositive;
	int chance = Rig::NextChance();
	int result = r.Unit.UnitClass::Mission_Harvest();
	Check("2 linked: rate", result == 450 + chance && r.Unit.MissionStatus == 3);
	Check("2 linked: asked", r.Unit.Docks.size() == 1 && r.Unit.Docks[0].Types == &r.Type.Dock
		&& r.Unit.Docks[0].Unknown2 == 0 && r.Unit.Docks[0].Unknown3 == 0
		&& r.Unit.Sent == std::vector<TechnoClass *>{&near} && r.Unit.LastCommand == RadioCommand::RequestLink);

	// Refused: any dock (with ScenarioInit raised); 512 is not past 0x300:
	// nothing more.
	r.Clear();
	r.Unit.MissionStatus = 2;
	r.Unit.Answer = RadioCommand::AnswerNegative;
	chance = Rig::NextChance();
	result = r.Unit.UnitClass::Mission_Harvest();
	Check("2 refused: rate, still 2", result == 450 + chance && r.Unit.MissionStatus == 2);
	Check("2 refused: any dock asked", r.Unit.Docks.size() == 2 && r.Unit.Docks[1].Unknown3 == 1
		&& r.Unit.Docks[1].ScenarioInit == 1 && r.Unit.Docks[0].ScenarioInit == 0 && Unsorted::ScenarioInit == 0
		&& r.Unit.Destinations.empty());

	// Too far (1792 > 5 x 256): not linked; the queueing cell (12 + 1, 5 +
	// 2) has its free spot as the destination.
	r.Clear();
	r.Unit.Near = &far;
	r.Unit.Any = &far;
	CellStruct spot{};
	CellStruct const none{0, 0};
	MapClass::Instance.NearByLocation(spot, CellStruct{13, 7}, 2, -1, static_cast<MovementZone>(0), false, 1, 1, false,
		false, false, true, none, false, false);
	result = r.Unit.UnitClass::Mission_Harvest();
	Check("2 too far: not linked", r.Unit.Sent.empty() && r.Unit.Docks.size() == 2);
	Check("2 too far: the queueing spot", !Same(spot, none)
		&& r.Unit.Destinations == std::vector<AbstractClass *>{MapClass::Instance.GetCellAt(spot)} && r.Unit.DestinationFlag);

	// A chrono miner reaches 50 cells; refused, it still goes to the spot.
	r.Clear();
	r.Unit.Destination = nullptr;
	r.Type.Teleporter = true; // +0xCD4
	result = r.Unit.UnitClass::Mission_Harvest();
	Check("2 chrono: linked asked", r.Unit.Sent == std::vector<TechnoClass *>{&far});
	Check("2 chrono: the spot", r.Unit.Destinations == std::vector<AbstractClass *>{MapClass::Instance.GetCellAt(spot)});

	// A chrono miner on its way with a dock: motion aborted, then the dock
	// steps (the destination is gone).
	r.Clear();
	r.Unit.Destination = CellAt(2, 2);
	result = r.Unit.UnitClass::Mission_Harvest();
	Check("2 chrono on its way: aborted", r.Unit.Docks.size() == 3 && r.Unit.Sent.size() == 1
		&& r.Unit.Destinations.size() == 1);
	// No dock to abort for: the destination stays, nothing more.
	r.Clear();
	r.Unit.Near = nullptr;
	r.Unit.Destination = CellAt(2, 2);
	chance = Rig::NextChance();
	result = r.Unit.UnitClass::Mission_Harvest();
	Check("2 chrono, no dock: kept", result == 450 + chance && r.Unit.Destination == CellAt(2, 2)
		&& r.Unit.Docks.size() == 1 && r.Unit.Sent.empty());
	// An ore harvester on its way: nothing asked.
	r.Clear();
	r.Type.Teleporter = false;
	chance = Rig::NextChance();
	result = r.Unit.UnitClass::Mission_Harvest();
	Check("2 on its way: rate", result == 450 + chance);
	Check("2 on its way: no dock asked", r.Unit.Docks.empty() && r.Unit.Destination == CellAt(2, 2));
	// No dock at all.
	r.Clear();
	r.Unit.Destination = nullptr;
	r.Unit.Any = nullptr;
	r.Unit.UnitClass::Mission_Harvest();
	Check("2 no dock: both asked, nothing", r.Unit.Docks.size() == 2 && r.Unit.Destinations.empty()
		&& r.Unit.MissionStatus == 2);
}

// A WaterBound refinery: its type's SpeedType is 5 (Float).
BuildingTypeClass & WaterRefineryType()
{
	static BuildingTypeClass * type = [] {
		BuildingTypeClass * const made = new BuildingTypeClass;
		made->ArrayIndex = 4;
		made->Refinery = true;
		made->QueueingCell = Point2D{1, 2};
		made->SpeedType = 5;
		return made;
	}();
	return *type;
}

// LIBRARY Delta4 (Phobos 0.4): an amphibious harvester waiting for a
// WaterBound refinery looks for the spot near its queueing cell as it
// moves itself (SpeedType, MovementZone); gamemd as a wheeled unit in the
// Normal zone.
void TestWaterDock()
{
	RulesClass & rules = *RulesClass::Instance;
	rules.HarvesterTooFarDistance = 5;
	Rig r;
	r.Type.SpeedType = 6;    // Amphibious
	r.Type.MovementZone = 5; // Amphibious
	Dock far;
	far.Type = &WaterRefineryType();
	far.Owner = &r.House;
	far.Location = Centre(12, 5); // 1792 leptons away
	r.Unit.Near = &far;
	r.Unit.Any = &far;
	r.Unit.Answer = RadioCommand::AnswerNegative;

	// Water around the queueing cell (13, 7); the amphibious speed passes
	// clear ground and water, the wheeled one (the world's) only ground.
	GroundType::Data const savedWater = GroundType::Array[static_cast<int>(LandType::Water)];
	float const savedClear = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[6];
	GroundType::Array[static_cast<int>(LandType::Water)].Cost[6] = 1.0f;
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[6] = 1.0f;
	for (int x = 11; x <= 15; ++x) {
		for (int y = 5; y <= 9; ++y) {
			CellAt(x, y)->Land = LandType::Water;
		}
	}
	CellStruct const none{0, 0};
	CellStruct const queue{13, 7};
	CellStruct wheel{};
	MapClass::Instance.NearByLocation(wheel, queue, 2, -1, static_cast<MovementZone>(0), false, 1, 1, false, false,
		false, true, none, false, false);
	CellStruct afloat{};
	MapClass::Instance.NearByLocation(afloat, queue, 6, -1, static_cast<MovementZone>(5), false, 1, 1, false, false,
		false, true, none, false, false);
	Check("water dock: the wheeled spot is on land, the amphibious one on the water",
		!Same(wheel, none) && CellAt(wheel.X, wheel.Y)->Land != LandType::Water
		&& !Same(afloat, none) && CellAt(afloat.X, afloat.Y)->Land == LandType::Water);

	auto const run = [&r](char const * name, CellStruct const & expected) {
		r.Clear();
		r.Unit.Destination = nullptr;
		r.Unit.MissionStatus = 2;
		r.Unit.UnitClass::Mission_Harvest();
		Check(name, r.Unit.Sent.empty()
			&& r.Unit.Destinations == std::vector<AbstractClass *>{MapClass::Instance.GetCellAt(expected)});
	};
	Library::Clear();
	run("water dock: gamemd, the wheeled spot", wheel);
	Library::Select(Library::Id::Delta3);
	run("water dock: Delta3 as gamemd", wheel);
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	run("water dock: Delta4, its own spot", afloat);
	r.Type.MovementZone = 0;
	run("water dock: Delta4, a harvester of the Normal zone: the wheeled spot", wheel);
	r.Type.MovementZone = 5;
	far.Type = &RefineryType();
	run("water dock: Delta4, a refinery that is not WaterBound: the wheeled spot", wheel);
	Library::Clear();

	for (int x = 11; x <= 15; ++x) {
		for (int y = 5; y <= 9; ++y) {
			CellAt(x, y)->Land = LandType::Clear;
		}
	}
	GroundType::Array[static_cast<int>(LandType::Water)] = savedWater;
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[6] = savedClear;
	r.Unit.Destination = nullptr;
}

void TestEnterAndUseless()
{
	Rig r;
	r.Unit.MissionStatus = 3;
	Check("3: Enter", r.Unit.UnitClass::Mission_Harvest() == 1 && r.Unit.Queued == std::vector<Mission>{Mission::Enter});

	// Useless, a repair bay: Repair then Guard.
	Dock bay;
	bay.Type = &RefineryType();
	r.Clear();
	r.Unit.MissionStatus = 4;
	r.Unit.IsUseless = true;
	r.Unit.RepairBay = &bay;
	int chance = Rig::NextChance();
	int result = r.Unit.UnitClass::Mission_Harvest();
	Check("4 repair: rate", result == 450 + chance);
	Check("4 repair: Repair, Guard", r.Unit.Queued == std::vector<Mission>{Mission::Repair, Mission::Guard}
		&& r.Unit.Docks.size() == 1 && r.Unit.Docks[0].Types == &RulesClass::Instance->RepairBay
		&& r.Unit.Docks[0].Unknown3 == 1 && r.Unit.Destinations.empty());
	// No bay: Hunt then Guard.
	r.Clear();
	r.Unit.RepairBay = nullptr;
	r.Unit.UnitClass::Mission_Harvest();
	Check("4 no bay: Hunt, Guard", r.Unit.Queued == std::vector<Mission>{Mission::Hunt, Mission::Guard});
	// Not useless: Guard only.
	r.Clear();
	r.Unit.IsUseless = false;
	r.Unit.UnitClass::Mission_Harvest();
	Check("4 not useless: Guard", r.Unit.Queued == std::vector<Mission>{Mission::Guard} && r.Unit.Docks.empty());

	// On a refinery: off it to the nearby spot.
	Game::IsActive = true; // GetBuilding looks only while the game runs
	Dock refinery;
	refinery.Type = &RefineryType();
	refinery.Owner = &r.House;
	refinery.Location = Centre(5, 5);
	world->At(5, 5).FirstObject = &refinery;
	CellStruct near{};
	r.Unit.NearbyLocation(&near, &refinery); // 0x703590, replayed
	r.Clear();
	r.Unit.UnitClass::Mission_Harvest();
	Check("4 on a refinery: off it", r.Unit.Destinations == std::vector<AbstractClass *>{MapClass::Instance.GetCellAt(near)}
		&& r.Unit.DestinationFlag && r.Unit.Queued == std::vector<Mission>{Mission::Guard});
	world->At(5, 5).FirstObject = nullptr;
	Game::IsActive = false;

	// Past the steps: the rate only.
	r.Clear();
	r.Unit.MissionStatus = 5;
	chance = Rig::NextChance();
	Check("5: rate only", r.Unit.UnitClass::Mission_Harvest() == 450 + chance && r.Unit.Queued.empty());
}

} // namespace

int main()
{
	RulesToTheEnd(); // building types die announcing themselves to the rules
	static World w;
	world = &w;
	MissionControlClass & harvest = MissionControlClass::Array[static_cast<int>(Mission::Harvest)];
	MissionControlClass const saved = harvest;
	harvest.Rate = 0.5;

	TestEarly();
	TestLookForOre();
	TestLoad();
	TestDocks();
	TestWaterDock();
	TestEnterAndUseless();

	harvest = saved;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
