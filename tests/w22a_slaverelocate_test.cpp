// The slave manager moving on with its miner (wave 22a foundation):
// SlaveManagerClass::NearByDeployCell (0x6B0300) and Relocate (0x6B0DB0)
// on the wave 10a world. The deploy cell is compared with the map's own
// search (MapClass::NearByLocation, real since wave 12) called directly
// with the arguments the disassembly pushes, plus the shift for a width
// or height above 2 (a direct replay); the rest by hand from the
// disassembly. The owners are a FakeFoot of the Unit kind (its type's
// DeploysInto gives the size) and a FakeBuilding; the slaves count their
// Guard (slot 244).
// VERIFIES 0x6B0300
// VERIFIES 0x6B0DB0
#include "w10a_world.h"

#include "runtime/fixes.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/initialvalues.h"
#include "mission/missioncontrolclass.h"
#include "spawn/slavemanagerclass.h"
#include "types/technotypeclass.h"

using namespace W10a;

namespace {

class PlainTechnoType : public TechnoTypeClass
{
public:
	PlainTechnoType() = default;
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
};

class CountingSlave : public FakeInfantry
{
public:
	void Guard() override { ++Guards; }
	int Guards = 0;
};

// The search the disassembly makes, replayed.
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

CoordStruct Centre(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

bool Same(CellStruct a, CellStruct b)
{
	return a.X == b.X && a.Y == b.Y;
}

} // namespace

int main()
{
	World world;
	world.Reset();
	// Every cell free (as w11u_nearby_test does).
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).OccupationFlags = 0;
		}
	}
	// The search moves as Track (speed type 1): clear ground passable for
	// it too (the world sets speed type 2 only).
	float const savedTrack = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1];
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = 1.0f;
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 400;
	Check("the zero cell is (0, 0)", InitialValues::g_b0b5b8 == 0 && InitialValues::g_b0b5ba == 0);

	static PlainTechnoType minerType;
	static BuildingTypeClass & yard = *new BuildingTypeClass();
	static BuildingTypeClass & baseType = *new BuildingTypeClass();
	FakeFoot miner(AbstractType::Unit);
	miner.TypePtr = &minerType;
	miner.Location = Centre(5, 5);

	SlaveManagerClass manager{};
	manager.Owner = &miner;
	CountingSlave a;
	CountingSlave b;
	SlaveControl n0{};
	SlaveControl n1{};
	SlaveControl n2{};
	SlaveControl * nodes[3] = {&n0, &n1, &n2};
	LentNodes lent(manager.SlaveNodes);
	manager.SlaveNodes.Items = nodes;
	manager.SlaveNodes.Count = 3;
	n0.Slave = &a;
	n0.State = SlaveControl::Harvesting;
	n1.Slave = &b;
	n1.State = SlaveControl::Dead;
	n2.Slave = nullptr;

	// NearByDeployCell: no DeploysInto, 1 x 1.
	{
		CellStruct got{3, 3};
		CellStruct * const answer = manager.NearByDeployCell(&got, CellStruct{7, 7});
		CellStruct const expected = Replay(CellStruct{7, 7}, 1, 1, CellStruct{5, 5});
		Check("deploy cell 1 x 1: the search's", answer == &got && Same(got, expected));
		Check("deploy cell 1 x 1: found", !Same(expected, CellStruct{0, 0}));
	}
	// A 3 x 3 yard: one east and one south of the search's place.
	minerType.DeploysInto = &yard;
	yard.Shape = Foundation::_3x3;
	{
		CellStruct got;
		manager.NearByDeployCell(&got, CellStruct{7, 7});
		CellStruct const expected = Replay(CellStruct{7, 7}, 3, 3, CellStruct{5, 5});
		Check("deploy cell 3 x 3: shifted", Same(got, expected) && !Same(expected, CellStruct{0, 0}));
	}
	// 3 x 2: east only; 2 x 3: south only.
	yard.Shape = Foundation::_3x2;
	{
		CellStruct got;
		manager.NearByDeployCell(&got, CellStruct{7, 7});
		Check("deploy cell 3 x 2", Same(got, Replay(CellStruct{7, 7}, 3, 2, CellStruct{5, 5})));
	}
	yard.Shape = Foundation::_2x3;
	{
		CellStruct got;
		manager.NearByDeployCell(&got, CellStruct{7, 7});
		Check("deploy cell 2 x 3", Same(got, Replay(CellStruct{7, 7}, 2, 3, CellStruct{5, 5})));
	}
	// Far off the map: none, the zero cell as it is (no shift).
	yard.Shape = Foundation::_3x3;
	{
		CellStruct got{1, 1};
		manager.NearByDeployCell(&got, CellStruct{200, 200});
		Check("deploy cell off the map: none", Same(got, CellStruct{0, 0})
			&& Same(Replay(CellStruct{200, 200}, 3, 3, CellStruct{5, 5}), CellStruct{0, 0}));
	}

	// Relocate, a vehicle with a destination: sent to the deploy cell,
	// Move queued, Travelling, the living slaves guard.
	minerType.DeploysInto = nullptr;
	miner.Destination = &world.At(7, 7);
	miner.CurrentMission = Mission::Sleep;
	miner.QueuedMission = Mission::None;
	manager.State = SlaveManagerClass::Working;
	manager.LastScanFrame = 7;
	manager.Relocate();
	{
		CellStruct const drop = Replay(CellStruct{7, 7}, 1, 1, CellStruct{5, 5});
		Check("vehicle: sent to the deploy cell", miner.DestinationsSet == 1
			&& miner.LastDestinationSet == MapClass::Instance.GetCellAt(drop));
	}
	Check("vehicle: Move queued", miner.QueuedMission == Mission::Move);
	Check("vehicle: Travelling, no scan planned", manager.State == SlaveManagerClass::Travelling
		&& manager.LastScanFrame == 0x7FFFFFFF);
	Check("vehicle: the living slave guards, not the dead one's", a.Guards == 1 && b.Guards == 0);

	// A destination off the map: no deploy cell; Ready now, Guard queued,
	// the slaves left alone.
	CellClass far{};
	ZeroCellStart(far);
	far.MapCoords = CellStruct{200, 200};
	miner.Destination = &far;
	miner.QueuedMission = Mission::None;
	manager.State = SlaveManagerClass::Working;
	miner.DestinationsSet = 0;
	manager.Relocate();
	Check("vehicle, nowhere: Ready now", manager.State == SlaveManagerClass::Ready && manager.LastScanFrame == 400);
	Check("vehicle, nowhere: Guard queued, not sent", miner.QueuedMission == Mission::Guard && miner.DestinationsSet == 0
		&& a.Guards == 1);

	// No destination: neither a vehicle's case nor a building's: Guard,
	// Ready now.
	miner.Destination = nullptr;
	miner.QueuedMission = Mission::None;
	manager.State = SlaveManagerClass::Working;
	manager.LastScanFrame = 7;
	Unsorted::CurrentFrame = 401;
	manager.Relocate();
	Check("vehicle without destination: Guard, Ready now", miner.QueuedMission == Mission::Guard
		&& manager.State == SlaveManagerClass::Ready && manager.LastScanFrame == 401);

	// A building owner with an archive target: its archive target becomes
	// the deploy cell (the foundation's size), PackingUp.
	FakeBuilding base;
	base.Type = &baseType;
	baseType.Shape = Foundation::_3x3;
	base.Location = Centre(5, 5);
	manager.Owner = &base;
	base.ArchiveTarget = &world.At(7, 7);
	manager.State = SlaveManagerClass::Working;
	manager.LastScanFrame = 7;
	manager.Relocate();
	{
		CellStruct const drop = Replay(CellStruct{7, 7}, 3, 3, CellStruct{5, 5});
		Check("building: the archive target moved", base.ArchiveTarget == MapClass::Instance.GetCellAt(drop)
			&& base.ArchiveTarget != &world.At(7, 7));
	}
	Check("building: PackingUp, no scan planned", manager.State == SlaveManagerClass::PackingUp
		&& manager.LastScanFrame == 0x7FFFFFFF && a.Guards == 2);
	// An archive target off the map: nothing at all.
	base.ArchiveTarget = &far;
	manager.State = SlaveManagerClass::Working;
	manager.LastScanFrame = 7;
	manager.Relocate();
	Check("building, nowhere: nothing", manager.State == SlaveManagerClass::Working && manager.LastScanFrame == 7
		&& base.ArchiveTarget == &far && a.Guards == 2);
	// No archive target: Guard, Ready now.
	base.ArchiveTarget = nullptr;
	base.QueuedMission = Mission::None;
	base.CurrentMission = Mission::Sleep;
	manager.Relocate();
	Check("building without archive target: Guard, Ready", base.QueuedMission == Mission::Guard
		&& manager.State == SlaveManagerClass::Ready && manager.LastScanFrame == 401);

	// No owner (FIX SlaveRelocateNoOwner; the executable queues through
	// null): Ready now, nothing else.
	if constexpr (Fixes::Enabled) {
		manager.Owner = nullptr;
		manager.State = SlaveManagerClass::Working;
		Unsorted::CurrentFrame = 402;
		manager.Relocate();
		Check("no owner: Ready now (FIX)", manager.State == SlaveManagerClass::Ready && manager.LastScanFrame == 402);
	}

	n0 = n1 = n2 = SlaveControl{};
	base.ArchiveTarget = nullptr;
	Retire(base);
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = savedTrack;
	Unsorted::CurrentFrame = savedFrame;
	if (failures == 0) {
		std::printf("w22a slaverelocate: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
