// The slave miner's manager at work (wave 23b, upper range): its frame
// (Update), the slaves' frame (UpdateSlaves), the miner's frame
// (UpdateMiner) and the slaves put down at home (DeploySlaves), on the wave
// 10a world at frame 100.
//
// Expected values by hand from the disassembly. [General] as the test sets
// it: SlaveMinerSlaveScan 4096 (16 cells), SlaveMinerLongScan 20480 (80),
// SlaveMinerShortScan 1280 (5), SlaveMinerScanCorrection 768 (3) and
// ApproachTargetResetMultiplier 3. The distances (Magnitude, the game's
// table square root truncated) are picked clear of whole numbers: sqrt 8 is
// 2, sqrt 10 is 3, sqrt 17 is 4, sqrt 20 is 4; a whole square root (9, 49)
// only decides where either neighbour gives the same answer. The miner
// stands at cell (5, 5), so a
// vehicle miner's home (HomeCell, separately verified) is (5, 5), as is a
// 1 x 1 base's. The deploy cells come from the map's search
// (NearByDeployCell, separately verified, replayed as
// w22a_slaverelocate_test does); where a distance matters the test first
// checks the search gives the ore cell itself, every cell being free. The
// slaves and miners answer their ore scans (slot 206) as the test says.
// For DeploySlaves cell (5, 5) has its quarters 2 and 3 taken
// (OccupationFlags 0x0C), so its one free infantry spot is the south-east
// quarter: (5 * 256 + 192, 5 * 256 + 192, 0) = (1472, 1472, 0). A vehicle
// miner deploys (UnitClass::TryToDeploy, separately verified) by turning:
// it faces 0x4000 (64 of 256) and its yard's deploy facing is 96.
#include "w10a_world.h"

#include "runtime/fixes.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/initialvalues.h"
#include "infantrytype/infantrytypeclass.h"
#include "mission/missioncontrolclass.h"
#include "spawn/slavemanagerclass.h"
#include "unittype/unittypeclass.h"

#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

int unlimboCount = 0;

CoordStruct Centre(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

bool At(CoordStruct const & a, int x, int y, int z)
{
	return a.X == x && a.Y == y && a.Z == z;
}

bool Same(CellStruct a, CellStruct b)
{
	return a.X == b.X && a.Y == b.Y;
}

// The deploy-cell search the disassembly makes, replayed (w22a).
CellStruct Replay(CellStruct cell, int width, int height, CellStruct ownerCell)
{
	MapClass const & map = MapClass::Instance;
	int const zone = map.GetMovementZoneType(ownerCell, static_cast<MovementZone>(0), false);
	CellStruct found;
	map.NearByLocation(found, cell, 1, zone, static_cast<MovementZone>(0), false, width, height, true, false, false,
		false, cell, false, true);
	if (found.X == 0 && found.Y == 0) {
		return found;
	}
	if (width > 2) {
		++found.X;
	}
	if (height > 2) {
		++found.Y;
	}
	return found;
}

// The slaves' type: CreateObject (slot 35) hands out the test's product.
class SlaveKind : public InfantryTypeClass
{
public:
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		++Asked;
		LastOwner = owner;
		return Product;
	}
	int Asked = 0;
	HouseClass * LastOwner = nullptr;
	ObjectClass * Product = nullptr;
};

// The yard a vehicle miner deploys into: placeable.
struct Yard : BuildingTypeClass
{
	bool CanPlaceHere(CellStruct *, HouseClass *) const override { return true; }
};

SlaveKind * slaveKind = nullptr;
UnitTypeClass * minerType = nullptr;
Yard * yard = nullptr;
BuildingTypeClass * baseType = nullptr;
HouseClass * house = nullptr;

// A slave: its ore scan, load, scatter and guard are the test's; its
// Unlimbo notes the order.
class Slave : public FakeInfantry
{
public:
	Slave()
	{
		Type = slaveKind;
		CurrentMission = Mission::Sleep;
		QueuedMission = Mission::None;
	}
	CellStruct * ScanForTiberium(CellStruct * result, int range, int unknown) const override
	{
		++Scans;
		LastScanRange = range;
		LastScanUnknown = unknown;
		*result = Ore;
		return result;
	}
	double GetStoragePercentage() const override { return Share; }
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		++Scatters;
		LastScatterFrom = coords;
		LastScatterFlags = ignoreMission && ignoreDestination;
	}
	bool Unlimbo(CoordStruct const & coords, DirType facing) override
	{
		Order = ++unlimboCount;
		return FakeInfantry::Unlimbo(coords, facing);
	}
	void Guard() override { ++Guards; }
	CellStruct Ore{0, 0};
	double Share = 0.0;
	mutable int Scans = 0;
	mutable int LastScanRange = -1;
	mutable int LastScanUnknown = -1;
	int Scatters = 0;
	CoordStruct LastScatterFrom{};
	bool LastScatterFlags = false;
	int Order = 0;
	int Guards = 0;
};

// A vehicle miner's locomotor: standing still; its turns are counted.
struct Wheels : FakeLocomotion
{
	bool OPENYR_SYSTEM_CALL Is_Moving() override { return false; }
	bool OPENYR_SYSTEM_CALL Is_Moving_Now() override { return false; }
	void OPENYR_SYSTEM_CALL Do_Turn(DirStruct) override { ++Turns; }
	void OPENYR_SYSTEM_CALL Mark_All_Occupation_Bits(MarkType) override {}
	int Turns = 0;
};

// The ore scans of a miner: the near one (unknown 0) and the far one
// (unknown 1) answered as the test says, each call noted.
struct Scans
{
	CellStruct Near{0, 0};
	CellStruct Far{0, 0};
	std::vector<int> Ranges;
	std::vector<int> Unknowns;
	CellStruct * Answer(CellStruct * result, int range, int unknown)
	{
		Ranges.push_back(range);
		Unknowns.push_back(unknown);
		*result = unknown != 0 ? Far : Near;
		return result;
	}
};

// A vehicle miner at (5, 5) facing 64, deploying into the yard.
class Miner : public FakeUnit
{
public:
	Miner()
	{
		Type = minerType;
		Owner = house;
		Location = Centre(5, 5);
		PrimaryFacing.StartFacing = DirStruct{0x4000, 0};
		PrimaryFacing.DesiredFacing = DirStruct{0x4000, 0};
		PrimaryFacing.RotationTimer.TimeLeft = 0;
		Locomotor = &Motor;
		CurrentMission = Mission::Sleep;
		QueuedMission = Mission::None;
	}
	~Miner()
	{
		Locomotor = nullptr;
		RetireVehicle(*this);
	}
	bool CanDeploySlashUnload() const override { return CanDeploy; }
	bool Mark(MarkType) override { return true; }
	RadioCommand SendToFirstLink(RadioCommand) override { return RadioCommand::AnswerPositive; }
	CellStruct * ScanForTiberium(CellStruct * result, int range, int unknown) const override
	{
		return Look.Answer(result, range, unknown);
	}
	bool CanDeploy = false;
	mutable Scans Look;
	Wheels Motor;
};

// A 1 x 1 base at (5, 5).
class Base : public FakeBuilding
{
public:
	Base()
	{
		Type = baseType;
		Owner = house;
		Location = Centre(5, 5);
		CurrentMission = Mission::Guard;
		QueuedMission = Mission::None;
	}
	~Base() { Retire(*this); }
	CellStruct * ScanForTiberium(CellStruct * result, int range, int unknown) const override
	{
		return Look.Answer(result, range, unknown);
	}
	mutable Scans Look;
};

// A manager of `owner` over up to four nodes.
struct Crew
{
	explicit Crew(TechnoClass * owner) : Lent(Manager.SlaveNodes)
	{
		Manager.Owner = owner;
		Manager.SlaveType = slaveKind;
		Manager.RegenRate = 50;
		Manager.ReloadRate = 70;
		Manager.LastScanFrame = 7;
		for (int i = 0; i < 4; ++i) {
			Pointers[i] = &Nodes[i];
		}
		Manager.SlaveNodes.Items = Pointers;
		Manager.SlaveNodes.Capacity = 4;
	}
	// `count` nodes in use.
	void Use(int count) { Manager.SlaveNodes.Count = count; }
	SlaveManagerClass Manager{};
	SlaveControl Nodes[4]{};
	SlaveControl * Pointers[4]{};
	LentNodes<SlaveControl *> Lent;
};

bool Timer(CDTimerClass const & timer, int start, int left)
{
	return timer.StartTime == start && timer.TimeLeft == left;
}

// VERIFIES 0x6AF6C0
void TestUpdateSlaves()
{
	Unsorted::CurrentFrame = 100;
	FakeFoot miner(AbstractType::Unit);
	miner.Location = Centre(5, 5);
	miner.Owner = house;

	// Looking for ore: found, the slave is sent there and moves on.
	{
		Crew crew(&miner);
		Slave slave;
		slave.Location = Centre(6, 6);
		slave.Ore = CellStruct{9, 9};
		crew.Nodes[0] = SlaveControl{&slave, SlaveControl::ScanningForTiberium, {}};
		crew.Use(1);
		crew.Manager.UpdateSlaves();
		Check("scan: 16 cells, 0", slave.Scans == 1 && slave.LastScanRange == 16 && slave.LastScanUnknown == 0);
		Check("scan, ore: sent there, Move", slave.DestinationsSet == 1 && slave.LastDestinationSet == &world.At(9, 9)
			&& slave.QueuedMission == Mission::Move && crew.Nodes[0].State == SlaveControl::MovingToTiberium);
		// None: its archive target dropped, sent home.
		slave.Ore = CellStruct{0, 0};
		slave.ArchiveTarget = &world.At(3, 3);
		slave.QueuedMission = Mission::None;
		crew.Nodes[0].State = SlaveControl::ScanningForTiberium;
		crew.Manager.UpdateSlaves();
		Check("scan, none: home", slave.ArchiveTarget == nullptr && slave.LastDestinationSet == &world.At(5, 5)
			&& slave.QueuedMission == Mission::Move && crew.Nodes[0].State == SlaveControl::BringingItBack);
	}
	// On the way: on ore land it harvests; without a destination it looks
	// again; else it goes on.
	{
		Crew crew(&miner);
		Slave slave;
		slave.Location = Centre(6, 6);
		slave.Destination = &world.At(6, 6);
		crew.Nodes[0] = SlaveControl{&slave, SlaveControl::MovingToTiberium, {}};
		crew.Use(1);
		crew.Manager.UpdateSlaves();
		Check("moving, a destination: on", crew.Nodes[0].State == SlaveControl::MovingToTiberium
			&& slave.QueuedMission == Mission::None);
		world.At(6, 6).Land = LandType::Tiberium;
		crew.Manager.UpdateSlaves();
		Check("moving, on ore: Harvest", crew.Nodes[0].State == SlaveControl::Harvesting
			&& slave.QueuedMission == Mission::Harvest);
		world.At(6, 6).Land = LandType::Clear;
		slave.Destination = nullptr;
		crew.Nodes[0].State = SlaveControl::MovingToTiberium;
		crew.Manager.UpdateSlaves();
		Check("moving, arrived off ore: looks again", crew.Nodes[0].State == SlaveControl::ScanningForTiberium);
	}
	// Harvesting: full, home with the cell kept; off ore, Guard; no longer
	// harvesting, it looks again.
	{
		Crew crew(&miner);
		Slave slave;
		slave.Location = Centre(6, 6);
		world.At(6, 6).Land = LandType::Tiberium;
		slave.Share = 1.0;
		crew.Nodes[0] = SlaveControl{&slave, SlaveControl::Harvesting, {}};
		crew.Use(1);
		crew.Manager.UpdateSlaves();
		Check("full: home, the cell kept", slave.ArchiveTarget == &world.At(6, 6)
			&& slave.LastDestinationSet == &world.At(5, 5) && slave.QueuedMission == Mission::Move
			&& crew.Nodes[0].State == SlaveControl::BringingItBack);
		slave.Share = 0.5;
		slave.QueuedMission = Mission::None;
		slave.CurrentMission = Mission::Harvest;
		crew.Nodes[0].State = SlaveControl::Harvesting;
		crew.Manager.UpdateSlaves();
		Check("harvesting: on", crew.Nodes[0].State == SlaveControl::Harvesting && slave.QueuedMission == Mission::None);
		slave.CurrentMission = Mission::Guard;
		crew.Manager.UpdateSlaves();
		Check("not harvesting: looks again, nothing queued", crew.Nodes[0].State == SlaveControl::ScanningForTiberium
			&& slave.QueuedMission == Mission::None);
		world.At(6, 6).Land = LandType::Clear;
		slave.CurrentMission = Mission::Sleep;
		crew.Nodes[0].State = SlaveControl::Harvesting;
		crew.Manager.UpdateSlaves();
		Check("off ore: Guard, looks again", crew.Nodes[0].State == SlaveControl::ScanningForTiberium
			&& slave.QueuedMission == Mission::Guard);
	}
	// Bringing it back: at home without a destination it unloads and
	// leaves the map, Respawning for ReloadRate.
	{
		Crew crew(&miner);
		Slave slave;
		slave.Location = Centre(5, 5);
		crew.Nodes[0] = SlaveControl{&slave, SlaveControl::BringingItBack, {}};
		crew.Use(1);
		crew.Manager.UpdateSlaves();
		Check("home: off the map, Respawning 70", slave.Limbos == 1 && slave.DestinationsSet == 0
			&& crew.Nodes[0].State == SlaveControl::Respawning && Timer(crew.Nodes[0].RespawnTimer, 100, 70));
	}
	// Elsewhere, or with a destination: sent home without one, or with
	// one more than 3 cells (as a short Magnitude) from home.
	{
		Crew crew(&miner);
		Slave slave;
		crew.Nodes[0] = SlaveControl{&slave, SlaveControl::BringingItBack, {}};
		crew.Use(1);
		struct Case
		{
			char const * What;
			int X, Y;
			int DestinationX, DestinationY; // -1: none
			bool Sent;
		};
		Case const cases[] = {
			{"home, destination (4, 1) off, sqrt 17 is 4: sent home", 5, 5, 9, 6, true},
			{"home, destination (3, 1) off, sqrt 10 is 3: nothing", 5, 5, 8, 6, false},
			{"home, destination (-3, -1) off: nothing", 5, 5, 2, 4, false},
			{"home, destination (-1, -4) off: sent home", 5, 5, 4, 1, true},
			{"home, destination (2, 2) off, sqrt 8 is 2: nothing", 5, 5, 7, 7, false},
			{"away, no destination: sent home", 7, 7, -1, -1, true},
			{"away, destination (4, 1) off: sent home", 7, 7, 9, 6, true},
			{"away, destination (1, 3) off: nothing", 7, 7, 6, 8, false},
		};
		for (Case const & c : cases) {
			slave.Location = Centre(c.X, c.Y);
			slave.Destination = c.DestinationX < 0 ? nullptr : &world.At(c.DestinationX, c.DestinationY);
			slave.DestinationsSet = 0;
			slave.LastDestinationSet = nullptr;
			slave.QueuedMission = Mission::None;
			crew.Manager.UpdateSlaves();
			bool const sent = slave.DestinationsSet == 1 && slave.LastDestinationSet == &world.At(5, 5)
				&& slave.QueuedMission == Mission::Move;
			bool const left = slave.DestinationsSet == 0 && slave.QueuedMission == Mission::None;
			Check(c.What, (c.Sent ? sent : left) && slave.Limbos == 0
				&& crew.Nodes[0].State == SlaveControl::BringingItBack);
		}
		slave.Destination = nullptr;
	}
	// Respawning: healed to the type's Strength when the countdown is up.
	{
		Crew crew(&miner);
		Slave slave;
		slave.Health = 10;
		slave.EstimatedHealth = 11;
		crew.Nodes[0] = SlaveControl{&slave, SlaveControl::Respawning, {}};
		crew.Nodes[0].RespawnTimer.StartTime = 90;
		crew.Nodes[0].RespawnTimer.TimeLeft = 30;
		crew.Use(1);
		crew.Manager.UpdateSlaves();
		Check("respawning, 20 to go: nothing", slave.Health == 10 && crew.Nodes[0].State == SlaveControl::Respawning);
		crew.Nodes[0].RespawnTimer.StartTime = 70;
		crew.Manager.UpdateSlaves();
		Check("respawned: 150 both, Unknown", slave.Health == 150 && slave.EstimatedHealth == 150
			&& crew.Nodes[0].State == SlaveControl::Unknown);
		crew.Manager.UpdateSlaves();
		Check("Unknown: nothing", crew.Nodes[0].State == SlaveControl::Unknown && slave.Scans == 0 && slave.Limbos == 0);
	}
	// Dead: a new slave when the countdown is up (CreateSlave).
	{
		Crew crew(&miner);
		Slave fresh;
		slaveKind->Product = &fresh;
		slaveKind->Asked = 0;
		crew.Nodes[0] = SlaveControl{nullptr, SlaveControl::Dead, {}};
		crew.Nodes[0].RespawnTimer.StartTime = 90;
		crew.Nodes[0].RespawnTimer.TimeLeft = 30;
		crew.Use(1);
		crew.Manager.UpdateSlaves();
		Check("dead, 20 to go: nothing (the timer kept)", slaveKind->Asked == 0 && crew.Nodes[0].Slave == nullptr
			&& Timer(crew.Nodes[0].RespawnTimer, 90, 30));
		crew.Nodes[0].RespawnTimer.StartTime = 70;
		crew.Manager.UpdateSlaves();
		Check("dead, up: a slave made for the house, Unknown", slaveKind->Asked == 1 && slaveKind->LastOwner == house
			&& crew.Nodes[0].Slave == &fresh && fresh.Limbos == 1 && fresh.SlaveOwner == &miner
			&& crew.Nodes[0].State == SlaveControl::Unknown && Timer(crew.Nodes[0].RespawnTimer, 100, 0));
		fresh.SlaveOwner = nullptr;
		slaveKind->Product = nullptr;
	}
	// A node without a slave that is not Dead turns Dead (RegenRate 50);
	// with RegenRate 0 the new slave is made in the same pass. Every node
	// is gone through.
	{
		Crew crew(&miner);
		Slave fresh;
		Slave healed;
		healed.Health = 1;
		slaveKind->Product = &fresh;
		slaveKind->Asked = 0;
		crew.Nodes[0] = SlaveControl{nullptr, SlaveControl::Harvesting, {}};
		crew.Nodes[1] = SlaveControl{&healed, SlaveControl::Respawning, {}};
		crew.Nodes[1].RespawnTimer.StartTime = 0;
		crew.Nodes[1].RespawnTimer.TimeLeft = 1;
		crew.Use(2);
		crew.Manager.UpdateSlaves();
		Check("lost: Dead for 50, nothing made", crew.Nodes[0].State == SlaveControl::Dead
			&& Timer(crew.Nodes[0].RespawnTimer, 100, 50) && slaveKind->Asked == 0);
		Check("the next node too", healed.Health == 150 && crew.Nodes[1].State == SlaveControl::Unknown);
		crew.Manager.RegenRate = 0;
		crew.Nodes[0] = SlaveControl{nullptr, SlaveControl::BringingItBack, {}};
		crew.Manager.UpdateSlaves();
		Check("lost, RegenRate 0: made at once", slaveKind->Asked == 1 && crew.Nodes[0].Slave == &fresh
			&& crew.Nodes[0].State == SlaveControl::Unknown);
		fresh.SlaveOwner = nullptr;
		slaveKind->Product = nullptr;
	}
}

// VERIFIES 0x6B04C0
void TestDeploySlaves()
{
	Unsorted::CurrentFrame = 100;
	FakeFoot miner(AbstractType::Unit);
	miner.Location = Centre(5, 5);
	world.At(5, 5).OccupationFlags = 0x0C;
	Crew crew(&miner);
	Slave a;
	Slave b;
	Slave c;
	crew.Nodes[0] = SlaveControl{&a, SlaveControl::Unknown, {}};
	crew.Nodes[1] = SlaveControl{&b, SlaveControl::Harvesting, {}};
	crew.Nodes[2] = SlaveControl{&c, SlaveControl::Unknown, {}};
	crew.Nodes[3] = SlaveControl{nullptr, SlaveControl::Unknown, {}};
	// The empty Unknown node only under FIX DeploySlavesNullSlave (the
	// executable unlimboes through null).
	crew.Use(Fixes::Enabled ? 4 : 3);
	unlimboCount = 0;
	crew.Manager.DeploySlaves();
	Check("put down: the last first", c.Order == 1 && a.Order == 2 && b.Unlimbos == 0);
	Check("put down: the free spot, facing 0", a.Unlimbos == 1 && At(a.LastUnlimboCoords, 1472, 1472, 0)
		&& a.LastUnlimboFacing == static_cast<DirType>(0) && At(c.LastUnlimboCoords, 1472, 1472, 0));
	Check("put down: scattered from the miner, both flags", a.Scatters == 1 && At(a.LastScatterFrom, 1408, 1408, 0)
		&& a.LastScatterFlags && c.Scatters == 1 && b.Scatters == 0);
	Check("put down: looking for ore", crew.Nodes[0].State == SlaveControl::ScanningForTiberium
		&& crew.Nodes[2].State == SlaveControl::ScanningForTiberium && crew.Nodes[1].State == SlaveControl::Harvesting
		&& crew.Nodes[3].State == SlaveControl::Unknown);

	// Unlimbo refused: neither scattered nor moved on.
	crew.Nodes[0].State = SlaveControl::Unknown;
	crew.Nodes[2].State = SlaveControl::Unknown;
	a.UnlimboResult = false;
	crew.Manager.DeploySlaves();
	Check("refused: Unknown, not scattered", a.Unlimbos == 2 && a.Scatters == 1
		&& crew.Nodes[0].State == SlaveControl::Unknown && c.Unlimbos == 2 && c.Scatters == 2);
	a.UnlimboResult = true;

	// No spot: a vehicle in the cell, or every quarter taken.
	crew.Nodes[0].State = SlaveControl::Unknown;
	world.At(5, 5).OccupationFlags = 0x20;
	crew.Manager.DeploySlaves();
	world.At(5, 5).OccupationFlags = 0x1C;
	crew.Manager.DeploySlaves();
	Check("no spot: nobody", a.Unlimbos == 2 && crew.Nodes[0].State == SlaveControl::Unknown);
	world.At(5, 5).OccupationFlags = 0x0C;

	// Home in the zero cell: nobody.
	miner.Location = Centre(0, 0);
	crew.Manager.DeploySlaves();
	Check("home at the zero cell: nobody", a.Unlimbos == 2 && crew.Nodes[0].State == SlaveControl::Unknown);
	world.At(5, 5).OccupationFlags = 0;
}

// VERIFIES 0x6AFD60
void TestUpdateMiner()
{
	Unsorted::CurrentFrame = 100;
	// Ready: a base that is neither being sold nor built scans again.
	{
		Base base;
		Crew crew(&base);
		crew.Manager.State = SlaveManagerClass::Ready;
		base.CurrentMission = Mission::Selling;
		crew.Manager.UpdateMiner();
		base.CurrentMission = Mission::Construction;
		crew.Manager.UpdateMiner();
		Check("ready, selling or built: nothing", crew.Manager.State == SlaveManagerClass::Ready
			&& crew.Manager.LastScanFrame == 7);
		base.CurrentMission = Mission::Guard;
		crew.Manager.UpdateMiner();
		Check("ready base: scanning again", crew.Manager.State == SlaveManagerClass::ScanningAgain
			&& crew.Manager.LastScanFrame == 0x7FFFFFFF);
		Miner miner;
		Crew other(&miner);
		other.Manager.State = SlaveManagerClass::Ready;
		other.Manager.UpdateMiner();
		Check("ready vehicle: nothing", other.Manager.State == SlaveManagerClass::Ready && other.Manager.LastScanFrame == 7);
	}
	// Scanning: on its way already, Travelling; else the far ore and the
	// deploy cell by it (the yard's 2 x 2).
	{
		Miner miner;
		Crew crew(&miner);
		crew.Manager.State = SlaveManagerClass::Scanning;
		miner.Destination = &world.At(9, 9);
		crew.Manager.UpdateMiner();
		Check("scanning, on its way: Travelling, no scan", crew.Manager.State == SlaveManagerClass::Travelling
			&& crew.Manager.LastScanFrame == 0x7FFFFFFF && miner.Look.Ranges.empty());
		miner.Destination = nullptr;
		crew.Manager.State = SlaveManagerClass::Scanning;
		crew.Manager.UpdateMiner();
		Check("scanning, no ore: Ready now", crew.Manager.State == SlaveManagerClass::Ready
			&& crew.Manager.LastScanFrame == 100 && miner.Look.Ranges.size() == 1 && miner.Look.Ranges[0] == 80
			&& miner.Look.Unknowns[0] == 1 && miner.DestinationsSet == 0);
		miner.Look.Far = CellStruct{9, 5};
		crew.Manager.State = SlaveManagerClass::Scanning;
		crew.Manager.UpdateMiner();
		CellStruct const drop = Replay(CellStruct{9, 5}, 2, 2, CellStruct{5, 5});
		Check("scanning, ore: the search found a place", !Same(drop, CellStruct{0, 0}));
		Check("scanning, ore: sent to the deploy cell, Move, Travelling", miner.DestinationsSet == 1
			&& miner.LastDestinationSet == MapClass::Instance.GetCellAt(drop) && miner.QueuedMission == Mission::Move
			&& crew.Manager.State == SlaveManagerClass::Travelling && crew.Manager.LastScanFrame == 0x7FFFFFFF);
		miner.Look.Far = CellStruct{200, 200};
		crew.Manager.State = SlaveManagerClass::Scanning;
		crew.Manager.UpdateMiner();
		Check("scanning, ore off the map: no place, Ready now", miner.DestinationsSet == 1
			&& crew.Manager.State == SlaveManagerClass::Ready && crew.Manager.LastScanFrame == 100);
	}
	// Travelling and Deploying.
	{
		Miner miner;
		Crew crew(&miner);
		crew.Manager.State = SlaveManagerClass::Travelling;
		miner.Destination = &world.At(9, 9);
		crew.Manager.UpdateMiner();
		Check("travelling: on its way, nothing", crew.Manager.State == SlaveManagerClass::Travelling
			&& crew.Manager.LastScanFrame == 7);
		miner.Destination = nullptr;
		crew.Manager.RespawnTimer.StartTime = 3;
		crew.Manager.RespawnTimer.TimeLeft = 4;
		crew.Manager.UpdateMiner();
		Check("arrived, cannot deploy: Deploying, the timer 30", crew.Manager.State == SlaveManagerClass::Deploying
			&& crew.Manager.LastScanFrame == 0x7FFFFFFF && Timer(crew.Manager.RespawnTimer, 100, 30));
		crew.Manager.UpdateMiner();
		Check("deploying, cannot: Scanning", crew.Manager.State == SlaveManagerClass::Scanning
			&& crew.Manager.LastScanFrame == 0x7FFFFFFF);
		miner.CanDeploy = true;
		crew.Manager.State = SlaveManagerClass::Deploying;
		crew.Manager.UpdateMiner();
		Check("deploying, can: Working (turning)", crew.Manager.State == SlaveManagerClass::Working
			&& miner.IsDeploying && miner.Motor.Turns == 1);
		miner.IsDeploying = false;
		crew.Manager.State = SlaveManagerClass::Travelling;
		crew.Manager.LastScanFrame = 7;
		crew.Manager.UpdateMiner();
		Check("arrived, deploys: Working", crew.Manager.State == SlaveManagerClass::Working
			&& crew.Manager.LastScanFrame == 0x7FFFFFFF && miner.Motor.Turns == 2);
		Base base;
		Crew rest(&base);
		rest.Manager.State = SlaveManagerClass::Travelling;
		rest.Manager.UpdateMiner();
		Check("travelling base: Ready now", rest.Manager.State == SlaveManagerClass::Ready && rest.Manager.LastScanFrame == 100);
		rest.Manager.State = SlaveManagerClass::Deploying;
		rest.Manager.LastScanFrame = 7;
		Unsorted::CurrentFrame = 101;
		rest.Manager.UpdateMiner();
		Check("deploying base: Ready now", rest.Manager.State == SlaveManagerClass::Ready && rest.Manager.LastScanFrame == 101);
		Unsorted::CurrentFrame = 100;
	}
	// Working: a base in a state animation scans again; a vehicle no longer
	// deploying that guards travels.
	{
		Base base;
		Crew crew(&base);
		crew.Manager.State = SlaveManagerClass::Working;
		crew.Manager.UpdateMiner();
		Check("working base, BState 0: nothing", crew.Manager.State == SlaveManagerClass::Working);
		base.BState = 2;
		crew.Manager.UpdateMiner();
		Check("working base, BState 2: scanning again", crew.Manager.State == SlaveManagerClass::ScanningAgain
			&& crew.Manager.LastScanFrame == 0x7FFFFFFF);
		base.BState = 0;
		Miner miner;
		Crew other(&miner);
		other.Manager.State = SlaveManagerClass::Working;
		miner.CurrentMission = Mission::Guard;
		miner.IsDeploying = true;
		other.Manager.UpdateMiner();
		Check("working vehicle, deploying: nothing", other.Manager.State == SlaveManagerClass::Working);
		miner.IsDeploying = false;
		miner.CurrentMission = Mission::Move;
		other.Manager.UpdateMiner();
		Check("working vehicle, moving: nothing", other.Manager.State == SlaveManagerClass::Working);
		miner.CurrentMission = Mission::Guard;
		other.Manager.UpdateMiner();
		Check("working vehicle, guarding: Travelling", other.Manager.State == SlaveManagerClass::Travelling
			&& other.Manager.LastScanFrame == 0x7FFFFFFF);
	}
	// Scanning again.
	{
		Miner miner;
		Crew crew(&miner);
		crew.Manager.State = SlaveManagerClass::ScanningAgain;
		crew.Manager.UpdateMiner();
		Check("scanning again, vehicle: Ready now, no scan", crew.Manager.State == SlaveManagerClass::Ready
			&& crew.Manager.LastScanFrame == 100 && miner.Look.Ranges.empty());
	}
	{
		Base base;
		Crew crew(&base);
		Slave slave;
		world.At(5, 5).OccupationFlags = 0x0C;
		crew.Nodes[0] = SlaveControl{&slave, SlaveControl::Unknown, {}};
		crew.Use(1);
		// Ore near (within 5 cells): the slaves are put down.
		base.Look.Near = CellStruct{6, 5};
		crew.Manager.State = SlaveManagerClass::ScanningAgain;
		crew.Manager.UpdateMiner();
		Check("near ore: one scan, 5 cells, 0", base.Look.Ranges.size() == 1 && base.Look.Ranges[0] == 5
			&& base.Look.Unknowns[0] == 0);
		Check("near ore: the slave put down, still scanning again", slave.Unlimbos == 1
			&& crew.Nodes[0].State == SlaveControl::ScanningForTiberium
			&& crew.Manager.State == SlaveManagerClass::ScanningAgain && crew.Manager.LastScanFrame == 7);
		// None near: the far ore's deploy cell is the ore cell itself (a
		// 1 x 1 base), 0 from it; the base is 7 away from (12, 5): 3 + 0
		// < 7, the base is sold to move on.
		base.Look.Near = CellStruct{0, 0};
		base.Look.Ranges.clear();
		base.Look.Unknowns.clear();
		crew.Nodes[0].State = SlaveControl::Unknown;
		struct Case
		{
			char const * What;
			int X, Y;
			bool Sold;
		};
		Case const cases[] = {
			{"far ore 7 east: sold", 12, 5, true},
			{"far ore 3 east: kept", 8, 5, false},
			{"far ore 2 east: kept", 7, 5, false},
			{"far ore (2, 4) off, sqrt 20 is 4: sold", 7, 9, true},
			{"far ore (1, 3) off, sqrt 10 is 3, 3 + 0 not below it: kept", 6, 8, false},
		};
		for (Case const & c : cases) {
			CellStruct const ore{static_cast<short>(c.X), static_cast<short>(c.Y)};
			Check("the deploy cell is the ore cell", Same(Replay(ore, 1, 1, CellStruct{5, 5}), ore));
			base.Look.Far = ore;
			base.Look.Ranges.clear();
			base.Look.Unknowns.clear();
			base.unknown_bool_4F8 = false;
			base.ArchiveTarget = nullptr;
			base.QueuedMission = Mission::None;
			crew.Manager.State = SlaveManagerClass::ScanningAgain;
			crew.Manager.LastScanFrame = 7;
			crew.Nodes[0].State = SlaveControl::Unknown;
			int const putDown = slave.Unlimbos;
			crew.Manager.UpdateMiner();
			bool const scans = base.Look.Ranges.size() == 2 && base.Look.Ranges[0] == 5 && base.Look.Unknowns[0] == 0
				&& base.Look.Ranges[1] == 80 && base.Look.Unknowns[1] == 1;
			bool const sold = base.unknown_bool_4F8 && base.ArchiveTarget == &world.At(5, 5)
				&& base.QueuedMission == Mission::Selling && crew.Manager.State == SlaveManagerClass::PackingUp
				&& crew.Manager.LastScanFrame == 0x7FFFFFFF && slave.Unlimbos == putDown;
			bool const kept = !base.unknown_bool_4F8 && base.ArchiveTarget == nullptr
				&& base.QueuedMission == Mission::None && crew.Manager.State == SlaveManagerClass::ScanningAgain
				&& crew.Manager.LastScanFrame == 7 && slave.Unlimbos == putDown + 1;
			Check(c.What, scans && (c.Sold ? sold : kept));
		}
		world.At(5, 5).OccupationFlags = 0;
	}
	// Packing up: a vehicle's living slaves guard and it scans; a base
	// waits.
	{
		Miner miner;
		Crew crew(&miner);
		Slave a;
		Slave b;
		crew.Nodes[0] = SlaveControl{&a, SlaveControl::Harvesting, {}};
		crew.Nodes[1] = SlaveControl{&b, SlaveControl::Dead, {}};
		crew.Use(2);
		crew.Manager.State = SlaveManagerClass::PackingUp;
		crew.Manager.UpdateMiner();
		Check("packing up, vehicle: the living slave guards, Scanning", a.Guards == 1 && b.Guards == 0
			&& crew.Manager.State == SlaveManagerClass::Scanning && crew.Manager.LastScanFrame == 0x7FFFFFFF);
		Base base;
		Crew rest(&base);
		rest.Manager.State = SlaveManagerClass::PackingUp;
		rest.Manager.UpdateMiner();
		Check("packing up, base: nothing", rest.Manager.State == SlaveManagerClass::PackingUp
			&& rest.Manager.LastScanFrame == 7);
	}
}

// VERIFIES 0x6AF5F0
void TestUpdate()
{
	Unsorted::CurrentFrame = 100;
	Base base;
	base.Look.Near = CellStruct{6, 5};
	world.At(5, 5).OccupationFlags = 0x0C;
	Crew crew(&base);
	Slave slave;
	slave.Health = 1;
	crew.Nodes[0] = SlaveControl{&slave, SlaveControl::Respawning, {}};
	crew.Nodes[0].RespawnTimer.StartTime = 0;
	crew.Nodes[0].RespawnTimer.TimeLeft = 1;
	crew.Use(1);
	crew.Manager.State = SlaveManagerClass::ScanningAgain;
	// Its own pace: 5 frames to go, nothing.
	crew.Manager.RespawnTimer.StartTime = 95;
	crew.Manager.RespawnTimer.TimeLeft = 10;
	crew.Manager.Update();
	Check("pace running: nothing", slave.Health == 1 && Timer(crew.Manager.RespawnTimer, 95, 10)
		&& base.Look.Ranges.empty());
	// Up: started again with 10; the slaves first (healed, Unknown), then
	// the miner (ore near: the slaves put down, the healed one included).
	crew.Manager.RespawnTimer.StartTime = 90;
	crew.Manager.Update();
	Check("up: 10 frames again", Timer(crew.Manager.RespawnTimer, 100, 10));
	Check("up: the slaves, then the miner", slave.Health == 150 && slave.Unlimbos == 1
		&& crew.Nodes[0].State == SlaveControl::ScanningForTiberium && base.Look.Ranges.size() == 1);
	// No owner: only the pace.
	crew.Manager.Owner = nullptr;
	crew.Manager.RespawnTimer.StartTime = 50;
	crew.Nodes[0].State = SlaveControl::Respawning;
	slave.Health = 1;
	crew.Manager.Update();
	Check("no owner: the pace only", Timer(crew.Manager.RespawnTimer, 100, 10) && slave.Health == 1
		&& crew.Nodes[0].State == SlaveControl::Respawning);
	world.At(5, 5).OccupationFlags = 0;
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	world.Reset();
	// Every cell free (as w11u_nearby_test does), clear ground passable
	// for speed type 1 (the deploy-cell search's).
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).OccupationFlags = 0;
		}
	}
	float const savedTrack = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1];
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = 1.0f;
	int const savedFrame = Unsorted::CurrentFrame;
	RulesClass & rules = *RulesClass::Instance;
	rules.SlaveMinerSlaveScan = 4096;
	rules.SlaveMinerLongScan = 20480;
	rules.SlaveMinerShortScan = 1280;
	rules.SlaveMinerScanCorrection = 768;
	rules.ApproachTargetResetMultiplier = 3;
	Check("the zero cell is (0, 0)", InitialValues::g_b0b5b8 == 0 && InitialValues::g_b0b5ba == 0);

	// The types live to the end (never deleted).
	slaveKind = new SlaveKind;
	slaveKind->Strength = 150;
	yard = new Yard;
	yard->Shape = Foundation::_2x2;
	yard->DeployFacing = 96;
	minerType = new UnitTypeClass;
	minerType->DeploysInto = yard;
	baseType = new BuildingTypeClass;
	baseType->Shape = Foundation::_1x1;
	static HouseClass theHouse;
	house = &theHouse;

	TestUpdateSlaves();
	TestDeploySlaves();
	TestUpdateMiner();
	TestUpdate();

	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = savedTrack;
	Unsorted::CurrentFrame = savedFrame;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
