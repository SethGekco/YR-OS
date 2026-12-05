// VERIFIES 0x6622C0
// VERIFIES 0x662240
// The missile locomotor's frame (RocketLocomotionClass::Process, wave 13b,
// middle range). Expected values by hand from the disassembly; the x87
// rounds toward zero (runtime/fpu.h). The pitches are picked so the
// arithmetic is exact (quarters and halves of pi/2), or, for the dive's
// small turn, worked with runtime/fpu.h from the pitch toward the
// destination (Pitch_To_Destination, the same arithmetic in line). The
// distances go through the game's table square root (runtime/math.h), so
// 5,000 comes out 4,999 and the lazy curve's distances are taken from it,
// not from std::sqrt. Level
// flight east moves exactly the speed along X (see w12n_rocket for
// Position_After). The missile flies over cell (8, 8) of the wave 10a
// world, legal for its 4 x 11 map (MapClass::CoordinatesLegal); cell
// (12, 8) is not. The trail animation types V3TAKOFF and V3TRAIL are lent
// to AnimTypeClass's array; the blasts (Explode, verified in w12n_rocket)
// have a warhead per kind.
#include "w12n_common.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"

#include "aircraft/aircraftclass.h"
#include "aircraft/aircrafttrackerclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "display/displayclass.h"
#include "locomotion/rocketlocomotionclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "types/warheadtypeclass.h"

#include "runtime/math.h"

#include <cstring>

using namespace W12n;

namespace {

World * world = nullptr;

constexpr double HalfPi = 0x1.921fb54442d18p+0; // 0x7E2820
constexpr int X0 = 8 * 256 + 128;
constexpr int Y0 = 8 * 256 + 128;

struct Things
{
	AircraftTypeClass V3;
	AircraftTypeClass Dread;
	AircraftTypeClass Other;
	FakeAircraft Missile;
	FakeAircraft Carrier;
	RocketLocomotionClass Loco;
	LentLocomotor Lent{Missile}; // its layer (asked when submitted): the stand-in's ground
};

bool Is(CoordStruct const & coord, int x, int y, int z)
{
	return coord.X == x && coord.Y == y && coord.Z == z;
}

// The trail animation types lent to AnimTypeClass's array.
struct Trails
{
	Trails() : OldItems(AnimTypeClass::ArrayItems), OldCount(AnimTypeClass::ArrayCount)
	{
		static char const * const names[2] = {"V3TAKOFF", "V3TRAIL"};
		for (int i = 0; i < 2; ++i) {
			std::strcpy(Type[i].ID, names[i]);
			Type[i].End = 10;
			Type[i].Rate = 1;
			Items[i] = &Type[i];
		}
		AnimTypeClass::ArrayItems = Items;
		AnimTypeClass::ArrayCount = 2;
	}
	~Trails()
	{
		AnimTypeClass::ArrayItems = OldItems;
		AnimTypeClass::ArrayCount = OldCount;
	}
	AnimTypeClass Type[2];
	AnimTypeClass * Items[2];
	AnimTypeClass ** OldItems;
	int OldCount;
};

// A warhead per kind, each with an explosion list of one type of its own.
struct Blasts
{
	Blasts()
	{
		for (int i = 0; i < 6; ++i) {
			Types[i].End = 10;
			Types[i].Rate = 1;
			Items[i] = &Types[i];
			Lent[i] = new LentArray<AnimTypeClass *>(Warheads[i].AnimList, &Items[i], 1);
		}
		RulesClass & rules = world->Rules;
		rules.V3Warhead = &Warheads[0];
		rules.V3EliteWarhead = &Warheads[1];
		rules.DMislWarhead = &Warheads[2];
		rules.DMislEliteWarhead = &Warheads[3];
		rules.CMislWarhead = &Warheads[4];
		rules.CMislEliteWarhead = &Warheads[5];
	}
	~Blasts()
	{
		RulesClass & rules = world->Rules;
		rules.V3Warhead = rules.V3EliteWarhead = rules.DMislWarhead = rules.DMislEliteWarhead = nullptr;
		rules.CMislWarhead = rules.CMislEliteWarhead = nullptr;
		for (int i = 0; i < 6; ++i) {
			delete Lent[i];
		}
	}
	AnimTypeClass Types[6];
	AnimTypeClass * Items[6];
	WarheadTypeClass Warheads[6];
	LentArray<AnimTypeClass *> * Lent[6];
};

Trails * trails = nullptr;
int anims = 0;
int destroyed = 0;

// The animations made since the start taken off the map and dropped.
void Drop()
{
	Game::IsActive = true;
	for (int i = anims; i < AnimClass::Array.Count; ++i) {
		AnimClass::Array.Items[i]->Limbo();
	}
	Game::IsActive = false;
	DropAnims(anims, destroyed);
}

AnimTypeClass const * MadeType(int index)
{
	return anims + index < AnimClass::Array.Count ? AnimClass::Array.Items[anims + index]->Type : nullptr;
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

void Untrack(Things & t)
{
	if (Tracked(&t.Missile)) {
		AircraftTrackerClass::Instance.Remove(&t.Missile);
	}
	t.Missile.LastFlightMapCoords = CellStruct{0, 0};
}

// Frame 100; the missile at (X0, Y0, 300), 300 up, heading east, level, a
// fresh locomotor linked to it; the structs reset.
void Ready(Things & t, AircraftTypeClass * type)
{
	Drop();
	Untrack(t);
	if (t.Missile.LastLayer != Layer::None) {
		DisplayClass::Instance.Remove(&t.Missile);
	}
	world->Reset();
	Unsorted::CurrentFrame = 100;
	RulesClass & rules = world->Rules;
	rules.V3Rocket = RocketStruct{};
	rules.V3Rocket.Type = &t.V3;
	rules.CMisl = RocketStruct{};
	rules.CMisl.Type = &t.Dread;
	rules.DMisl = RocketStruct{};
	for (AircraftTypeClass * kind : {&t.V3, &t.Dread, &t.Other}) {
		kind->Speed = 4;
		kind->AuxSound1 = -1;
	}
	t.Missile.Type = type;
	t.Missile.SpawnOwner = nullptr;
	t.Missile.PrimaryFacing = FacingClass(4);
	t.Missile.PrimaryFacing.SetCurrent(Dir(0x3FFF));
	Place(t.Missile, CoordStruct{X0, Y0, 300});
	t.Missile.Height = 300;
	t.Loco.~RocketLocomotionClass();
	new (&t.Loco) RocketLocomotionClass();
	t.Loco.Link_To_Object(&t.Missile);
}

// --- The pause, the tilt and the Dreadnought's rise -------------------------

void TestStart(Things & t)
{
	RocketLocomotionClass & loco = t.Loco;
	RulesClass & rules = world->Rules;
	{
		// A V3 rocket pausing 10 frames: no speed, the elite spawner noted,
		// flagged; no smoke. Half way: still pausing.
		Ready(t, &t.V3);
		rules.V3Rocket.PauseFrames = 10;
		rules.V3Rocket.TiltFrames = 20;
		loco.Move_To(CoordStruct{X0 + 3000, Y0, 300});
		t.Carrier.Veterancy.Veterancy = 2.0f;
		t.Missile.SpawnOwner = &t.Carrier;
		loco.CurrentSpeed = 5.0;
		loco.unknown_bool_4C = false;
		Unsorted::CurrentFrame = 105;
		Check("pause: moving", loco.Process());
		Check("pause: no speed, elite, flagged, no smoke", loco.MissionState == 1 && loco.CurrentSpeed == 0.0
			&& loco.SpawnerIsElite && loco.unknown_bool_4C && AnimClass::Array.Count == anims);
		// Over: the tilt for TiltFrames.
		Unsorted::CurrentFrame = 110;
		loco.Process();
		Check("pause over: the tilt", loco.MissionState == 2 && loco.MissionTimer.StartTime == 110
			&& loco.MissionTimer.TimeLeft == 20 && loco.MissionRate == 20);
		// A veteran spawner: not elite.
		t.Carrier.Veterancy.Veterancy = 1.0f;
		// The tilt from 0 to 1 (times pi/2): a quarter run, a quarter of
		// pi/2.
		rules.V3Rocket.PitchInitial = 0.0f;
		rules.V3Rocket.PitchFinal = 1.0f;
		Unsorted::CurrentFrame = 115;
		loco.CurrentSpeed = 5.0;
		loco.Process();
		Check("tilt: a quarter", loco.MissionState == 2 && loco.CurrentPitch == FPU::Chop_To_Float(0x1.921fb54442d18p-2)
			&& loco.CurrentSpeed == 0.0 && !loco.SpawnerIsElite);
		// Over: the final pitch, the climb; into the tracker, the takeoff
		// smoke where it is; under way, the trail too (its timer has run
		// out), every three frames.
		Unsorted::CurrentFrame = 130;
		Check("tilt over: not tracked before", !Tracked(&t.Missile));
		// (In a running game, so the animations are put on the map.)
		Game::IsActive = true;
		loco.Process();
		Game::IsActive = false;
		Check("tilt over: the climb at the final pitch", loco.MissionState == 3
			&& loco.CurrentPitch == FPU::Chop_To_Float(HalfPi));
		Check("tilt over: tracked", Tracked(&t.Missile) && t.Missile.LastFlightMapCoords.X == 8);
		Check("tilt over: the takeoff smoke, then the trail", AnimClass::Array.Count == anims + 2
			&& MadeType(0) == &trails->Type[0] && MadeType(1) == &trails->Type[1]
			&& Is(AnimClass::Array.Items[anims]->Location, X0, Y0, 300));
		Check("tilt over: the trail timer", loco.TrailerTimer.StartTime == 130 && loco.TrailerTimer.TimeLeft == 3);
		t.Missile.SpawnOwner = nullptr;
	}
	{
		// A Dreadnought missile pausing 4 frames: its takeoff smoke (the
		// trail timer had run out), 24 frames to the next; once handed to
		// the display again (lifted and put down, unflagged).
		Ready(t, &t.Dread);
		rules.CMisl.PauseFrames = 4;
		rules.CMisl.TiltFrames = 6;
		rules.CMisl.RaiseRate = 7;
		rules.CMisl.PitchFinal = 1.0f;
		loco.Move_To(CoordStruct{X0 + 3000, Y0, 300});
		int const marks = t.Missile.Marks;
		Unsorted::CurrentFrame = 101;
		loco.Process();
		Check("CMisl pause: smoke, 24 frames", AnimClass::Array.Count == anims + 1 && MadeType(0) == &trails->Type[0]
			&& loco.TrailerTimer.StartTime == 101 && loco.TrailerTimer.TimeLeft == 24);
		Check("CMisl pause: resubmitted once, unflagged", t.Missile.Marks == marks + 2 && t.Missile.LastMark == MarkType::Down
			&& !loco.unknown_bool_4C && t.Missile.LastLayer != Layer::None && loco.MissionState == 1);
		Unsorted::CurrentFrame = 102;
		loco.Process();
		Check("CMisl pause: nothing more", AnimClass::Array.Count == anims + 1 && t.Missile.Marks == marks + 2);
		// Over: the rise in place for TiltFrames.
		Unsorted::CurrentFrame = 104;
		loco.Process();
		Check("CMisl pause over: the rise", loco.MissionState == 6 && loco.MissionTimer.StartTime == 104
			&& loco.MissionTimer.TimeLeft == 6 && loco.MissionRate == 6);
		// Rising: RaiseRate up, no smoke yet.
		Unsorted::CurrentFrame = 105;
		loco.CurrentSpeed = 0.0;
		loco.Process();
		Check("rise: 7 up", Is(t.Missile.Location, X0, Y0, 307) && AnimClass::Array.Count == anims + 1 && loco.MissionState == 6);
		// Over the map's edge (cell (12, 8) is not legal): not raised.
		t.Missile.Location.X = 12 * 256 + 128;
		loco.Process();
		Check("rise off the map: not raised", t.Missile.Location.Z == 307);
		t.Missile.Location.X = X0;
		// Over: smoke (the timer ran out), the final pitch; not yet tracked:
		// into the tracker; the trail timer run out, the climb; under way,
		// the trail. Not raised.
		Unsorted::CurrentFrame = 125;
		loco.Process();
		Check("rise over: the climb at the final pitch, tracked", loco.MissionState == 3
			&& loco.CurrentPitch == FPU::Chop_To_Float(HalfPi) && Tracked(&t.Missile) && t.Missile.Location.Z == 307);
		Check("rise over: smoke and trail", AnimClass::Array.Count == anims + 3 && MadeType(1) == &trails->Type[0]
			&& MadeType(2) == &trails->Type[1] && loco.TrailerTimer.StartTime == 125 && loco.TrailerTimer.TimeLeft == 3);
	}
}

// --- The climb and the flight ------------------------------------------------

void TestClimb(Things & t)
{
	RocketLocomotionClass & loco = t.Loco;
	RulesClass & rules = world->Rules;
	Ready(t, &t.V3);
	AircraftTrackerClass::Instance.Add(&t.Missile);
	rules.V3Rocket.Acceleration = 2.5f;
	rules.V3Rocket.Altitude = 1000;
	loco.MovingDestination = CoordStruct{X0 + 3000, Y0 + 4000, 0};
	loco.MissionState = 3;
	loco.unknown_bool_4C = false;
	loco.TrailerTimer.Start(50);
	int const marks = t.Missile.Marks;
	// Unflagged: resubmitted, flagged; 2.5 faster; moved 2 east.
	Check("climb: moving", loco.Process());
	Check("climb: resubmitted, flagged", t.Missile.Marks == marks + 2 && loco.unknown_bool_4C);
	Check("climb: 2.5, moved 2", loco.CurrentSpeed == 2.5 && Is(t.Missile.Location, X0 + 2, Y0, 300) && loco.MissionState == 3);
	// Again: 5.0, held to the type's Speed 4; moved 4.
	loco.Process();
	Check("climb: held to Speed 4", loco.CurrentSpeed == 4.0 && Is(t.Missile.Location, X0 + 6, Y0, 300)
		&& t.Missile.Marks == marks + 2);
	// At its Altitude: the flight, the level distance noted (3,000 by
	// 4,000 from where it was: the game's table square root of 25,000,000
	// is 4,999.99..., truncated to 4,999; Math::sqrt).
	rules.V3Rocket.Acceleration = 0.0f;
	loco.CurrentSpeed = 0.0;
	t.Missile.Location.X = X0;
	t.Missile.Height = 1000;
	loco.Process();
	Check("climb: at the altitude, the flight", loco.MissionState == 4 && loco.unknown_58 == 4999
		&& loco.unknown_58 == FPU::Ftol(Math::sqrt(25000000.0)));
	Untrack(t);
}

void TestFlight(Things & t)
{
	RocketLocomotionClass & loco = t.Loco;
	RulesClass & rules = world->Rules;
	static Blasts * blasts = new Blasts;
	(void)blasts;
	{
		// Level flight: the pitch down by TurnRate to level; the destination
		// 400 east (more than the 300 it is up): flying on, turned east.
		Ready(t, &t.V3);
		AircraftTrackerClass::Instance.Add(&t.Missile);
		rules.V3Rocket.TurnRate = 0.25f;
		loco.MissionState = 4;
		loco.CurrentPitch = 0.5f;
		loco.TrailerTimer.Start(50);
		loco.MovingDestination = CoordStruct{X0 + 400, Y0, 0};
		Check("flight: moving", loco.Process());
		Check("flight: the pitch 0.25 lower, flying on", loco.CurrentPitch == 0.25f && loco.MissionState == 4);
		Check("flight: turned east", Desired(t.Missile.PrimaryFacing) == 16383);
		loco.Process();
		Check("flight: level", loco.CurrentPitch == 0.0f);
		loco.Process();
		Check("flight: level stays level", loco.CurrentPitch == 0.0f && loco.MissionState == 4);
		// Below level after the turn: level.
		loco.CurrentPitch = 0.1f;
		loco.Process();
		Check("flight: below 0 made level", loco.CurrentPitch == 0.0f);
		// 300 east (its height over the destination): the dive.
		loco.MovingDestination = CoordStruct{X0 + 300, Y0, 0};
		loco.Process();
		Check("flight: the dive at 300", loco.MissionState == 5);
		// North: turned north.
		loco.MissionState = 4;
		loco.MovingDestination = CoordStruct{X0, Y0 - 1000, 0};
		loco.Process();
		Check("flight: turned north", Desired(t.Missile.PrimaryFacing) == 0 && loco.MissionState == 4);
		// On the ground: exploded, false.
		int const uninits = t.Missile.UnInits;
		t.Missile.Height = 0;
		Game::IsActive = true;
		Check("flight on the ground: false", !loco.Process());
		Game::IsActive = false;
		Check("flight on the ground: exploded", t.Missile.UnInits == uninits + 1 && !Tracked(&t.Missile));
		Untrack(t);
	}
	{
		// LazyCurve, half the noted distance left (twice the 2,500 to go as
		// the table square root gives it), the destination at its own height
		// (the pitch toward it 0): half the final pitch (pi/4).
		int const left = FPU::Ftol(Math::sqrt(6250000.0));
		Ready(t, &t.V3);
		rules.V3Rocket.LazyCurve = true;
		rules.V3Rocket.PitchFinal = 1.0f;
		rules.V3Rocket.BodyLength = 100;
		loco.MissionState = 4;
		loco.unknown_58 = 2 * left;
		loco.CurrentPitch = 0.5f; // the nose above the destination
		loco.TrailerTimer.Start(50);
		loco.MovingDestination = CoordStruct{X0 + 2500, Y0, 300};
		Check("lazy: the pitch toward it is 0", loco.Pitch_To_Destination() == 0.0);
		loco.Process();
		Check("lazy: half the final pitch", loco.CurrentPitch == FPU::Chop_To_Float(0x1.921fb54442d18p-1)
			&& loco.MissionState == 4 && Desired(t.Missile.PrimaryFacing) == 16383);
		// No noted distance: as level flight.
		rules.V3Rocket.TurnRate = 0.25f;
		loco.unknown_58 = 0;
		loco.CurrentPitch = 0.5f;
		loco.Process();
		Check("lazy without a distance: TurnRate lower", loco.CurrentPitch == 0.25f);
		// The nose at the destination's height: hit, false, the pitch kept.
		loco.unknown_58 = 2 * left;
		loco.MovingDestination.Z = 400;
		int const uninits = t.Missile.UnInits;
		Game::IsActive = true;
		Check("lazy, hit: false", !loco.Process());
		Game::IsActive = false;
		Check("lazy, hit: exploded, the pitch kept", t.Missile.UnInits == uninits + 1 && loco.CurrentPitch == 0.25f);
		Untrack(t);
	}
	{
		// The dive toward a destination 300 east and 300 below (the pitch
		// toward it about -pi/4, -0.7735 by the game's atan table): from
		// level, TurnRate (0.1) down.
		Ready(t, &t.V3);
		rules.V3Rocket.TurnRate = 0.1f;
		loco.MissionState = 5;
		loco.TrailerTimer.Start(50);
		loco.MovingDestination = CoordStruct{X0 + 300, Y0, 0};
		double const toward = loco.Pitch_To_Destination();
		Check("dive: toward about -pi/4", toward < -0.77 && toward > -0.79);
		loco.Process();
		Check("dive: 0.1 down", loco.CurrentPitch == -0.1f && loco.MissionState == 5);
		// From steeper (-1.2): 0.1 up.
		loco.CurrentPitch = -1.2f;
		loco.Process();
		Check("dive: 0.1 up", loco.CurrentPitch == FPU::Chop_To_Float(FPU::Chop_Add(static_cast<double>(0.1f),
			static_cast<double>(-1.2f))));
		// Within the rate: onto the pitch toward it.
		loco.CurrentPitch = -0.7f;
		double const difference = FPU::Chop_Subtract(toward, static_cast<double>(-0.7f));
		loco.Process();
		Check("dive: within the rate, onto it", loco.CurrentPitch
			== FPU::Chop_To_Float(FPU::Chop_Add(static_cast<double>(-0.7f), difference)));
		// The nose at the destination's height: hit, false.
		loco.MovingDestination.Z = 300;
		int const uninits = t.Missile.UnInits;
		Game::IsActive = true;
		Check("dive, hit: false", !loco.Process());
		Game::IsActive = false;
		Check("dive, hit: exploded", t.Missile.UnInits == uninits + 1);
		Untrack(t);
	}
}

// --- The move ------------------------------------------------------------------

void TestMove(Things & t)
{
	RocketLocomotionClass & loco = t.Loco;
	Ready(t, &t.V3);
	AircraftTrackerClass::Instance.Add(&t.Missile);
	// No mission (state 0), no destination, speed 3: moved 3 east within
	// the cell; the answer is Is_Moving (false).
	loco.CurrentSpeed = 3.0;
	Check("move: not moving (no destination)", !loco.Process());
	Check("move: 3 east, no trail", Is(t.Missile.Location, X0 + 3, Y0, 300) && AnimClass::Array.Count == anims
		&& t.Missile.LastFlightMapCoords.X == 8);
	// Into the next cell: the tracker told.
	t.Missile.Location.X = 9 * 256 - 2;
	loco.Process();
	Check("move: into cell 9, tracked there", t.Missile.Location.X == 9 * 256 + 1 && t.Missile.LastFlightMapCoords.X == 9
		&& Tracked(&t.Missile));
	// A dead rocket's move: not told.
	t.Missile.IsAlive = false;
	t.Missile.Location.X = 10 * 256 - 2;
	loco.Process();
	Check("move, dead: not told", t.Missile.Location.X == 10 * 256 + 1 && t.Missile.LastFlightMapCoords.X == 9);
	t.Missile.IsAlive = true;
	// Into an illegal cell (12, 8): not moved.
	t.Missile.Location.X = 12 * 256 - 1;
	loco.Process();
	Check("move off the map: not moved", t.Missile.Location.X == 12 * 256 - 1);
	// A speed of 0.9: truncated to no move, still a move.
	t.Missile.Location.X = X0;
	loco.CurrentSpeed = 0.9;
	loco.Process();
	Check("move: 0.9 truncated", t.Missile.Location.X == X0);
	// No strength left: exploded after the move.
	loco.CurrentSpeed = 3.0;
	t.Missile.Health = 0;
	int const uninits = t.Missile.UnInits;
	Game::IsActive = true;
	loco.Process();
	Game::IsActive = false;
	Check("move, no strength: moved, exploded", t.Missile.Location.X == X0 + 3 && t.Missile.UnInits == uninits + 1);
	t.Missile.Health = 100;
	// No speed: not moved.
	loco.CurrentSpeed = 0.0;
	loco.Process();
	Check("no speed: not moved", t.Missile.Location.X == X0 + 3);
	Untrack(t);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	anims = AnimClass::Array.Count;
	destroyed = DestroyedObjects.Count;
	trails = new Trails;
	Things * const things = new Things;
	TestStart(*things);
	TestClimb(*things);
	TestFlight(*things);
	TestMove(*things);
	Drop();
	Untrack(*things);
	if (things->Missile.LastLayer != Layer::None) {
		DisplayClass::Instance.Remove(&things->Missile);
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
