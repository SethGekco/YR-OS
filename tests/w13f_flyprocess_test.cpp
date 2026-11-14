// VERIFIES 0x4CCB40
// VERIFIES 0x4CD2A0
// VERIFIES 0x4CE680
// VERIFIES 0x4CD510
// VERIFIES 0x413CD0
// VERIFIES 0x4D0180
// VERIFIES 0x4CCFD0
// The aircraft locomotor's frame (Process), the landing and
// take-off driver, the take-off step, the map's edge and the descent
// question (wave 13a), on the wave 10a ground. The flight, the landing
// step and the approach are converted (wave 13b) and observed by their
// effects, as is Stop_Moving (put back in wave 13b once FootClass
// declared slot 340); the other range's direction helper (0x4265B0)
// answers through a recording handler. Expected
// values by hand; the take-off facing from a Python model of the atan2
// formula (east: 0x3FFF).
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

// The aircraft, its height the scripted Height or, with RealHeight, the
// real one (Location.Z over the floor, ObjectClass's slot 114).
struct Lander : Plane
{
	int GetHeight() const override { return RealHeight ? ObjectClass::GetHeight() : Height; }
	bool RealHeight = false;
};

struct Things
{
	HouseTypeClass Country;
	HouseClass House;
	AircraftTypeClass Type;
	UnitTypeClass TankType;
	Lander Jet;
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
	t.Type.AuxSound2 = -1;
	t.Type.Carryall = false;
	t.Type.IsDropship = false;
	Lander & jet = t.Jet;
	jet.RealHeight = false;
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
	jet.LastMapCoords = CellStruct{0, 0};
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

// What the direction helper of the approach (0x4265B0) was asked: the
// destination of each question.
struct Calls
{
	std::vector<CoordStruct> Toward;
};

void TestProcess(Things & t)
{
	Calls calls;
	Pending::Handler toward(0x4265B0, [&](DirStruct * result, CoordStruct const * from, CoordStruct const * to) {
		(void)from;
		calls.Toward.push_back(*to);
		result->Raw = 0;
		result->Padding = 0;
		return result;
	});
	Ready(t);
	FlyLocomotionClass & loco = t.Loco;
	Lander & jet = t.Jet;
	// At full speed with no flight level: the type's; the frame's flight
	// run (moving in a new cell: the tracker told); still: not moving.
	loco.TargetSpeed = 1.0;
	loco.CurrentSpeed = 0.5;
	Check("process: not moving", !loco.Process());
	CheckIs("process: flight level", loco.FlightLevel, 600);
	Check("process: the flight run", jet.LastFlightMapCoords.X == 5 && jet.LastFlightMapCoords.Y == 5);
	Check("process: on the map, in the playfield", jet.IsInPlayfield);
	Check("process: no destination, nothing flown", calls.Toward.empty());
	loco.CurrentSpeed = 0.0;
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
	// Landing: no level taken (the landing step run: on the ground, down).
	loco.FlightLevel = 0;
	loco.IsLanding = true;
	loco.MovingDestination = jet.Location;
	loco.Process();
	Check("process: landing keeps 0", loco.FlightLevel == 0 && loco.WasLanding && !loco.IsLanding);
	loco.IsLanding = false;
	loco.MovingDestination = CoordStruct{InitialValues::g_8b3c78, InitialValues::g_8b3c7c, InitialValues::g_8b3c80};
	jet.DestinationsSet = 0;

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
	Check("process: flown toward it", calls.Toward.size() == 2 && Is(calls.Toward[1], Centre(8, 8).X, Centre(8, 8).Y, 600));
	loco.IsTakingOff = true;
	loco.Process();
	CheckIs("process: taking off, not flown", static_cast<int>(calls.Toward.size()), 2);
	loco.IsTakingOff = false;
	jet.Height = 0;
	loco.Process();
	CheckIs("process: on the ground, not flown", static_cast<int>(calls.Toward.size()), 2);
	jet.Height = 300;
	jet.Health = 0;
	loco.Process();
	CheckIs("process: no health, not flown", static_cast<int>(calls.Toward.size()), 2);
	jet.Health = 100;
	// Unpowered or not alive: false at once (the flight still run: falling
	// 3 leptons more).
	int const fallen = loco.unknown_58;
	loco.Powered = false;
	jet.IsInPlayfield = false;
	Check("process: unpowered", !loco.Process() && loco.unknown_58 == fallen + 3 && !jet.IsInPlayfield);
	loco.Powered = true;
	jet.IsAlive = false;
	Check("process: not alive", !loco.Process() && !jet.IsInPlayfield);
	jet.IsAlive = true;
	CheckIs("process: neither flew", static_cast<int>(calls.Toward.size()), 2);
	AircraftTrackerClass::Instance.Clear();
}

void TestLandingTakeoff(Things & t)
{
	Ready(t);
	FlyLocomotionClass & loco = t.Loco;
	Lander & jet = t.Jet;
	// An aircraft that cannot land climbs back at once.
	t.Type.Landable = false;
	loco.IsLanding = true;
	loco.IsTakingOff = true;
	Check("not landable: false", !loco.Process_Landing_Takeoff());
	Check("not landable: climbing", loco.IsElevating && !loco.IsLanding && !loco.IsTakingOff && loco.FlightLevel == 600);
	Check("not landable: no step", !loco.WasLanding);
	t.Type.Landable = true;
	// Neither: nothing.
	loco.FlightLevel = 0;
	loco.IsElevating = false;
	loco.Process_Landing_Takeoff();
	Check("neither: nothing", !loco.WasLanding && !loco.IsElevating);
	// No health: nothing.
	loco.IsLanding = true;
	jet.Health = 0;
	loco.Process_Landing_Takeoff();
	Check("no health: nothing", !loco.WasLanding);
	jet.Health = 100;
	// Landing in the air, the layer unchanged: the step only (no speed
	// wanted).
	jet.Height = 300;
	loco.TargetSpeed = 0.7;
	loco.MovingDestination = jet.Location;
	loco.Process_Landing_Takeoff();
	Check("landing step", loco.TargetSpeed == 0.0 && jet.FirstLinkSends.empty());
	// Down on a bridge from its deck (the step lands it: the real height,
	// the deck's height counted off): where it may land (FootClass slot
	// 340, converted: nothing in the cell), no destination (the step's
	// arrival and the landing's), RequestTether.
	int const deck = InitialValues::g_8b3cac;
	world->At(5, 5).Flags |= 0x100u;
	jet.RealHeight = true;
	jet.Location.Z = deck;
	jet.OnBridge = false;
	jet.Destination = &t.Tank;
	loco.Process_Landing_Takeoff();
	Check("landed: on the bridge", jet.OnBridge && jet.Location.Z == deck && !loco.IsLanding);
	Check("landed: no destination", jet.DestinationsSet == 2 && jet.LastDestinationSet == nullptr);
	Check("landed: tether asked", jet.FirstLinkSends.size() == 1 && jet.FirstLinkSends[0] == RadioCommand::RequestTether);
	// Down where it may not land (the vehicle in the cell, another
	// object): up again, 10 leptons over the deck.
	jet.OnBridge = false;
	jet.Location.Z = deck;
	loco.IsLanding = true;
	t.Tank.Location = Centre(5, 5);
	world->At(5, 5).FirstObject = &t.Tank;
	loco.Process_Landing_Takeoff();
	Check("no room: taking off", loco.IsTakingOff && jet.Location.Z == deck + 10 && jet.FirstLinkSends.size() == 1);
	world->At(5, 5).FirstObject = nullptr;
	t.Tank.Location = Centre(9, 9);
	world->At(5, 5).Flags &= ~0x100u;
	// Up from the ground while landing: a loaded Carryall lands at 100
	// leptons (its landing altitude): RequestUntether (no contact: no
	// NotifyUnlink).
	jet.OnBridge = false;
	jet.Location.Z = 0;
	loco.IsTakingOff = false;
	loco.IsLanding = true;
	t.Type.Carryall = true;
	jet.Passengers.AddPassenger(&t.Tank);
	loco.Process_Landing_Takeoff();
	Check("up: untether asked", jet.FirstLinkSends.size() == 2 && jet.FirstLinkSends[1] == RadioCommand::RequestUntether);
	CheckIs("up: at the landing altitude", jet.Location.Z, 100);
	jet.Passengers.RemoveFirstPassenger();
	t.Type.Carryall = false;
	jet.RealHeight = false;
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

void TestStopMoving(Things & t)
{
	// Good_Landing_Spot (0x418E20) and the landing zone question it asks
	// (FootClass slot 340, 0x4DDC60) are converted: a free cell in the
	// usable area answers itself.
	Ready(t);
	FlyLocomotionClass & loco = t.Loco;
	Lander & jet = t.Jet;
	// Not moving: nothing.
	loco.Stop_Moving();
	Check("stop still: nothing", jet.DestinationsSet == 0);
	// An aircraft: to a landing spot at its cell.
	loco.HasMoveOrder = true;
	loco.MovingDestination = Centre(8, 8);
	loco.Stop_Moving();
	Check("stop: heading for the landing spot of its cell", jet.DestinationsSet == 1
		&& jet.LastDestinationSet == &world->At(5, 5));
	Check("stop: the destination kept", Is(loco.MovingDestination, Centre(8, 8).X, Centre(8, 8).Y, 0));
	// Attacking: beside a dock (Nearby_Dock_Spot 0x41A160, converted:
	// without docks or other aircraft of its house, the cell under it).
	jet.CurrentMission = Mission::Attack;
	jet.LastDestinationSet = nullptr;
	loco.Stop_Moving();
	Check("stop attacking: a dock", jet.DestinationsSet == 2 && jet.LastDestinationSet == &world->At(5, 5));
	jet.CurrentMission = Mission::Guard;
	// Outside the usable area (cell 1,0 one level up): the visible area's
	// edge for it.
	world->At(1, 0).Level = 1;
	Place(jet, Centre(1, 0));
	CellStruct const off{1, 0};
	CellStruct edge;
	MapClass::Instance.PickEdgeCell(&edge, &off, true);
	loco.Stop_Moving();
	Check("stop outside: the edge's cell", jet.DestinationsSet == 3
		&& jet.LastDestinationSet == MapClass::Instance.GetCellAt(edge));
	// Spawned: its own cell.
	jet.Spawned = true;
	loco.Stop_Moving();
	Check("stop outside spawned: its cell", jet.DestinationsSet == 4 && jet.LastDestinationSet == &world->At(1, 0));
	world->At(1, 0).Level = 0;
	// On the zero cell: destroyed, no destination.
	Place(jet, Centre(0, 0));
	loco.Stop_Moving();
	Check("stop on the zero cell: destroyed", jet.DamagesReceived == 1 && jet.LastDamage == 100
		&& jet.LastDamageWarhead == RulesClass::Instance->C4Warhead && jet.LastDamageAttacker == nullptr
		&& jet.LastDamageIgnoredDefenses && jet.LastDamagePreventedEscape && jet.LastDamageHouse == nullptr);
	Check("stop on the zero cell: no destination", Is(loco.MovingDestination, 0, 0, 0) && jet.DestinationsSet == 4);
	jet.Spawned = false;

	// A vehicle: a free cell near it in the flying zone (NearByLocation);
	// the wave 10a world has none for that zone, so it destroys itself
	// while it has health.
	Ready(t);
	loco.Link_To_Object(&t.Tank);
	loco.HasMoveOrder = true;
	loco.MovingDestination = Centre(8, 8);
	CellStruct const tankCell{9, 9};
	CellStruct found;
	MapClass::Instance.NearByLocation(found, tankCell, 1, -1, MovementZone::Fly, false, 1, 1, false, false, false, true,
		CellStruct{0, 0}, false, false);
	Check("stop vehicle: no cell in this world", found.X == 0 && found.Y == 0);
	loco.Stop_Moving();
	Check("stop vehicle, no cell: destroyed", t.Tank.DamagesReceived == 1 && t.Tank.LastDamage == 100
		&& t.Tank.LastDamageWarhead == RulesClass::Instance->C4Warhead && t.Tank.DestinationsSet == 0);
	Check("stop vehicle, no cell: no destination", Is(loco.MovingDestination, 0, 0, 0));
	t.Tank.Health = 0;
	loco.MovingDestination = Centre(8, 8);
	loco.Stop_Moving();
	Check("stop vehicle, no cell, no health: nothing", t.Tank.DamagesReceived == 1
		&& Is(loco.MovingDestination, Centre(8, 8).X, Centre(8, 8).Y, 0));
	t.Tank.Health = 100;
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
	TestStopMoving(things);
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
