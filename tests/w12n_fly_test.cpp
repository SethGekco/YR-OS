// VERIFIES 0x4CC9A0
// VERIFIES 0x4D03A0
// VERIFIES 0x4CFC80
// VERIFIES 0x4CFCC0
// VERIFIES 0x4D0390
// VERIFIES 0x4CCA20
// VERIFIES 0x4CCA90
// VERIFIES 0x4CCAC0
// VERIFIES 0x4CCAE0
// VERIFIES 0x4CE5A0
// VERIFIES 0x4CF940
// VERIFIES 0x4CF950
// VERIFIES 0x4CFA70
// VERIFIES 0x4CFC10
// VERIFIES 0x4CFC40
// VERIFIES 0x4CFCF0
// VERIFIES 0x4CFD20
// VERIFIES 0x4CFD90
// VERIFIES 0x4CFDA0
// VERIFIES 0x4CFDD0
// VERIFIES 0x4CFE20
// VERIFIES 0x4CFE50
// The aircraft locomotor's converted slots and helpers, on the wave 10a
// ground. Expected values by hand from the pseudocode and the disassembly;
// the drift's random turn is predicted with a copy of the scenario's
// generator.
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "aircraft/aircraftclass.h"
#include "aircraft/aircrafttrackerclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "house/houseclass.h"
#include "locomotion/flylocomotionclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"

using namespace W12n;

namespace {

World * world = nullptr;

struct Things
{
	HouseClass House;
	AircraftTypeClass Type;
	FakeAircraft Plane;
	FakeUnit Tank;
	FlyLocomotionClass Loco;
};

constexpr int Frame = 100;

void Ready(Things & t)
{
	world->Reset();
	Unsorted::CurrentFrame = Frame;
	t.Type.AirportBound = false;
	t.Type.HunterSeeker = false;
	t.Type.Speed = 40;
	t.Type.FlightLevel = 600;
	t.Type.AuxSound1 = -1;
	t.Plane.Type = &t.Type;
	t.Plane.Owner = &t.House;
	t.Plane.Height = 0;
	t.Plane.PitchAngle = 0.0f;
	t.Plane.BeingWarpedOut = false;
	t.Plane.CurrentMission = Mission::Guard;
	t.Plane.EnterIdles = 0;
	t.Plane.LastFlightMapCoords = CellStruct{0, 0};
	t.Plane.PrimaryFacing = FacingClass(4);
	t.Plane.PrimaryFacing.SetCurrent(Dir(0));
	t.Plane.SecondaryFacing = FacingClass(4);
	t.Plane.SecondaryFacing.SetCurrent(Dir(0));
	Place(t.Plane, Centre(5, 5));
	t.Loco.~FlyLocomotionClass();
	new (&t.Loco) FlyLocomotionClass();
	t.Loco.Link_To_Object(&t.Plane);
}

bool Is(CoordStruct const & coord, int x, int y, int z)
{
	return coord.X == x && coord.Y == y && coord.Z == z;
}

// The turn DriftTurn draws next.
int NextTurn()
{
	Randomizer copy = ScenarioClass::Instance->Random;
	int turn = copy.RandomRanged(20, 30);
	if (copy.RandomRanged(0, 99) < 50) {
		turn = -turn;
	}
	return turn;
}

void TestBasics(Things & t)
{
	Ready(t);
	FlyLocomotionClass & loco = t.Loco;
	Check("ctor: cleared", !loco.AirportBound && Is(loco.MovingDestination, 0, 0, 0) && Is(loco.XYZ2, 0, 0, 0)
		&& loco.TargetSpeed == 0.0 && loco.CurrentSpeed == 0.0 && !loco.HasMoveOrder && loco.FlightLevel == 0
		&& !loco.IsTakingOff && !loco.IsLanding && !loco.WasLanding && !loco.unknown_bool_53
		&& loco.unknown_54 == 0 && loco.unknown_58 == 0 && !loco.IsElevating);
	CheckIs("size", loco.Size(), 0x60);
	ClassID id{};
	CheckIs("class id: no buffer", loco.GetClassID(nullptr), static_cast<long>(0x80004003u));
	CheckIs("class id: ok", loco.GetClassID(&id), 0);
	Check("class id: {4A582746-9839-11D1-B709-00A024DDAFD1}",
		SameId(id, 0x4A582746u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}));

	// Link: AirportBound is the aircraft type's.
	Check("link: plain aircraft", loco.Link_To_Object(&t.Plane) == 0 && !loco.AirportBound && loco.LinkedTo == &t.Plane);
	t.Type.AirportBound = true;
	Check("link: airport bound", loco.Link_To_Object(&t.Plane) == 0 && loco.AirportBound);
	Check("link: a vehicle is not", loco.Link_To_Object(&t.Tank) == 0 && !loco.AirportBound && loco.LinkedTo == &t.Tank);
	loco.AirportBound = true;
	Check("link: nothing", loco.Link_To_Object(nullptr) == 0 && !loco.AirportBound && loco.LinkedTo == nullptr);
	t.Type.AirportBound = false;
	loco.Link_To_Object(&t.Plane);

	// Moving: a move order, or pitched up.
	loco.MovingDestination = CoordStruct{1, 2, 3};
	Check("still: not moving", !loco.Is_Moving() && Is(loco.Destination(), 0, 0, 0));
	t.Plane.PitchAngle = 0.25f;
	Check("pitched up: moving", loco.Is_Moving() && Is(loco.Destination(), 1, 2, 3));
	t.Plane.PitchAngle = -0.25f;
	Check("pitched down: not", !loco.Is_Moving());
	t.Plane.PitchAngle = 0.0f;
	loco.HasMoveOrder = true;
	Check("move order: moving", loco.Is_Moving() && Is(loco.Destination(), 1, 2, 3));
	loco.HasMoveOrder = false;

	// Moving now: a speed other than 0 (NaN is not).
	Check("speed 0: not now", !loco.Is_Moving_Now());
	loco.CurrentSpeed = 0.1;
	Check("speed 0.1: now", loco.Is_Moving_Now());
	loco.CurrentSpeed = -0.1;
	Check("speed -0.1: now", loco.Is_Moving_Now());
	loco.CurrentSpeed = __builtin_nan("");
	Check("speed NaN: not now", !loco.Is_Moving_Now());

	// Apparent speed: Speed 40 times the current speed, truncated.
	loco.CurrentSpeed = 0.5;
	CheckIs("apparent: 20", loco.Apparent_Speed(), 20);
	loco.CurrentSpeed = 0.99;
	CheckIs("apparent: 39.6 is 39", loco.Apparent_Speed(), 39);
	loco.CurrentSpeed = 0.0;

	Check("shadow point", loco.Shadow_Point().X == 0 && loco.Shadow_Point().Y == 0);
	Check("ion sensitive", loco.Is_Ion_Sensitive());
	t.Type.HunterSeeker = true;
	Check("hunter seeker: not ion sensitive", !loco.Is_Ion_Sensitive());
	t.Type.HunterSeeker = false;

	// Layer: Top above the ground.
	CheckIs("layer on the ground", static_cast<int>(loco.In_Which_Layer()), static_cast<int>(Layer::Ground));
	t.Plane.Height = 1;
	CheckIs("layer above", static_cast<int>(loco.In_Which_Layer()), static_cast<int>(Layer::Top));
	t.Plane.Height = -1;
	CheckIs("layer below", static_cast<int>(loco.In_Which_Layer()), static_cast<int>(Layer::Ground));
	t.Plane.Height = 0;

	// Status and clear of the ground.
	CheckIs("status: idle", loco.Get_Status(), 3);
	loco.HasMoveOrder = true;
	CheckIs("status: flying", loco.Get_Status(), 2);
	loco.IsTakingOff = true;
	CheckIs("status: taking off", loco.Get_Status(), 0);
	loco.IsLanding = true;
	CheckIs("status: landing", loco.Get_Status(), 1);
	Check("clear: landing is not", !loco.Is_Clear_Of_Ground());
	loco.IsLanding = false;
	loco.FlightLevel = 600;
	t.Plane.Height = 299;
	Check("clear: taking off under half way", !loco.Is_Clear_Of_Ground());
	t.Plane.Height = 300;
	Check("clear: taking off half way", loco.Is_Clear_Of_Ground());
	loco.IsTakingOff = false;
	t.Plane.Height = 0;
	Check("clear: neither", loco.Is_Clear_Of_Ground());
	loco.HasMoveOrder = false;

	// Do_Turn sets the turret facing at once.
	loco.Do_Turn(Dir(0x2400));
	CheckIs("turn: turret facing", t.Plane.SecondaryFacing.Current().Raw, 0x2400);
	CheckIs("turn: body untouched", t.Plane.PrimaryFacing.Current().Raw, 0);
	Check("powered", loco.Is_Powered());
}

void TestDrift(Things & t)
{
	Ready(t);
	FlyLocomotionClass & loco = t.Loco;
	// Power off while still: no drift; the base's answer (no power).
	Check("power off still: unpowered", !loco.Power_Off() && !loco.Powered && !loco.unknown_bool_53);
	// In flight: a drift of 20 to 30 either way starts.
	Ready(t);
	loco.HasMoveOrder = true;
	loco.unknown_58 = 7;
	int const expected = NextTurn();
	Check("power off flying: unpowered", !loco.Power_Off() && !loco.Powered);
	Check("power off flying: drifting", loco.unknown_bool_53 && loco.unknown_54 == expected && loco.unknown_58 == 0);
	Check("power off flying: turn in range", (expected >= 20 && expected <= 30) || (expected <= -20 && expected >= -30));
	int const again = NextTurn();
	loco.unknown_bool_53 = false;
	loco.Start_Drift();
	Check("start drift", loco.unknown_bool_53 && loco.unknown_54 == again);

	// Drifting without power: the body turns by the turn times 256 and the
	// turn eases by one.
	t.Plane.PrimaryFacing.SetCurrent(Dir(0x1000));
	loco.Powered = false;
	loco.unknown_bool_53 = true;
	loco.unknown_54 = 3;
	loco.Drift();
	CheckIs("drift: turned 3 * 256", t.Plane.PrimaryFacing.Current().Raw, 0x1300);
	CheckIs("drift: eased", loco.unknown_54, 2);
	loco.unknown_54 = -2;
	loco.Drift();
	CheckIs("drift: turned back 2 * 256", t.Plane.PrimaryFacing.Current().Raw, 0x1100);
	CheckIs("drift: eased up", loco.unknown_54, -1);
	loco.unknown_54 = 0;
	loco.Drift();
	Check("drift: no turn left", t.Plane.PrimaryFacing.Current().Raw == 0x1100 && loco.unknown_54 == 0
		&& loco.unknown_bool_53);
	// A dead aircraft, or one not drifting: nothing.
	loco.unknown_54 = 5;
	t.Plane.Health = 0;
	loco.Drift();
	Check("drift: dead", loco.unknown_54 == 5 && t.Plane.PrimaryFacing.Current().Raw == 0x1100);
	t.Plane.Health = 100;
	loco.unknown_bool_53 = false;
	loco.Drift();
	Check("drift: not drifting", loco.unknown_54 == 5);
	// With power again the drift ends (the cell's veins asked; none here).
	loco.unknown_bool_53 = true;
	loco.Powered = true;
	loco.Drift();
	Check("drift: power back", !loco.unknown_bool_53 && loco.unknown_54 == 5
		&& t.Plane.PrimaryFacing.Current().Raw == 0x1100);
}

void TestTakeOffAndLand(Things & t)
{
	Ready(t);
	FlyLocomotionClass & loco = t.Loco;
	// Being warped out: nothing.
	t.Plane.BeingWarpedOut = true;
	loco.IsLanding = true;
	loco.Take_Off();
	Check("take off warped: nothing", loco.IsLanding && !loco.IsTakingOff && loco.FlightLevel == 0);
	t.Plane.BeingWarpedOut = false;
	// On the ground: taking off, tracked over its cell, at the type's
	// flight level, the body turned to where the turret wants to face.
	t.Plane.SecondaryFacing.SetDesired(Dir(0x6000));
	loco.Take_Off();
	Check("take off: flags", !loco.IsLanding && loco.IsTakingOff);
	CheckIs("take off: flight level", loco.FlightLevel, 600);
	Check("take off: tracked", t.Plane.LastFlightMapCoords.X == 5 && t.Plane.LastFlightMapCoords.Y == 5);
	CheckIs("take off: body turned", t.Plane.PrimaryFacing.Current().Raw, 0x6000);
	AircraftTrackerClass::Instance.Remove(&t.Plane);
	// In the air already, tracked: neither again; the rules' level for -1.
	t.Plane.Height = 100;
	t.Plane.LastFlightMapCoords = CellStruct{2, 2};
	t.Plane.PrimaryFacing.SetCurrent(Dir(0x1000));
	t.Type.FlightLevel = -1;
	world->Rules.FlightLevel = 1500;
	loco.Take_Off();
	CheckIs("take off flying: the rules' level", loco.FlightLevel, 1500);
	Check("take off flying: not re-tracked", t.Plane.LastFlightMapCoords.X == 2 && t.Plane.LastFlightMapCoords.Y == 2);
	CheckIs("take off flying: body not turned", t.Plane.PrimaryFacing.Current().Raw, 0x1000);
	t.Type.FlightLevel = 600;

	// Land: an aircraft that is not airport bound just lands.
	Ready(t);
	loco.IsTakingOff = true;
	loco.WasLanding = true;
	loco.FlightLevel = 600;
	loco.Land();
	Check("land", loco.IsLanding && !loco.IsTakingOff && !loco.WasLanding && loco.FlightLevel == 0);
	// Airport bound with no building in contact under it: it goes idle.
	Ready(t);
	t.Type.AirportBound = true;
	loco.IsTakingOff = true;
	loco.FlightLevel = 600;
	loco.Land();
	Check("land airport bound, no pad: idle", t.Plane.EnterIdles == 1 && !t.Plane.LastEnterIdleInitial
		&& t.Plane.LastEnterIdleUnused);
	Check("land airport bound, no pad: still flying", loco.IsTakingOff && !loco.IsLanding && loco.FlightLevel == 600);
	// On the Enter mission the planning token is not asked; the same.
	t.Plane.CurrentMission = Mission::Enter;
	loco.Land();
	CheckIs("land entering, no pad: idle", t.Plane.EnterIdles, 2);
	t.Type.AirportBound = false;
}

void TestStream(Things & t)
{
	Ready(t);
	FlyLocomotionClass & loco = t.Loco;
	loco.LinkedTo = nullptr;
	loco.Owner = nullptr;
	loco.AirportBound = true;
	loco.MovingDestination = CoordStruct{1, 2, 3};
	loco.XYZ2 = CoordStruct{4, 5, 6};
	loco.HasMoveOrder = true;
	loco.FlightLevel = 600;
	loco.TargetSpeed = 0.75;
	loco.CurrentSpeed = 0.5;
	loco.IsLanding = true;
	loco.unknown_54 = -3;
	loco.unknown_58 = 9;
	loco.IsElevating = true;
	ByteStream out;
	CheckIs("save: ok", loco.LocomotionClass::Save(&out, 1), 0);
	CheckIs("save: id and 0x60 bytes", static_cast<long long>(out.Bytes.size()), 4 + 0x60);
	Check("save: vtables", out.Word(4) == 0x7E8AC0u && out.Word(8) == 0x7E89F4u);
	ClearSwizzles();
	FlyLocomotionClass * const in = new FlyLocomotionClass();
	out.Position = 0;
	CheckIs("load: ok", in->Load(&out), 0);
	Check("load: fields", in->AirportBound && Is(in->MovingDestination, 1, 2, 3) && Is(in->XYZ2, 4, 5, 6)
		&& in->HasMoveOrder && in->FlightLevel == 600 && in->TargetSpeed == 0.75 && in->CurrentSpeed == 0.5
		&& in->IsLanding && !in->IsTakingOff && in->unknown_54 == -3 && in->unknown_58 == 9 && in->IsElevating);
	ClearSwizzles();
	delete in;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	Things * const things = new Things;
	TestBasics(*things);
	TestDrift(*things);
	TestTakeOffAndLand(*things);
	TestStream(*things);
	AircraftTrackerClass::Instance.Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
