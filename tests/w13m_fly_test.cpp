// VERIFIES 0x4CD600
// VERIFIES 0x4CE840
// VERIFIES 0x4CEFB0
// VERIFIES 0x4D03D0
// The aircraft locomotor's frame of flight, its landing step and its
// approach (wave 13b), on the wave 10a ground with an aircraft whose
// height is the real one (Location.Z over the floor). The other range's
// direction helper (0x4265B0) is real since wave 14a.
// Expected values by hand; the chopped pitch values from a small Python
// model of the x87 at 53 bits rounding toward zero (/tmp scratch, the
// fractions module): 1 - (256 - 320 x 0.6) / (320 x 0.4) is
// 0.4999999999999998, half of it 0.2499999999999999, 0x3E7FFFFF as a
// float; 0.5 - 0.02 is 0.48, 0x3EF5C28F as a float.
#include "w13f_common.h"
#include "w12a_typerules.h"

#include "aircraft/aircrafttrackerclass.h"
#include "animtype/animtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "housetype/housetypeclass.h"
#include "library/library.h"
#include "locomotion/flylocomotionclass.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cstring>

using namespace W13f;

namespace {

World * world = nullptr;

// The aircraft with its real height (slot 114, ObjectClass's body).
struct Flyer : Plane
{
	int GetHeight() const override { return ObjectClass::GetHeight(); }
};

struct Things
{
	HouseTypeClass Country;
	HouseClass House;
	AircraftTypeClass Type;
	Flyer Jet;
	FlyLocomotionClass Loco;
	Things()
	{
		House.Type = &Country;
		House.ArrayIndex = 0;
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
	}
};

void Ready(Things & t, int z = 0)
{
	world->Reset();
	Unsorted::CurrentFrame = 100;
	AircraftTypeClass & type = t.Type;
	type.AirportBound = false;
	type.Landable = true;
	type.FlyBy = false;
	type.Fighter = false;
	type.Carryall = false;
	type.IsDropship = false;
	type.HunterSeeker = false;
	type.Speed = 40;
	type.FlightLevel = 600;
	type.SlowdownDistance = 500;
	type.PitchAngle = 0.5;
	type.AuxSound1 = -1;
	type.AuxSound2 = -1;
	type.ImpactLandSound = -1;
	type.ImpactWaterSound = -1;
	type.Weapon[0].WeaponType = nullptr;
	Flyer & jet = t.Jet;
	jet.Target = nullptr;
	jet.Destination = nullptr;
	jet.Ammo = 0;
	jet.IsLocked = false;
	jet.Spawned = false;
	jet.IsInPlayfield = false;
	jet.OnBridge = false;
	jet.IsSelected = false;
	jet.PitchAngle = 0.0f;
	jet.CurrentMission = Mission::Guard;
	jet.QueuedMission = Mission::None;
	jet.LastFlightMapCoords = CellStruct{0, 0};
	jet.LastMapCoords = CellStruct{0, 0};
	jet.SpeedPercentage = 1.0;
	jet.DestinationsSet = 0;
	jet.LastDestinationSet = nullptr;
	jet.DamagesReceived = 0;
	jet.UnInits = 0;
	jet.Marks = 0;
	jet.PrimaryFacing = FacingClass(4);
	jet.PrimaryFacing.SetCurrent(Dir(0x3FFF));
	jet.SecondaryFacing = FacingClass(4);
	jet.SecondaryFacing.SetCurrent(Dir(0));
	Place(jet, Centre(5, 5, z));
	jet.Locomotor = &t.Loco;
	t.Loco.~FlyLocomotionClass();
	new (&t.Loco) FlyLocomotionClass();
	t.Loco.Link_To_Object(&jet);
	jet.Marks = 0;
}

bool Is(CoordStruct const & coord, int x, int y, int z)
{
	return coord.X == x && coord.Y == y && coord.Z == z;
}

bool Tracked(TechnoClass * object)
{
	for (auto & row : AircraftTrackerClass::Instance.TrackerVectors) {
		for (auto & list : row) {
			for (int i = 0; i < list.Count; ++i) {
				if (list.Items[i] == object) {
					return true;
				}
			}
		}
	}
	return false;
}

unsigned FloatBits(float value)
{
	unsigned bits;
	std::memcpy(&bits, &value, sizeof(bits));
	return bits;
}

// The C4 warhead with one explosion type, lent to the rules.
struct C4
{
	C4() : Lent(Warhead.AnimList, Items, 1)
	{
		Type.End = 10;
		Type.Rate = 1;
		Items[0] = &Type;
		world->Rules.C4Warhead = &Warhead;
	}
	~C4() { world->Rules.C4Warhead = nullptr; }
	AnimTypeClass Type;
	AnimTypeClass * Items[1];
	WarheadTypeClass Warhead;
	LentArray<AnimTypeClass *> Lent;
};

// The animations made since `anims` taken off the display layers and
// dropped.
void Drop(int anims, int destroyed)
{
	Game::IsActive = true;
	for (int i = anims; i < AnimClass::Array.Count; ++i) {
		AnimClass::Array.Items[i]->Limbo();
	}
	Game::IsActive = false;
	DropAnims(anims, destroyed);
}

void TestFlightStill(Things & t)
{
	Ready(t);
	FlyLocomotionClass & loco = t.Loco;
	Flyer & jet = t.Jet;
	// In a new cell while moving: the tracker told (the cell recorded).
	loco.CurrentSpeed = 0.5;
	LTRBStruct const bounds = MapClass::Instance.MapCoordBounds;
	MapClass::Instance.MapCoordBounds.Right = 40; // 2 cells a tracker column
	MapClass::Instance.MapCoordBounds.Bottom = 40;
	loco.Update_Flight();
	MapClass::Instance.MapCoordBounds = bounds;
	Check("still: new cell recorded", jet.LastFlightMapCoords.X == 5 && jet.LastFlightMapCoords.Y == 5);
	Check("still: tracked", Tracked(&jet));
	// Not moving: no Mark, nothing else.
	CheckIs("still: no marks", jet.Marks, 0);
	Check("still: in place", Is(jet.Location, Centre(5, 5).X, Centre(5, 5).Y, 0));
	// Without speed: the tracker is not told.
	loco.CurrentSpeed = 0.0;
	jet.LastFlightMapCoords = CellStruct{1, 1};
	loco.Update_Flight();
	Check("still: no speed, not told", jet.LastFlightMapCoords.X == 1 && jet.LastFlightMapCoords.Y == 1);
	// Entering stops a climb.
	jet.CurrentMission = Mission::Enter;
	loco.IsElevating = true;
	loco.Update_Flight();
	Check("still: entering, not climbing", !loco.IsElevating);
	// A guard with a destination queues a move (not airport-bound).
	jet.CurrentMission = Mission::Guard;
	jet.Destination = &world->At(7, 7);
	loco.AirportBound = true;
	loco.Update_Flight();
	Check("still: airport-bound, nothing queued", jet.QueuedMission == Mission::None);
	loco.AirportBound = false;
	loco.Update_Flight();
	Check("still: move queued", jet.QueuedMission == Mission::Move);
	jet.Destination = nullptr;
	AircraftTrackerClass::Instance.Clear();
}

void TestFlightFall(Things & t)
{
	static C4 * c4 = new C4;
	(void)c4;
	FlyLocomotionClass & loco = t.Loco;
	Flyer & jet = t.Jet;
	// Unpowered in the air: 3 leptons the first frame, 6 the next.
	Ready(t, 300);
	loco.Powered = false;
	loco.Update_Flight();
	Check("fall: 3 down", jet.Location.Z == 297 && loco.unknown_58 == 3);
	CheckIs("fall: marked up and down", jet.Marks, 2);
	loco.Update_Flight();
	CheckIs("fall: 6 more", jet.Location.Z, 291);
	// Dead (powered): 1 more each frame.
	Ready(t, 300);
	jet.Health = 0;
	loco.Update_Flight();
	Check("fall dead: 1 down", jet.Location.Z == 299 && loco.unknown_58 == 1);
	// Dead to the ground: gone (UnInit), on the ground, off the tracker.
	Ready(t, 2);
	jet.Health = 0;
	AircraftTrackerClass::Instance.Add(&jet);
	loco.Update_Flight(); // 1 down, still 1 up
	CheckIs("fall dead: at 1", jet.Location.Z, 1);
	loco.Update_Flight(); // 2 down: under the ground
	Check("fall dead: gone", jet.UnInits == 1 && jet.Location.Z == 0);
	Check("fall dead: off the tracker", !Tracked(&jet));
	CheckIs("fall dead: no damage", jet.DamagesReceived, 0);
	// Dead over cell (1, 1), not legal: gamemd never lowers it (never
	// down, never gone); LIBRARY Delta6 (Phobos 0.5's fix): gone at once.
	Check("off the map: cell (1, 1) is not legal", !MapClass::Instance.CoordinatesLegal(CellStruct{1, 1}));
	Ready(t, 2);
	Place(jet, Centre(1, 1, 2));
	jet.LastFlightMapCoords = CellStruct{1, 1};
	jet.Health = 0;
	AircraftTrackerClass::Instance.Add(&jet);
	loco.Update_Flight();
	loco.Update_Flight();
	Check("off the map, dead: never down, not gone", jet.UnInits == 0 && jet.Location.Z == 2);
	Library::Select(Library::Id::Delta6);
	loco.Update_Flight();
	Library::Clear();
	Check("off the map, dead, delta6: gone, off the tracker", jet.UnInits == 1 && !Tracked(&jet));
	// Alive to the ground: all its health as C4 damage, the explosion.
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	Ready(t, 2);
	loco.Powered = false;
	jet.Health = 70;
	jet.DamagesReceived = 0;
	Game::IsActive = true;
	loco.Update_Flight();
	Game::IsActive = false;
	Check("fall alive: damaged first by its own health", jet.DamagesReceived >= 1);
	Check("fall alive: C4", jet.LastDamageWarhead == world->Rules.C4Warhead && jet.LastDamageIgnoredDefenses
		&& jet.LastDamagePreventedEscape);
	Check("fall alive: not uninited", jet.UnInits == 0 && jet.Location.Z == 0);
	AnimClass * const anim = AnimClass::Array.Count == anims + 1 ? AnimClass::Array.Items[anims] : nullptr;
	Check("fall alive: one explosion", anim != nullptr);
	if (anim != nullptr) {
		Check("fall alive: explosion where it fell", Is(anim->Location, Centre(5, 5).X, Centre(5, 5).Y, -1));
	}
	Drop(anims, destroyed);
	AircraftTrackerClass::Instance.Clear();
}

void TestFlightMove(Things & t)
{
	FlyLocomotionClass & loco = t.Loco;
	Flyer & jet = t.Jet;
	// East at half of speed 40: 20 leptons; at the flight level, far
	// from the destination (1004 > SlowdownDistance): full speed wanted,
	// the speed eased up by 0.1.
	Ready(t, 600);
	loco.FlightLevel = 600;
	loco.HasMoveOrder = true;
	loco.MovingDestination = Centre(9, 5, 600);
	loco.CurrentSpeed = 0.5;
	loco.Update_Flight();
	Check("move: 20 east", Is(jet.Location, Centre(5, 5).X + 20, Centre(5, 5).Y, 600));
	Check("move: full speed wanted", loco.TargetSpeed == 1.0);
	Check("move: eased to 0.6", loco.CurrentSpeed == 0.6);
	CheckIs("move: marked up and down", jet.Marks, 2);
	// Climbing: 20 a frame, 10 loaded, 16 for a dropship; at most to the
	// flight level.
	Ready(t, 300);
	loco.FlightLevel = 600;
	loco.HasMoveOrder = true;
	loco.MovingDestination = Centre(9, 5, 600);
	jet.OnBridge = false;
	loco.Update_Flight();
	CheckIs("climb: 20", jet.Location.Z, 320);
	Ready(t, 300);
	loco.FlightLevel = 600;
	loco.HasMoveOrder = true;
	Vehicle * const rider = new Vehicle;
	UnitTypeClass riderType;
	rider->Type = &riderType;
	rider->Owner = &t.House;
	jet.Passengers.AddPassenger(rider);
	loco.Update_Flight();
	CheckIs("climb loaded: 10", jet.Location.Z, 310);
	delete jet.Passengers.RemoveFirstPassenger();
	Ready(t, 300);
	t.Type.IsDropship = true;
	loco.FlightLevel = 600;
	loco.HasMoveOrder = true;
	loco.Update_Flight();
	CheckIs("climb dropship: 16", jet.Location.Z, 316);
	Ready(t, 595);
	loco.FlightLevel = 600;
	loco.HasMoveOrder = true;
	loco.Update_Flight();
	CheckIs("climb: the last 5", jet.Location.Z, 600);
	// Coming down: a twentieth, between 20 and 50; then drawn 5 leptons
	// toward the destination cell's centre (due east).
	Ready(t, 700);
	loco.FlightLevel = 600;
	loco.HasMoveOrder = true;
	loco.MovingDestination = Centre(9, 5, 600);
	loco.Update_Flight();
	Check("descend: 20 down, 5 east", Is(jet.Location, Centre(5, 5).X + 5, Centre(5, 5).Y, 680));
	Ready(t, 2000);
	loco.FlightLevel = 600;
	loco.HasMoveOrder = true;
	loco.Update_Flight();
	CheckIs("descend: 50 at most", jet.Location.Z, 1950);
	// A dropship not landing: by its height up to 16 at its type's flight
	// level, 6 at another; landing: a twentieth of the difference plus
	// 10, at most 48.
	Ready(t, 700);
	t.Type.IsDropship = true;
	loco.FlightLevel = 600;
	loco.HasMoveOrder = true;
	loco.Update_Flight();
	CheckIs("descend dropship: 16", jet.Location.Z, 684);
	Ready(t, 700);
	t.Type.IsDropship = true;
	loco.FlightLevel = 650;
	loco.HasMoveOrder = true;
	loco.Update_Flight();
	CheckIs("descend dropship other level: 6", jet.Location.Z, 694);
	Ready(t, 700);
	t.Type.IsDropship = true;
	loco.FlightLevel = 600;
	loco.IsLanding = true;
	loco.HasMoveOrder = true;
	loco.Update_Flight();
	CheckIs("descend dropship landing: 15", jet.Location.Z, 685);
	// Entering a helipad: not drawn toward it.
	t.Type.IsDropship = false;
	AircraftTrackerClass::Instance.Clear();
}

void TestFlightSpeed(Things & t)
{
	FlyLocomotionClass & loco = t.Loco;
	Flyer & jet = t.Jet;
	// Close (100 leptons, a fifth of the slowdown): 0.1 wanted.
	Ready(t, 600);
	loco.FlightLevel = 600;
	loco.HasMoveOrder = true;
	loco.MovingDestination = Centre(5, 5, 600);
	loco.MovingDestination.X += 100;
	t.Type.SlowdownDistance = 2000;
	loco.Update_Flight();
	Check("speed: 0.1 wanted", loco.TargetSpeed == 0.1);
	// Within 0x55: none wanted, the speed halved (0.4 to 0.2), then eased
	// down to 0.1; on its cell with nothing to do: landing.
	Ready(t, 600);
	loco.FlightLevel = 600;
	loco.HasMoveOrder = true;
	loco.MovingDestination = Centre(5, 5, 600);
	loco.MovingDestination.X += 64;
	loco.CurrentSpeed = 0.4;
	loco.Update_Flight();
	Check("speed: none wanted", loco.TargetSpeed == 0.0);
	Check("speed: halved and eased", loco.CurrentSpeed == 0.1);
	Check("speed: landing", loco.IsLanding);
	// A HunterSeeker: full with a target, none without.
	Ready(t, 600);
	t.Type.HunterSeeker = true;
	loco.FlightLevel = 600;
	loco.HasMoveOrder = true;
	loco.MovingDestination = Centre(9, 5, 600);
	loco.Update_Flight();
	Check("hunter: none", loco.TargetSpeed == 0.0);
	jet.Target = &world->At(9, 5);
	loco.Update_Flight();
	Check("hunter: full", loco.TargetSpeed == 1.0);
	jet.Target = nullptr;
	t.Type.HunterSeeker = false;
	// Locked (it may not come down): full speed even on its cell.
	Ready(t, 600);
	loco.FlightLevel = 600;
	loco.HasMoveOrder = true;
	loco.MovingDestination = Centre(5, 5, 600);
	jet.IsLocked = true;
	loco.Update_Flight();
	Check("locked: full", loco.TargetSpeed == 1.0 && !loco.IsLanding);
	jet.IsLocked = false;
	// A dropship pitches up over the last 40% of the slowdown: 256 of
	// 320 leptons is half way (by the model), half of the type's 0.5.
	Ready(t, 600);
	t.Type.IsDropship = true;
	t.Type.SlowdownDistance = 320;
	loco.FlightLevel = 600;
	loco.HasMoveOrder = true;
	loco.MovingDestination = Centre(5, 5, 600);
	loco.MovingDestination.X += 256 + 20; // 256 after this frame's 20-lepton step
	loco.CurrentSpeed = 0.5;
	loco.Update_Flight();
	CheckIs("pitch: a quarter by the model", FloatBits(jet.PitchAngle), 0x3E7FFFFF);
	// Nearer than 0.6 of it (236 of 512 after the step): the whole angle.
	Ready(t, 600);
	t.Type.IsDropship = true;
	t.Type.SlowdownDistance = 512;
	loco.FlightLevel = 600;
	loco.HasMoveOrder = true;
	loco.MovingDestination = Centre(5, 5, 600);
	loco.MovingDestination.X += 256;
	loco.CurrentSpeed = 0.5;
	loco.Update_Flight();
	Check("pitch: at most the type's", jet.PitchAngle == 0.5f);
	// Both speeds none short of the destination: 0.05 for the pitch (the
	// ease takes it back to none in the same frame).
	Ready(t, 600);
	t.Type.IsDropship = true;
	t.Type.SlowdownDistance = 1024; // 64 / 1024 under 0.1
	loco.FlightLevel = 600;
	loco.HasMoveOrder = true;
	loco.MovingDestination = Centre(5, 5, 600);
	loco.MovingDestination.X += 64;
	loco.CurrentSpeed = 0.0;
	loco.Update_Flight();
	Check("pitch: from the 0.05", jet.PitchAngle == 0.5f && loco.CurrentSpeed == 0.0);
	t.Type.IsDropship = false;
	t.Type.SlowdownDistance = 500;
	AircraftTrackerClass::Instance.Clear();
}

void TestFlightOffMap(Things & t)
{
	FlyLocomotionClass & loco = t.Loco;
	Flyer & jet = t.Jet;
	// 40 leptons east from x 0x8E4 (cell 8) into cell 9, off the legal
	// cells (x - y reaches 4 at (9, 5)), while leaving the map (Spawned,
	// no team, in the playfield). (9, 5)'s visible column is 14 (by hand:
	// (9 - 5) / 2 + 4 / 2 + 10).
	auto step = [&](int right, bool flyBy, bool spawned) {
		Ready(t, 600);
		t.Type.FlyBy = flyBy;
		jet.Location = Centre(8, 5, 600);
		jet.Location.X += 100;
		jet.Team = nullptr;
		jet.Spawned = spawned;
		jet.IsInPlayfield = true;
		loco.FlightLevel = 600;
		loco.HasMoveOrder = true;
		loco.MovingDestination = Centre(12, 5, 600);
		loco.CurrentSpeed = 1.0;
		int const savedRight = MapClass::Instance.MapCoordBounds.Right;
		MapClass::Instance.MapCoordBounds.Right = right;
		loco.Update_Flight();
		t.Type.FlyBy = false;
		MapClass::Instance.MapCoordBounds.Right = savedRight;
	};
	int const stepped = Centre(8, 5).X + 140;
	// Left of the middle (14 < 40 / 2): 0x80 farther east, still cell 9;
	// a random spot within 0x40 leptons stays in it: not moved.
	step(40, false, true);
	Check("off map: not moved", Is(jet.Location, stepped - 40, Centre(8, 5).Y, 600));
	// Right of the middle (14 >= 20 / 2): 0x80 back west, cell 8.
	step(20, false, true);
	Check("off map: half a cell back", Is(jet.Location, stepped - 0x80, Centre(8, 5).Y, 600));
	// FlyBy, or not leaving the map: the step taken.
	step(40, true, true);
	CheckIs("off map flyby: stepped", jet.Location.X, stepped);
	step(40, false, false);
	CheckIs("off map not leaving: stepped", jet.Location.X, stepped);
	jet.Spawned = false;
	jet.IsInPlayfield = false;
	AircraftTrackerClass::Instance.Clear();
}

void TestLanding(Things & t)
{
	FlyLocomotionClass & loco = t.Loco;
	Flyer & jet = t.Jet;
	// Not landing: true, nothing done.
	Ready(t);
	loco.TargetSpeed = 0.7;
	Check("landing: not landing, true", loco.Landing_Step() && loco.TargetSpeed == 0.7);
	// Above the landing altitude: no speed wanted, the landing begun
	// (under 300), not down yet.
	Ready(t, 200);
	loco.IsLanding = true;
	loco.TargetSpeed = 0.7;
	loco.MovingDestination = jet.Location;
	Check("landing high: false", !loco.Landing_Step());
	Check("landing high: no speed wanted, begun", loco.TargetSpeed == 0.0 && loco.WasLanding && loco.IsLanding);
	// Not under 300: not begun.
	Ready(t, 300);
	loco.IsLanding = true;
	loco.MovingDestination = jet.Location;
	loco.Landing_Step();
	Check("landing at 300: not begun", !loco.WasLanding);
	// Down: landed; the cells around counted; arrived (on the cell).
	Ready(t, 0);
	loco.IsLanding = true;
	loco.HasMoveOrder = true;
	loco.CurrentSpeed = 0.3;
	loco.MovingDestination = jet.Location;
	AircraftTrackerClass::Instance.Add(&jet);
	Check("landed: true", loco.Landing_Step());
	Check("landed: neither landing nor taking off", !loco.IsLanding && !loco.IsTakingOff);
	Check("landed: no speed", loco.CurrentSpeed == 0.0 && loco.TargetSpeed == 0.0 && jet.SpeedPercentage == 0.0);
	Check("landed: off the tracker", !Tracked(&jet));
	Check("landed: its cell kept", jet.LastMapCoords.X == 5 && jet.LastMapCoords.Y == 5);
	Check("landed: cells around counted", world->At(4, 4).BlockedNeighbours == 1 && world->At(6, 6).BlockedNeighbours == 1
		&& world->At(5, 4).BlockedNeighbours == 1 && world->At(4, 6).BlockedNeighbours == 1);
	CheckIs("landed: its own cell not counted", world->At(5, 5).BlockedNeighbours, 0);
	Check("landed: the move over", !loco.HasMoveOrder && jet.DestinationsSet == 1 && jet.LastDestinationSet == nullptr);
	// Landing again from (6, 6): the old ring uncounted, the new counted.
	jet.Location = Centre(6, 6);
	loco.IsLanding = true;
	loco.HasMoveOrder = true;
	loco.MovingDestination = Centre(9, 9);
	loco.Landing_Step();
	Check("landed again: moved ring", world->At(4, 4).BlockedNeighbours == 0 && world->At(7, 7).BlockedNeighbours == 1
		&& world->At(5, 5).BlockedNeighbours == 1 && world->At(6, 6).BlockedNeighbours == 0);
	// No dock and no contact: arrived although off the destination's
	// cell (the cell's building and the first contact are both none).
	Check("landed again: arrived", !loco.HasMoveOrder);
	// A dropship levels its pitch on the ground, by 0.02 a frame, and is
	// not down while pitched.
	Ready(t, 0);
	t.Type.IsDropship = true;
	loco.IsLanding = true;
	loco.MovingDestination = jet.Location;
	jet.PitchAngle = 0.5f;
	Check("dropship pitched: not down", !loco.Landing_Step() && loco.IsLanding);
	CheckIs("dropship pitched: 0.48 as a float", FloatBits(jet.PitchAngle), 0x3EF5C28F);
	jet.PitchAngle = 0.01f;
	Check("dropship level: down", loco.Landing_Step() && jet.PitchAngle == 0.0f);
	t.Type.IsDropship = false;
	AircraftTrackerClass::Instance.Clear();
}

// The dust of a landing dropship and a Carryall: DROPLAND and CARYLAND.
void TestLandingDust(Things & t)
{
	static AnimTypeClass drop;
	static AnimTypeClass carry;
	std::strcpy(drop.ID, "DROPLAND");
	std::strcpy(carry.ID, "CARYLAND");
	drop.End = carry.End = 10;
	drop.Rate = carry.Rate = 1;
	static AnimTypeClass * items[2] = {&drop, &carry};
	AnimTypeClass ** const oldItems = AnimTypeClass::ArrayItems;
	int const oldCount = AnimTypeClass::ArrayCount;
	AnimTypeClass::ArrayItems = items;
	AnimTypeClass::ArrayCount = 2;
	FlyLocomotionClass & loco = t.Loco;
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	Ready(t, 200);
	t.Type.IsDropship = true;
	loco.IsLanding = true;
	loco.MovingDestination = t.Jet.Location;
	loco.Landing_Step();
	Check("dust: DROPLAND", AnimClass::Array.Count == anims + 1 && AnimClass::Array.Items[anims]->Type == &drop);
	loco.Landing_Step();
	CheckIs("dust: once", AnimClass::Array.Count, anims + 1);
	Drop(anims, destroyed);
	Ready(t, 200);
	t.Type.IsDropship = false;
	t.Type.Carryall = true;
	loco.IsLanding = true;
	loco.MovingDestination = t.Jet.Location;
	loco.Landing_Step();
	Check("dust: CARYLAND", AnimClass::Array.Count == anims + 1 && AnimClass::Array.Items[anims]->Type == &carry);
	Drop(anims, destroyed);
	t.Type.Carryall = false;
	AnimTypeClass::ArrayItems = oldItems;
	AnimTypeClass::ArrayCount = oldCount;
	AircraftTrackerClass::Instance.Clear();
}

// The direction helper (0x4265B0) is real since wave 14a: due east of the
// aircraft is 0x3FFF.
void TestToward(Things & t)
{
	FlyLocomotionClass & loco = t.Loco;
	Flyer & jet = t.Jet;
	// Far: the body and the turret toward it, the type's level, the speed
	// left; the distance answered.
	Ready(t, 600);
	jet.PrimaryFacing.SetCurrent(Dir(0));
	loco.TargetSpeed = 0.9;
	CoordStruct const far = Centre(9, 5, 600);
	CheckIs("toward far: distance", loco.Fly_Toward(1, far), 1024);
	CheckIs("toward far: body", Desired(jet.PrimaryFacing), 0x3FFF);
	CheckIs("toward far: turret east", Desired(jet.SecondaryFacing), 0x3FFF);
	Check("toward far: level and speed", loco.FlightLevel == 600 && loco.TargetSpeed == 0.9);
	// Within 0x300: three quarters; within 0x200: half; not without the
	// approach byte.
	CheckIs("toward 512", loco.Fly_Toward(1, Centre(7, 5, 600)), 512);
	Check("toward 512: 0.75", loco.TargetSpeed == 0.75);
	loco.TargetSpeed = 0.9;
	loco.Fly_Toward(0x100, Centre(7, 5, 600));
	Check("toward 512, low byte 0: speed left", loco.TargetSpeed == 0.9);
	CheckIs("toward 256", loco.Fly_Toward(1, Centre(6, 5, 600)), 256);
	Check("toward 256: 0.5", loco.TargetSpeed == 0.5);
	// FlyBy: the speed left.
	t.Type.FlyBy = true;
	loco.TargetSpeed = 0.9;
	loco.Fly_Toward(1, Centre(6, 5, 600));
	Check("toward flyby: speed left", loco.TargetSpeed == 0.9);
	t.Type.FlyBy = false;
	// On it: none, landing (slow enough), the turret to the landing
	// direction (the rules' PoseDir 2: 0x4000).
	world->Rules.PoseDir = 2;
	loco.CurrentSpeed = 0.0;
	CheckIs("toward on it: 0", loco.Fly_Toward(1, Centre(5, 5, 600)), 0);
	Check("toward on it: none, landing", loco.TargetSpeed == 0.0 && loco.IsLanding);
	CheckIs("toward on it: landing direction", Desired(jet.SecondaryFacing), 0x4000);
	world->Rules.PoseDir = 0;
	// Too fast to land: not landing.
	Ready(t, 600);
	loco.CurrentSpeed = 0.05;
	loco.Fly_Toward(1, Centre(5, 5, 600));
	Check("toward on it fast: not landing", !loco.IsLanding);
	// Climbing near the destination: its height over the ground.
	Ready(t, 600);
	loco.IsElevating = true;
	loco.MovingDestination = Centre(6, 5, 450);
	loco.Fly_Toward(1, Centre(6, 5, 450));
	CheckIs("toward climbing: the destination's height", loco.FlightLevel, 450);
	// LIBRARY Delta4 (Phobos 0.4): climbing toward a bridge's deck: gamemd
	// takes the deck's height over the ground, from Delta 4 the height over
	// the deck (0 on it).
	Ready(t, 600);
	world->At(6, 5).Flags |= 0x100u; // after Ready, whose reset clears it
	loco.IsElevating = true;
	loco.MovingDestination = Centre(6, 5, Unsorted::BridgeHeight);
	Library::Clear();
	loco.Fly_Toward(1, Centre(6, 5, Unsorted::BridgeHeight));
	CheckIs("toward the deck: gamemd, the deck's height", loco.FlightLevel, Unsorted::BridgeHeight);
	Ready(t, 600);
	world->At(6, 5).Flags |= 0x100u;
	loco.IsElevating = true;
	loco.MovingDestination = Centre(6, 5, Unsorted::BridgeHeight);
	Library::Select(Library::Id::Delta4);
	loco.Fly_Toward(1, Centre(6, 5, Unsorted::BridgeHeight));
	CheckIs("toward the deck: Delta4, on it", loco.FlightLevel, 0);
	Ready(t, 600);
	world->At(6, 5).Flags |= 0x100u;
	loco.IsElevating = true;
	loco.MovingDestination = Centre(6, 5, 100);
	loco.Fly_Toward(1, Centre(6, 5, 100));
	CheckIs("toward under the deck: Delta4, its height", loco.FlightLevel, 100);
	Library::Clear();
	world->At(6, 5).Flags = 0;
	// A dropship slowing down: a third of its type's level.
	Ready(t, 600);
	t.Type.IsDropship = true;
	t.Type.SlowdownDistance = 2000;
	loco.Fly_Toward(1, Centre(9, 5, 600));
	CheckIs("toward dropship: a third", loco.FlightLevel, 200);
	t.Type.IsDropship = false;
	t.Type.SlowdownDistance = 500;
	// A selected aircraft of another player out of sight: deselected.
	Ready(t, 600);
	jet.IsSelected = true;
	loco.Fly_Toward(1, Centre(9, 5, 600));
	Check("toward: deselected when shrouded", !jet.IsSelected || !MapClass::Instance.IsLocationShrouded(jet.Location));
	jet.IsSelected = false;
}

// A strafer near its target turns only through 45 degrees or less
// (0x4D03D0); far, always.
void TestTowardStrafe(Things & t)
{
	// Turned or not shows in the body's desired facing (the target is due
	// east: 0x3FFF).
	static BulletTypeClass bullet;
	static WeaponTypeClass weapon;
	bullet.ROT = 0;
	bullet.Inviso = false;
	weapon.Projectile = &bullet;
	FlyLocomotionClass & loco = t.Loco;
	Flyer & jet = t.Jet;
	Ready(t, 600);
	t.Type.Weapon[0].WeaponType = &weapon;
	jet.PrimaryFacing.SetCurrent(Dir(0));
	loco.Fly_Toward(1, Centre(7, 5, 600)); // 512: near
	Check("strafe near, a quarter turn: not turned", Desired(jet.PrimaryFacing) == 0);
	jet.PrimaryFacing.SetCurrent(Dir(0x2000));
	loco.Fly_Toward(1, Centre(7, 5, 600));
	Check("strafe near, 45 degrees: turned", Desired(jet.PrimaryFacing) == 0x3FFF);
	jet.PrimaryFacing.SetCurrent(Dir(0x5FFF));
	loco.Fly_Toward(1, Centre(7, 5, 600));
	Check("strafe near, 45 degrees the other way: turned", Desired(jet.PrimaryFacing) == 0x3FFF);
	jet.PrimaryFacing.SetCurrent(Dir(0x6000));
	loco.Fly_Toward(1, Centre(7, 5, 600));
	Check("strafe near, past 45 degrees: not turned", Desired(jet.PrimaryFacing) == 0x6000);
	jet.PrimaryFacing.SetCurrent(Dir(0));
	loco.Fly_Toward(1, Centre(9, 5, 600)); // 1024: far
	Check("strafe far: turned", Desired(jet.PrimaryFacing) == 0x3FFF);
	// Attacking with ammo: no speed change (the approach byte cleared).
	jet.Target = &world->At(7, 5);
	jet.Ammo = 1;
	loco.TargetSpeed = 0.9;
	loco.Fly_Toward(1, Centre(6, 5, 600));
	Check("strafe attacking: speed left", loco.TargetSpeed == 0.9);
	jet.Target = nullptr;
	jet.Ammo = 0;
	t.Type.Weapon[0].WeaponType = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World w;
	world = &w;
	static Things things;
	TestFlightStill(things);
	TestFlightFall(things);
	TestFlightMove(things);
	TestFlightSpeed(things);
	TestFlightOffMap(things);
	TestLanding(things);
	TestLandingDust(things);
	TestToward(things);
	TestTowardStrafe(things);
	AircraftTrackerClass::Instance.Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
