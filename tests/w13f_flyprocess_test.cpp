// VERIFIES 0x4CCB40
// VERIFIES 0x4CD2A0
// VERIFIES 0x4CE680
// VERIFIES 0x4CD510
// VERIFIES 0x413CD0
// VERIFIES 0x4D0180
// The aircraft locomotor's frame (Process), the landing and
// take-off driver, the take-off step, the map's edge and the descent
// question (wave 13a), on the wave 10a ground. The helpers not converted
// yet answer through recording handlers. Expected values by hand; the
// take-off facing from a Python model of the atan2 formula (east: 0x3FFF).
#include "w13f_common.h"

#include "aircraft/aircrafttrackerclass.h"
#include "game/initialvalues.h"
#include "housetype/housetypeclass.h"
#include "locomotion/flylocomotionclass.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "techno/passengersclass.h"

using namespace W13f;

namespace {

World * world = nullptr;

constexpr int Frame = 100;

struct Things
{
	HouseTypeClass Country;
	HouseClass House;
	AircraftTypeClass Type;
	UnitTypeClass TankType;
	Plane Jet;
	Vehicle Tank;
	FlyLocomotionClass Loco;
	Things()
	{
		House.Type = &Country;
		House.ArrayIndex = 0;
		Tank.Type = &TankType;
		Tank.Owner = &House;
		Jet.Type = &Type;
		Jet.Owner = &House;
	}
	~Things()
	{
		Jet.Locomotor = nullptr;
		Jet.Destination = nullptr;
		Jet.Target = nullptr;
		Jet.Type = nullptr;
		Jet.Owner = nullptr;
		Tank.Type = nullptr;
		Tank.Owner = nullptr;
	}
};

void Ready(Things & t)
{
	world->Reset();
	Unsorted::CurrentFrame = Frame;
	t.Type.AirportBound = false;
	t.Type.Landable = true;
	t.Type.FlyBy = false;
	t.Type.Fighter = false;
	t.Type.Speed = 40;
	t.Type.FlightLevel = 600;
	t.Type.AuxSound1 = -1;
	Plane & jet = t.Jet;
	jet.Height = 0;
	jet.Target = nullptr;
	jet.Destination = nullptr;
	jet.Ammo = 0;
	jet.IsLocked = false;
	jet.Spawned = false;
	jet.IsInPlayfield = false;
	jet.OnBridge = false;
	jet.IsCarryallNotLanding = false;
	jet.CurrentMission = Mission::Guard;
	jet.QueuedMission = Mission::None;
	jet.LastFlightMapCoords = CellStruct{0, 0};
	jet.DestinationsSet = 0;
	jet.LastDestinationSet = nullptr;
	jet.DamagesReceived = 0;
	jet.Stuns = 0;
	jet.UnInits = 0;
	jet.FirstLinkSends.clear();
	jet.PrimaryFacing = FacingClass(4);
	jet.PrimaryFacing.SetCurrent(Dir(0));
	jet.SecondaryFacing = FacingClass(4);
	jet.SecondaryFacing.SetCurrent(Dir(0));
	Place(jet, Centre(5, 5));
	jet.Locomotor = &t.Loco;
	t.TankType.FlightLevel = 300;
	Place(t.Tank, Centre(9, 9));
	t.Tank.Height = 0;
	t.Tank.DestinationsSet = 0;
	t.Tank.LastDestinationSet = nullptr;
	t.Tank.DamagesReceived = 0;
	t.Loco.~FlyLocomotionClass();
	new (&t.Loco) FlyLocomotionClass();
	t.Loco.Link_To_Object(&jet);
}

bool Is(CoordStruct const & coord, int x, int y, int z)
{
	return coord.X == x && coord.Y == y && coord.Z == z;
}

// What the helpers that are not converted yet were asked.
struct Calls
{
	int Flights = 0;
	int Landings = 0;
	std::vector<std::pair<int, CoordStruct>> Toward;
	int LandingHeight = -1; // the height a landing step leaves, when not -1
	Plane * Jet = nullptr;
};

void TestProcess(Things & t)
{
	Calls calls;
	Pending::Handler flight(0x4CD600, [&](FlyLocomotionClass *) { ++calls.Flights; });
	Pending::Handler toward(0x4CEFB0, [&](FlyLocomotionClass *, int unknown, CoordStruct to) {
		calls.Toward.push_back({unknown, to});
		return 0;
	});
	Pending::Handler landing(0x4CE840, [&](FlyLocomotionClass *) {
		++calls.Landings;
		return true;
	});
	Ready(t);
	FlyLocomotionClass & loco = t.Loco;
	Plane & jet = t.Jet;
	// At full speed with no flight level: the type's; the frame's flight
	// asked; still: not moving.
	loco.TargetSpeed = 1.0;
	Check("process: not moving", !loco.Process());
	CheckIs("process: flight level", loco.FlightLevel, 600);
	CheckIs("process: the flight asked", calls.Flights, 1);
	Check("process: on the map, in the playfield", jet.IsInPlayfield);
	Check("process: no destination, nothing flown", calls.Toward.empty());
	// Under full speed, or with a level: kept.
	loco.FlightLevel = 0;
	loco.TargetSpeed = 0.99;
	loco.Process();
	CheckIs("process: under full speed", loco.FlightLevel, 0);
	loco.TargetSpeed = __builtin_nan("");
	loco.Process();
	CheckIs("process: NaN speed", loco.FlightLevel, 0);
	loco.TargetSpeed = 1.0;
	loco.FlightLevel = 7;
	loco.Process();
	CheckIs("process: a level kept", loco.FlightLevel, 7);
	// Landing: no level taken (the landing step asked).
	loco.FlightLevel = 0;
	loco.IsLanding = true;
	loco.Process();
	Check("process: landing keeps 0", loco.FlightLevel == 0 && calls.Landings == 1);
	loco.IsLanding = false;

	// The next mission when ready.
	jet.QueuedMission = Mission::Attack;
	jet.Ready = false; // the fake's slot 128
	loco.Process();
	Check("process: not ready, not started", jet.CurrentMission == Mission::Guard);
	jet.Ready = true;
	loco.Process();
	Check("process: ready, started", jet.CurrentMission == Mission::Attack);
	jet.CurrentMission = Mission::Guard;
	jet.QueuedMission = Mission::None;

	// Flying toward the destination: in the air with one, neither landing
	// nor taking off.
	jet.Height = 300;
	loco.MovingDestination = Centre(8, 8, 600);
	loco.HasMoveOrder = true;
	Check("process: moving", loco.Process());
	Check("process: flown toward it", calls.Toward.size() == 1 && calls.Toward[0].first == 1
		&& Is(calls.Toward[0].second, Centre(8, 8).X, Centre(8, 8).Y, 600));
	loco.IsTakingOff = true;
	loco.Process();
	CheckIs("process: taking off, not flown", static_cast<int>(calls.Toward.size()), 1);
	loco.IsTakingOff = false;
	jet.Height = 0;
	loco.Process();
	CheckIs("process: on the ground, not flown", static_cast<int>(calls.Toward.size()), 1);
	jet.Height = 300;
	jet.Health = 0;
	loco.Process();
	CheckIs("process: no health, not flown", static_cast<int>(calls.Toward.size()), 1);
	jet.Health = 100;
	// Unpowered or not alive: false at once (the flight still asked).
	int const flights = calls.Flights;
	loco.Powered = false;
	jet.IsInPlayfield = false;
	Check("process: unpowered", !loco.Process() && calls.Flights == flights + 1 && !jet.IsInPlayfield);
	loco.Powered = true;
	jet.IsAlive = false;
	Check("process: not alive", !loco.Process() && !jet.IsInPlayfield);
	jet.IsAlive = true;
	CheckIs("process: neither flew", static_cast<int>(calls.Toward.size()), 1);
	AircraftTrackerClass::Instance.Clear();
}

void TestLandingTakeoff(Things & t)
{
	Calls calls;
	calls.Jet = &t.Jet;
	Pending::Handler landing(0x4CE840, [&](FlyLocomotionClass *) {
		++calls.Landings;
		if (calls.LandingHeight >= 0) {
			calls.Jet->Height = calls.LandingHeight;
		}
		return true;
	});
	int clearAsked = 0;
	bool clear = true;
	AbstractClass * clearCell = nullptr;
	Pending::Handler zone(0x4DDC60, [&](FootClass *, AbstractClass * destination) {
		++clearAsked;
		clearCell = destination;
		return clear;
	});
	Ready(t);
	FlyLocomotionClass & loco = t.Loco;
	Plane & jet = t.Jet;
	// An aircraft that cannot land climbs back at once.
	t.Type.Landable = false;
	loco.IsLanding = true;
	loco.IsTakingOff = true;
	Check("not landable: false", !loco.Process_Landing_Takeoff());
	Check("not landable: climbing", loco.IsElevating && !loco.IsLanding && !loco.IsTakingOff && loco.FlightLevel == 600);
	CheckIs("not landable: no step", calls.Landings, 0);
	t.Type.Landable = true;
	// Neither: nothing.
	loco.FlightLevel = 0;
	loco.IsElevating = false;
	loco.Process_Landing_Takeoff();
	Check("neither: nothing", calls.Landings == 0 && !loco.IsElevating);
	// No health: nothing.
	loco.IsLanding = true;
	jet.Health = 0;
	loco.Process_Landing_Takeoff();
	CheckIs("no health: nothing", calls.Landings, 0);
	jet.Health = 100;
	// Landing in the air, the layer unchanged: the step only.
	jet.Height = 300;
	loco.Process_Landing_Takeoff();
	Check("landing step", calls.Landings == 1 && clearAsked == 0 && jet.FirstLinkSends.empty());
	// Down on the ground where it may land: no destination, RequestTether.
	calls.LandingHeight = 0;
	jet.Destination = &t.Tank;
	loco.Process_Landing_Takeoff();
	Check("landed: the zone asked", clearAsked == 1 && clearCell == &world->At(5, 5));
	Check("landed: no destination", jet.DestinationsSet == 1 && jet.LastDestinationSet == nullptr);
	Check("landed: tether asked", jet.FirstLinkSends.size() == 1 && jet.FirstLinkSends[0] == RadioCommand::RequestTether);
	// Down where it may not land: up again, 10 leptons.
	jet.Height = 300;
	clear = false;
	loco.Process_Landing_Takeoff();
	Check("no room: taking off", loco.IsTakingOff && clearAsked == 2 && jet.Location.Z == 10 && jet.FirstLinkSends.size() == 1);
	// Up from the ground while landing: RequestUntether (no contact: no
	// NotifyUnlink).
	jet.Height = 0;
	loco.IsTakingOff = false;
	loco.IsLanding = true;
	calls.LandingHeight = 200;
	loco.Process_Landing_Takeoff();
	Check("up: untether asked", jet.FirstLinkSends.size() == 2 && jet.FirstLinkSends[1] == RadioCommand::RequestUntether);
	jet.Destination = nullptr;

	// The take-off step: up to the flight level of 600 from 0.
	Ready(t);
	loco.FlightLevel = 600;
	loco.IsTakingOff = true;
	loco.IsLanding = true;
	jet.PrimaryFacing.SetDesired(Dir(0x4000));
	jet.Height = 300;
	Check("takeoff step: true", loco.Takeoff_Step());
	Check("takeoff step: flags cleared", !loco.IsTakingOff && !loco.IsLanding);
	Check("takeoff step half way: nothing turned", Desired(jet.SecondaryFacing) == 0 && loco.TargetSpeed == 0.0);
	// Over half way: the body toward the destination (due east), at full
	// speed.
	loco.MovingDestination = Centre(9, 5);
	jet.Height = 301;
	loco.Takeoff_Step();
	Check("takeoff step over half: facing east", Desired(jet.PrimaryFacing) == 0x3FFF && loco.TargetSpeed == 1.0);
	CheckIs("takeoff step over half: turret untouched", Desired(jet.SecondaryFacing), 0);
	// Over two thirds: the turret to where the body is to face.
	jet.Height = 401;
	loco.TargetSpeed = 0.0;
	loco.Takeoff_Step();
	Check("takeoff step over two thirds: turret follows", Desired(jet.SecondaryFacing) == 0x3FFF && loco.TargetSpeed == 0.0);
	// A bridge under it counts off its height.
	Ready(t);
	loco.FlightLevel = 600;
	loco.MovingDestination = Centre(9, 5);
	world->At(5, 5).Flags |= 0x100u;
	jet.Height = 301 + InitialValues::g_8b3cac;
	loco.Takeoff_Step();
	Check("takeoff over a bridge: as 301", loco.TargetSpeed == 1.0 && Desired(jet.SecondaryFacing) == 0);
	jet.OnBridge = true;
	loco.TargetSpeed = 0.0;
	jet.Height = 301;
	loco.Takeoff_Step();
	Check("takeoff on the bridge: its own height", loco.TargetSpeed == 1.0);
	world->At(5, 5).Flags &= ~0x100u;
	AircraftTrackerClass::Instance.Clear();
}

void TestOffMap(Things & t)
{
	Ready(t);
	FlyLocomotionClass & loco = t.Loco;
	Plane & jet = t.Jet;
	// Inside: in the playfield.
	Check("inside: false", !loco.Check_Off_Map() && jet.IsInPlayfield);
	// Outside, not retreating: nothing.
	Place(jet, Centre(0, 0));
	jet.IsInPlayfield = false;
	Check("outside: false", !loco.Check_Off_Map() && !jet.IsInPlayfield && jet.Stuns == 0);
	// Retreating out of the map: gone with its passengers.
	jet.CurrentMission = Mission::Retreat;
	Vehicle * const rider = new Vehicle;
	rider->Type = &t.TankType;
	rider->Owner = &t.House;
	jet.Passengers.AddPassenger(rider);
	t.House.CiviliansEvacuated = false;
	Check("retreat outside: true", loco.Check_Off_Map());
	Check("retreat outside: the passengers gone", jet.Passengers.FirstPassenger == nullptr && jet.Passengers.NumPassengers == 0);
	Check("retreat outside: no civilians counted", !t.House.CiviliansEvacuated);
	Check("retreat outside: stunned and uninited", jet.Stuns == 1 && jet.UnInits == 1);
	// Retreating inside: nothing.
	Ready(t);
	jet.CurrentMission = Mission::Retreat;
	Check("retreat inside: false", !loco.Check_Off_Map() && jet.Stuns == 0);
}

void TestCanDescend(Things & t)
{
	Ready(t);
	FlyLocomotionClass & loco = t.Loco;
	Plane & jet = t.Jet;
	// Not climbing, or landing: may come down.
	Check("not climbing: yes", loco.Can_Descend());
	loco.IsElevating = true;
	loco.IsLanding = true;
	Check("landing: yes", loco.Can_Descend());
	// Locked: never.
	jet.IsLocked = true;
	Check("locked: no", !loco.Can_Descend());
	jet.IsLocked = false;
	loco.IsLanding = false;
	// Climbing: a plain aircraft may, armed or not.
	Check("climbing plain: yes", loco.Can_Descend());
	jet.Ammo = 3;
	Check("climbing plain armed: yes", loco.Can_Descend());
	// A FlyBy type: no.
	t.Type.FlyBy = true;
	Check("flyby: no", !loco.Can_Descend());
	t.Type.FlyBy = false;
	// A fighter: only without ammunition.
	t.Type.Fighter = true;
	Check("fighter armed: no", !loco.Can_Descend());
	jet.Ammo = 0;
	Check("fighter empty: yes", loco.Can_Descend());
	t.Type.Fighter = false;
	// A vehicle (no IFlyControl): only without ammunition.
	loco.Link_To_Object(&t.Tank);
	loco.IsElevating = true;
	t.Tank.Ammo = 1;
	Check("vehicle armed: no", !loco.Can_Descend());
	t.Tank.Ammo = 0;
	Check("vehicle empty: yes", loco.Can_Descend());
}

} // namespace

int main()
{
	static World w;
	world = &w;
	static Things things;
	TestProcess(things);
	TestLandingTakeoff(things);
	TestOffMap(things);
	TestCanDescend(things);
	AircraftTrackerClass::Instance.Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
