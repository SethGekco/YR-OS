// Locomotor helpers nothing calls (wave 27b, batch 11), on the wave 10a
// ground (16 x 16 cells; the legal cells are those with 4 < x + y <= 26
// and x and y less than 4 apart). Expected values by hand from the
// disassembly:
// - DriveLocomotionClass::Make_Traversable (0x4B4800) and
//   ShipLocomotionClass::Make_Traversable (0x6A3E30), the same 22 bytes:
//   MapClass::MakeTraversable (0x578AD0) on the map (0x87F7E8) with the
//   locomotor's LinkedTo (+0x0C) as the visitor and the cell argument,
//   its answer answered. Seen through a gate of the visitor's house on the
//   cell: told to open (mission Open) and no; a stranger passes (yes, the
//   gate left closed); the gate itself is skipped (yes); another cell has
//   nothing (yes).
// - FlyLocomotionClass::~FlyLocomotionClass (0x4CCA70): the two vtables,
//   then a jump to 0x55A6F0 (LocomotionClass's part: its vtables, LinkedTo
//   cleared); no delete (the deleting form is 0x4D03A0). Nothing of it
//   shows on an object that has ended; the test runs it on an object in
//   storage of its own, which stays allocated and takes a new locomotor.
// - FlyLocomotionClass::Step_Ahead (0x4CE4B0): Apparent_Speed (ILocomotion
//   slot 33, +0x84); 0 for a speed of 0 or less, the coordinate untouched.
//   Else the angle (facing as a signed word less 0x3FFF) times
//   -2 pi / 65534 (0x7E2810); Y less Math::sin(angle) * speed, then X plus
//   Math::cos(angle) * speed, each truncated (_ftol), Z kept; the cell of
//   the new X and Y (each over 256 toward zero) through
//   MapClass::CoordinatesLegal (0x568300): 1 when legal, 2 when not
//   (neg al; sbb; add 2). Facing 0x3FFF is angle 0: sin 0, cos 1 (table
//   entries 0 and 0x800). Facing 0x7FFF is 16384 steps, scaled to -4096
//   (an even value): sin is entry 0x1800 (-1.0) and cos entry 0x2000, the
//   fsin residual of 2 pi, a tiny negative: with the chopping FPU
//   1408 + 100 * cos is just under 1408 and truncates to 1407.
// - FlyLocomotionClass::Should_Elevate (0x4D02B0): yes when the move
//   destination's Z (+0x24) is above the ground under it (MapClass::GetZPos
//   0x578080) plus 0x78; else yes when the linked techno has a target
//   (+0x2B4) and ammunition (+0x2FC); else (the techno read before its null
//   test) its IFlyControl (QueryInterface, id 0x822410) asked whether it is
//   locked (slot 8): yes when it is; no without the interface or the lock.
// VERIFIES 0x4B4800
// VERIFIES 0x6A3E30
// VERIFIES 0x4CCA70
// VERIFIES 0x4CE4B0
// VERIFIES 0x4D02B0
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "locomotion/drivelocomotionclass.h"
#include "locomotion/flylocomotionclass.h"
#include "locomotion/shiplocomotionclass.h"

#include <new>
#include <type_traits>

using namespace W12n;

namespace {

// --- Make_Traversable -------------------------------------------------------

template<class Loco>
void TestTraversable(World & world, char const * name)
{
	world.Reset();
	static HouseClass own;
	static HouseClass stranger;
	own.ArrayIndex = 0;
	stranger.ArrayIndex = 1;
	own.Allies = 0;
	stranger.Allies = 0;
	static BuildingTypeClass gateType;
	gateType.Gate = true;

	FakeObject mine(AbstractType::Unit, &own);
	FakeObject other(AbstractType::Unit, &stranger);
	FakeBuilding gate;
	gate.Type = &gateType;
	gate.Owner = &own;
	gate.CurrentMission = Mission::Guard;
	world.At(5, 5).FirstObject = &gate;
	CellStruct const at{5, 5};
	CellStruct const elsewhere{6, 6};

	Loco loco;
	std::printf("%s\n", name);
	loco.LinkedTo = &other;
	Check("traversable: a stranger passes the closed gate", loco.Make_Traversable(at)
		&& gate.CurrentMission == Mission::Guard);
	loco.LinkedTo = &gate;
	Check("traversable: the gate itself is skipped", loco.Make_Traversable(at) && gate.CurrentMission == Mission::Guard);
	loco.LinkedTo = &mine;
	Check("traversable: another cell has nothing", loco.Make_Traversable(elsewhere)
		&& gate.CurrentMission == Mission::Guard);
	Check("traversable: an own closed gate is told to open, no", !loco.Make_Traversable(at)
		&& gate.CurrentMission == Mission::Open);

	loco.LinkedTo = nullptr;
	world.At(5, 5).FirstObject = nullptr;
	Retire(gate);
}

// --- FlyLocomotionClass ------------------------------------------------------

// The converted Step_Ahead with the speed the test sets (slot 33).
class PacedFly : public FlyLocomotionClass
{
public:
	int OPENYR_SYSTEM_CALL Apparent_Speed() override
	{
		++SpeedAsked;
		return Speed;
	}
	int Speed = 0;
	int SpeedAsked = 0;
};

bool Is(CoordStruct const & c, int x, int y, int z)
{
	return c.X == x && c.Y == y && c.Z == z;
}

void TestStepAhead(World & world)
{
	world.Reset();
	PacedFly fly;
	CoordStruct coord{1408, 1408, 77};
	DirStruct facing;
	facing.Raw = 0x3FFF;

	fly.Speed = 0;
	CheckIs("step: no speed, 0", fly.FlyLocomotionClass::Step_Ahead(&coord, facing), 0);
	Check("step: no speed, the coordinate kept", Is(coord, 1408, 1408, 77) && fly.SpeedAsked == 1);
	fly.Speed = -5;
	CheckIs("step: a negative speed, 0", fly.FlyLocomotionClass::Step_Ahead(&coord, facing), 0);
	Check("step: a negative speed, kept", Is(coord, 1408, 1408, 77));

	fly.Speed = 100;
	CheckIs("step: angle 0 onto a legal cell, 1", fly.FlyLocomotionClass::Step_Ahead(&coord, facing), 1);
	Check("step: angle 0, X on by the speed", Is(coord, 1508, 1408, 77));

	coord = CoordStruct{1408, 1408, -3};
	facing.Raw = 0x7FFF;
	CheckIs("step: a quarter turn, 1", fly.FlyLocomotionClass::Step_Ahead(&coord, facing), 1);
	Check("step: a quarter turn, Y on, X chopped one under", Is(coord, 1407, 1508, -3));

	coord = CoordStruct{0, 0, 5};
	facing.Raw = 0x3FFF;
	CheckIs("step: onto cell (0, 0), not legal, 2", fly.FlyLocomotionClass::Step_Ahead(&coord, facing), 2);
	Check("step: cell (0, 0), the coordinate moved anyway", Is(coord, 100, 0, 5));
	coord = CoordStruct{4 * 256 + 200, 0, 0};
	CheckIs("step: across into cell (5, 0), not legal, 2", fly.FlyLocomotionClass::Step_Ahead(&coord, facing), 2);
	coord = CoordStruct{2 * 256 + 200, 3 * 256, 0};
	CheckIs("step: across into cell (3, 3), legal, 1", fly.FlyLocomotionClass::Step_Ahead(&coord, facing), 1);
	Check("step: (3, 3)", Is(coord, 3 * 256 + 44, 3 * 256, 0));
}

void TestShouldElevate(World & world)
{
	world.Reset();
	world.At(5, 5).Level = 1; // the floor at 104
	// Never deleted, as in w12n_fly.
	auto * const type = new AircraftTypeClass;
	FakeAircraft & plane = *new FakeAircraft;
	plane.Type = type;
	FakeUnit & tank = *new FakeUnit;
	FlyLocomotionClass loco;
	loco.Link_To_Object(&plane);

	loco.MovingDestination = Centre(5, 5, 104 + 0x78 + 1);
	plane.Target = nullptr;
	plane.Ammo = 0;
	plane.IsLocked = false;
	Check("elevate: above floor + 0x78", loco.Should_Elevate());
	loco.MovingDestination.Z = 104 + 0x78;
	Check("elevate: at floor + 0x78, nothing else, no", !loco.Should_Elevate());
	plane.Target = &tank;
	plane.Ammo = 2;
	Check("elevate: a target and ammunition", loco.Should_Elevate());
	plane.Ammo = 0;
	Check("elevate: a target without ammunition, no", !loco.Should_Elevate());
	plane.Target = nullptr;
	plane.Ammo = 3;
	Check("elevate: ammunition without a target, no", !loco.Should_Elevate());
	plane.IsLocked = true;
	Check("elevate: locked", loco.Should_Elevate());
	plane.Target = &tank;
	plane.Ammo = 0;
	Check("elevate: locked, with a target", loco.Should_Elevate());
	plane.IsLocked = false;

	// A vehicle answers no IFlyControl.
	loco.Link_To_Object(&tank);
	tank.Target = nullptr;
	tank.Ammo = 0;
	Check("elevate: a vehicle, no", !loco.Should_Elevate());
	tank.Target = &plane;
	tank.Ammo = 1;
	Check("elevate: a vehicle with a target and ammunition", loco.Should_Elevate());
	tank.Target = nullptr;
	loco.Link_To_Object(nullptr);
	plane.Target = nullptr;
}

void TestFlyDestructor(World & world)
{
	static_assert(std::has_virtual_destructor_v<FlyLocomotionClass>);
	static_assert(!std::is_trivially_destructible_v<FlyLocomotionClass>);
	world.Reset();
	FakeUnit tank;
	alignas(FlyLocomotionClass) unsigned char storage[sizeof(FlyLocomotionClass)];
	auto * const first = new (storage) FlyLocomotionClass();
	first->Link_To_Object(&tank);
	first->~FlyLocomotionClass(); // the non-deleting form: the storage stays the test's
	auto * const second = new (storage) FlyLocomotionClass();
	Check("destructor: the storage takes a new locomotor", second->LinkedTo == nullptr && second->FlightLevel == 0
		&& second->Size() == 0x60);
	second->~FlyLocomotionClass();
}

} // namespace

int main()
{
	RulesToTheEnd();
	World * const world = new World;
	TestTraversable<DriveLocomotionClass>(*world, "drive");
	TestTraversable<ShipLocomotionClass>(*world, "ship");
	TestStepAhead(*world);
	TestShouldElevate(*world);
	TestFlyDestructor(*world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
