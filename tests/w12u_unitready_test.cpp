// Whether a unit may take its next mission (wave 12b, upper range).
// VERIFIES 0x744270
//
// Expected values by hand from the disassembly. The fake unit's own slot 128
// is a recorder (tests/fakes.h), so the body is called by its qualified
// name; its slot 114 answers the fake's Height.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "runtime/fixes.h"
#include "unit/unitclass.h"

#include <cstdio>

using namespace W10a;

namespace {

struct Legs : FakeLocomotion
{
	bool OPENYR_SYSTEM_CALL Is_Moving_Now() override { return Moving; }
	bool Moving = false;
};

CoordStruct Centre(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

bool Ready(UnitClass const & unit)
{
	return unit.UnitClass::ReadyToNextMission();
}

void TestStates()
{
	// A locomotor standing still: the body asks it unchecked whether the
	// unit moves (FIX UnitReadyNoLocomotor).
	Legs legs;
	FakeUnit unit;
	unit.Locomotor = &legs;
	unit.SetLinkCount(1);
	unit.Location = Centre(5, 5);
	unit.CurrentMission = Mission::Guard;
	unit.QueuedMission = Mission::None;
	Check("ready: an idle unit", Ready(unit));

	unit.CurrentMission = Mission::Sticky;
	Check("not ready: sticky", !Ready(unit));
	unit.CurrentMission = Mission::Rescue;
	Check("not ready: rescue", !Ready(unit));
	unit.CurrentMission = Mission::Guard;

	unit.Deploying = true;
	Check("not ready: deploying", !Ready(unit));
	unit.Deploying = false;
	unit.Undeploying = true;
	Check("not ready: undeploying", !Ready(unit));
	unit.Undeploying = false;
	unit.Unloading = true;
	Check("not ready: unloading", !Ready(unit));
	unit.Unloading = false;

	// Moving: only a guard, an attack without a target, a unit below the
	// ground or one with unknown_bool_B8 stays ready.
	legs.Moving = true;
	Check("moving guard: ready", Ready(unit));
	unit.CurrentMission = Mission::Move;
	Check("moving: not ready", !Ready(unit));
	unit.QueuedMission = Mission::Enter;
	Check("moving, Enter queued: ready", Ready(unit));
	unit.QueuedMission = Mission::None;
	unit.Height = -1;
	Check("moving below the ground: ready", Ready(unit));
	unit.Height = 0;
	unit.unknown_bool_B8 = true;
	Check("moving with unknown_bool_B8: ready", Ready(unit));
	unit.unknown_bool_B8 = false;
	unit.CurrentMission = Mission::Attack;
	Check("moving attack without a target: ready", Ready(unit));
	FakeUnit target;
	unit.Target = &target;
	Check("moving attack with a target: not ready", !Ready(unit));
	unit.Target = nullptr;
	legs.Moving = false;
	Check("an attack standing still: ready", Ready(unit));
	if constexpr (Fixes::Enabled) {
		unit.Locomotor = nullptr;
		unit.CurrentMission = Mission::Move;
		Check("no locomotor: taken as standing still", Ready(unit));
		unit.Locomotor = &legs;
	}
	unit.CurrentMission = Mission::Guard;

	unit.UnloadTimer.State1 = true;
	Check("not ready: the unload timer runs", !Ready(unit));
	unit.UnloadTimer.State1 = false;
	unit.UnloadTimer.State2 = true;
	Check("not ready: the unload timer's second state", !Ready(unit));
	unit.UnloadTimer.State2 = false;
	unit.Locomotor = nullptr;
}

void TestFactory(World & world)
{
	BuildingTypeClass factoryType;
	factoryType.WeaponsFactory = true;
	BuildingTypeClass plainType;
	FakeBuilding factory;
	factory.Type = &factoryType;
	factory.Location = Centre(5, 5);

	// In radio contact with a weapons factory: kept unless Move or Enter is
	// queued. The unit stands still on its locomotor.
	Legs legs;
	FakeUnit unit;
	unit.Locomotor = &legs;
	unit.SetLinkCount(1);
	unit.Location = Centre(9, 9);
	unit.CurrentMission = Mission::Guard;
	unit.QueuedMission = Mission::None;
	unit.GetNthLink(0) = &factory;
	Check("factory link: not ready", !Ready(unit));
	unit.QueuedMission = Mission::Move;
	Check("factory link, Move queued: ready", Ready(unit));
	unit.QueuedMission = Mission::Enter;
	Check("factory link, Enter queued: ready", Ready(unit));
	unit.QueuedMission = Mission::None;
	factory.Type = &plainType;
	Check("link to another building: ready", Ready(unit));
	FakeUnit other;
	unit.GetNthLink(0) = &other;
	Check("link to a unit: ready", Ready(unit));
	unit.GetNthLink(0) = nullptr;
	factory.Type = &factoryType;

	// No link: the weapons factory in the unit's own cell, whose Location
	// cell is one north of it.
	Game::IsActive = true;
	CellClass & cell = world.At(5, 6);
	cell.FirstObject = &factory;
	unit.Location = CoordStruct{5 * 256 + 10, 6 * 256 + 250, 0};
	Check("no link, just south of the factory's cell: not ready", !Ready(unit));
	factory.Location = Centre(5, 6);
	Check("no link, in the factory's own cell: ready", Ready(unit));
	factory.Location = Centre(4, 5);
	Check("no link, south-east of it: ready", Ready(unit));
	factory.Location = Centre(5, 5);
	factory.Type = &plainType;
	Check("no link, another building: ready", Ready(unit));
	factory.Type = &factoryType;
	Game::IsActive = false;
	Check("no link, no game: no building, ready", Ready(unit));
	cell.FirstObject = nullptr;
	factory.Type = nullptr;
	unit.Locomotor = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World world;
	TestStates();
	TestFactory(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
