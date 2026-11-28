// The InfantryClass paths wave 21a's test left out (wave 21b, lower
// range), on the same rig (copied from w21a_infantryupdate_test.cpp: the
// wave 10a world's fake soldier with recorders): UpdateSequence's sounds
// (VocClass::PlayAt, counted as audio events made) and the body a death
// leaves (AnimClass, counted in AnimClass::Array); UpdateFiring's ILLEGAL
// branch for a healer (negative CombatDamage through a scripted
// GetWeapon); UpdateMovement's zone test (a wall of rim cells across row
// 7); Update's scatter off a building (a FakeBuilding in the soldier's
// cell, with Game::IsActive set so the cell answers it). Expected values by
// hand from the disassembly of each function.
// VERIFIES 0x520AE0
// VERIFIES 0x5206B0
// VERIFIES 0x520F40
// VERIFIES 0x51BAB0
#include "w12n_common.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"

#include "anim/animclass.h"
#include "audio/audiocontroller.h"
#include "audio/audiolist.h"
#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "runtime/fixes.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"
#include "team/teamclass.h"
#include "tube/tubeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

World * world = nullptr;

struct Soldier : FakeInfantry
{
	bool IsArmed() const override { return Armed; }
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		++Scatters;
		LastScatter = coords;
		LastScatterMission = ignoreMission;
		LastScatterDestination = ignoreDestination;
	}
	int SelectWeapon(AbstractClass *) const override { return Weapon; }
	WeaponStruct * GetWeapon(int index) override { return &Slots[index & 1]; }
	int GetFireError(AbstractClass *, int, bool) override
	{
		++FireErrorsAsked;
		return FireErrorResult;
	}
	BulletClass * Fire(AbstractClass * target, int weaponIndex) override
	{
		++Shots;
		LastShotTarget = target;
		LastShotWeapon = weaponIndex;
		return nullptr;
	}
	void StopMoving() override { ++Stops; }
	void UpdatePosition(int how) override
	{
		++Arrivals;
		LastArrival = how;
	}
	int IsCellOccupied(CellClass *, FacingType, int, CellClass *, bool) const override { return Occupied; }
	void RadarTrackingUpdate(bool recompute) override
	{
		++Trackings;
		LastTracking = recompute;
	}
	bool Armed = false;
	int Scatters = 0;
	CoordStruct LastScatter{-1, -1, -1};
	bool LastScatterMission = false;
	bool LastScatterDestination = false;
	int Weapon = 0;
	int FireErrorResult = 0;
	int FireErrorsAsked = 0;
	int Shots = 0;
	AbstractClass * LastShotTarget = nullptr;
	int LastShotWeapon = -1;
	int Stops = 0;
	int Arrivals = 0;
	int LastArrival = -1;
	int Occupied = 0;
	int Trackings = 0;
	bool LastTracking = true;
	WeaponStruct Slots[2]{};
};

// The jumpjet locomotor's class id.
ClassID const JumpjetID{0x92612C46u, 0xF71F, 0x11D1, {0xAC, 0x9F, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};

struct Rig
{
	HouseClass House;
	HouseClass Enemy;
	HouseTypeClass Country;
	InfantryTypeClass Type;
	UnitTypeClass CarType;
	SequenceStruct Art;
	Soldier S;
	Soldier Other;
	Vehicle Car;
	Motor Loco;
	TeamClass Team;
	TubeClass * Tube = nullptr;
	int TubeIndex = -1;
};

constexpr int QuietFrame = 97;

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

// The soldier at (5, 5), a computer player's, guarding and standing, with
// its own (still) locomotor; the art's sequences without frames.
void Arm(Rig & r)
{
	Unsorted::CurrentFrame = QuietFrame;
	Game::IsActive = false;
	SessionClass::Instance.GameMode = 0;
	HouseClass::CurrentPlayer = nullptr;
	RulesClass & rules = *RulesClass::Instance;
	rules.ChronoSparkle1 = nullptr;
	rules.DeadBodies.Clear();
	r.House.ArrayIndex = 0;
	r.House.IsHumanPlayer = false;
	r.House.IsInPlayerControl = false;
	r.House.Type = &r.Country;
	r.House.Allies = 0;
	r.Enemy.ArrayIndex = 1;
	r.Enemy.Type = &r.Country;
	r.Enemy.Allies = 0;

	r.Art = SequenceStruct{};
	InfantryTypeClass & t = r.Type;
	t.Sequence = &r.Art;
	t.Fearless = false;
	t.Fraidycat = false;
	t.Thief = false;
	t.NotHuman = true;
	t.DeployedCrushable = false;
	t.JumpJet = false;
	t.Infiltrate = false;
	t.Ammo = 3;
	t.ArrayIndex = 7;
	t.Speed = 10;
	t.FireUp = 3;
	t.FireProne = 4;
	t.SecondaryFire = 5;
	t.SecondaryProne = 6;
	t.DeadBodies.Clear();

	Soldier & s = r.S;
	s.Type = &t;
	s.Owner = &r.House;
	s.Locomotor = &r.Loco;
	r.Loco.Link_To_Object(&s);
	r.Loco.Moving = false;
	r.Loco.Id = ClassID{};
	r.Loco.RefCount = 100; // a stack object: the class-id queries' AddRef and Release never free it
	Place(s, Centre(5, 5));
	s.Health = 100;
	s.Target = nullptr;
	s.Destination = nullptr;
	s.Team = nullptr;
	s.CurrentMission = Mission::Guard;
	s.QueuedMission = Mission::None;
	s.CurrentMissionStartTime = QuietFrame;
	s.Ready = false;
	s.TargetingTimer.Start(1000);
	s.UpdateTimer.Start(1000);
	s.SightTimer.Start(1000);
	s.TemporalTargetingMe = nullptr;
	s.BeingWarpedOut = false;
	s.WarpingOut = false;
	s.IsImmobilized = false;
	s.TubeIndex = -1;
	s.TubeFaceIndex = 0;
	s.IsInPlayfield = false;
	s.IsFallingDown = false;
	s.PanicDurationLeft = 0;
	s.Crawling = false;
	s.IsFiring = false;
	s.SequenceAnim = Sequence::Ready;
	s.Animation.Value = 0;
	s.Animation.Rate = 1;
	s.Animation.HasChanged = false;
	s.Airstrike = nullptr;
	s.Ammo = 1;
	s.SpeedPercentage = 0.0;
	s.Uncrushable = false;
	s.unknown_bool_6DA = false;
	s.unknown_bool_6DC = false;
	s.unknown_bool_68B = false;
	s.Armed = false;
	s.Scatters = 0;
	s.LastScatter = CoordStruct{-1, -1, -1};
	s.Weapon = 0;
	s.FireErrorResult = 0;
	s.FireErrorsAsked = 0;
	s.Shots = 0;
	s.Stops = 0;
	s.Arrivals = 0;
	s.Occupied = 0;
	s.Trackings = 0;
	s.AnimsPlayed = 0;
	s.LastAnimPlayed = Sequence::Nothing;
	s.LastAnimForced = false;
	s.DestinationsSet = 0;
	s.LastDestinationSet = &r.Car;
	s.TargetsSet = 0;
	s.LastTargetSet = &r.Car;
	s.EnterIdles = 0;
	s.UnInits = 0;
	s.Stuns = 0;
	s.Marks = 0;
	s.Uncloaks = 0;
	s.Height = 0;
	s.Slots[0] = WeaponStruct{};
	s.Slots[1] = WeaponStruct{};

	r.CarType.Speed = 6;
	r.Car.Type = &r.CarType;
	r.Car.Owner = &r.Enemy;
	r.Car.Locomotor = nullptr;
	Place(r.Car, Centre(5, 5));
	r.Car.HijackerInfantryType = -1;
	r.Car.OwningHousesSet = 0;
	r.Car.LastOwningHouseSet = nullptr;
	r.Car.Disappears = 0;
	r.Car.LastDisappearPermanent = true;

	r.Other.Type = &t;
	r.Other.Owner = &r.House;
	r.Other.Locomotor = nullptr;
	Place(r.Other, Centre(6, 5));
	r.Other.Scatters = 0;
	r.Team.IsLeavingMap = false;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world->At(x, y).FirstObject = nullptr;
		}
	}
}

// ---- UpdatePanic (0x5200B0) ---------------------------------------------


// ---- UpdateSequence's sounds (0x520AE0) ---------------------------------

// The audio system started as w9l_audio_test starts it; one local sound
// (range 10) the soldier at (5, 5) is heard at.
void StartAudio()
{
	AudioController::SystemStarted = 1;
	AudioEventTag::Enabled = 1;
	AudioEventTag::Ready = 1;
	AudioEventTag::List.InitHead();
	AudioEventTag::Pool = AudioPoolTag::Create(64, sizeof(AudioEventTag));
	AudioEventTag::Count = 0;
	AudioEventTag::Peak = 0;
	AudioEventTag::NextStamp = 1;
	AudioEventClassTag::List.InitHead();
	VocClass * const step = new VocClass("W21LSTEP"); // never deleted
	step->EventClass->Range = 10;
	step->EventClass->Type = AudioEventClassTag::TypeLocal;
	VocClass::VoicesEnabled = true;
}

void Sounded(Rig & r, int frame, bool changed)
{
	Arm(r);
	SubSequenceStruct & walk = r.Art.Sequences[static_cast<int>(Sequence::Walk)];
	walk.CountFrames = 6;
	walk.SoundCount = 1;
	walk.Sound1StartFrame = 2;
	walk.Sound1Index = 0;
	r.S.SequenceAnim = Sequence::Walk;
	r.S.Animation.Value = frame;
	r.S.Animation.HasChanged = changed;
}

void TestSounds(Rig & r)
{
	Soldier & s = r.S;
	StartAudio();
	Check("precondition: the step is sound 0", VocClass::Array.Count == 1);

	Sounded(r, 2, true);
	int events = AudioEventTag::Count;
	s.InfantryClass::UpdateSequence();
	Check("frame 2 just stepped onto, Sound1 on 2: heard", AudioEventTag::Count == events + 1 && s.AnimsPlayed == 0);

	Sounded(r, 2, false);
	events = AudioEventTag::Count;
	s.InfantryClass::UpdateSequence();
	Check("the frame not just changed: silent", AudioEventTag::Count == events);

	Sounded(r, 3, true);
	s.InfantryClass::UpdateSequence();
	Check("another frame: silent", AudioEventTag::Count == events);

	// Sound2 on the same frame: both heard.
	Sounded(r, 2, true);
	r.Art.Sequences[static_cast<int>(Sequence::Walk)].SoundCount = 2;
	r.Art.Sequences[static_cast<int>(Sequence::Walk)].Sound2StartFrame = 2;
	r.Art.Sequences[static_cast<int>(Sequence::Walk)].Sound2Index = 0;
	events = AudioEventTag::Count;
	s.InfantryClass::UpdateSequence();
	Check("two sounds on the frame: two heard", AudioEventTag::Count == events + 2);
	// Sound2 elsewhere, and a sound index out of range: one.
	Sounded(r, 2, true);
	r.Art.Sequences[static_cast<int>(Sequence::Walk)].SoundCount = 2;
	r.Art.Sequences[static_cast<int>(Sequence::Walk)].Sound2StartFrame = 2;
	r.Art.Sequences[static_cast<int>(Sequence::Walk)].Sound2Index = 5;
	events = AudioEventTag::Count;
	s.InfantryClass::UpdateSequence();
	Check("the second sound not in VocClass::Array: one heard", AudioEventTag::Count == events + 1);

	// The frame modulo the count: frame 8 of 6 is 2.
	Sounded(r, 8, true);
	r.Art.Sequences[static_cast<int>(Sequence::Walk)].CountFrames = 9;
	events = AudioEventTag::Count;
	s.InfantryClass::UpdateSequence();
	Check("frame 8 of 9: not 2, silent", AudioEventTag::Count == events);
	Sounded(r, 1, true);
	r.Art.Sequences[static_cast<int>(Sequence::Walk)].CountFrames = 1;
	r.Art.Sequences[static_cast<int>(Sequence::Walk)].Sound1StartFrame = 0;
	s.Animation.Value = 0;
	s.InfantryClass::UpdateSequence();
	// A one-frame walk at frame 0 has run through (0 >= 1 is false: still
	// playing); 0 modulo 1 is 0: heard.
	Check("a count below 2 counts as 1: frame 0 heard", AudioEventTag::Count == events + 1);

	// Voices off: PlayAt makes nothing.
	Sounded(r, 2, true);
	VocClass::VoicesEnabled = false;
	events = AudioEventTag::Count;
	s.InfantryClass::UpdateSequence();
	Check("voices off: silent", AudioEventTag::Count == events);
	VocClass::VoicesEnabled = true;
}

// ---- UpdateSequence's bodies (0x520AE0) ---------------------------------

void TestBodies(Rig & r)
{
	Soldier & s = r.S;
	AnimTypeClass * const body = new AnimTypeClass; // never deleted
	AnimTypeClass * const other = new AnimTypeClass; // never deleted
	int const first = AnimClass::Array.Count;

	Arm(r);
	r.Type.DeadBodies.AddItem(body);
	s.SequenceAnim = Sequence::Die2;
	r.Art.Sequences[static_cast<int>(Sequence::Die2)].CountFrames = 4;
	s.Animation.Value = 4;
	int anims = AnimClass::Array.Count;
	s.InfantryClass::UpdateSequence();
	Check("Die2 run through with a body of its type: one body, gone", AnimClass::Array.Count == anims + 1
		&& s.UnInits == 1);
	if (AnimClass::Array.Count == anims + 1) {
		AnimClass const * const made = AnimClass::Array.Items[anims];
		Check("the body is the type's", made->Type == body);
	}

	// No body of its own, human: one of the rules'.
	Arm(r);
	r.Type.NotHuman = false;
	RulesClass::Instance->DeadBodies.AddItem(other);
	s.SequenceAnim = Sequence::Die1;
	r.Art.Sequences[static_cast<int>(Sequence::Die1)].CountFrames = 2;
	s.Animation.Value = 3;
	anims = AnimClass::Array.Count;
	s.InfantryClass::UpdateSequence();
	Check("a human without bodies: the rules' body, gone", AnimClass::Array.Count == anims + 1 && s.UnInits == 1);
	if (AnimClass::Array.Count == anims + 1) {
		Check("the rules' body", AnimClass::Array.Items[anims]->Type == other);
	}

	// Not human and none of its own: no body, gone all the same.
	Arm(r);
	RulesClass::Instance->DeadBodies.AddItem(other);
	s.SequenceAnim = Sequence::Die5;
	r.Art.Sequences[static_cast<int>(Sequence::Die5)].CountFrames = 2;
	s.Animation.Value = 2;
	anims = AnimClass::Array.Count;
	s.InfantryClass::UpdateSequence();
	Check("not human, no bodies: none left, gone", AnimClass::Array.Count == anims && s.UnInits == 1);

	// Human with an empty rules list: the executable divides by the empty
	// count; FIX InfantryNoDeadBodies leaves no body, gone.
	if constexpr (Fixes::Enabled) {
		Arm(r);
		r.Type.NotHuman = false;
		s.SequenceAnim = Sequence::Die3;
		r.Art.Sequences[static_cast<int>(Sequence::Die3)].CountFrames = 2;
		s.Animation.Value = 2;
		anims = AnimClass::Array.Count;
		s.InfantryClass::UpdateSequence();
		Check("human, empty rules list: no body, gone (fix)", AnimClass::Array.Count == anims && s.UnInits == 1);
	}

	// Still dying: nothing.
	Arm(r);
	r.Type.DeadBodies.AddItem(body);
	s.SequenceAnim = Sequence::Die4;
	r.Art.Sequences[static_cast<int>(Sequence::Die4)].CountFrames = 5;
	s.Animation.Value = 4;
	anims = AnimClass::Array.Count;
	s.InfantryClass::UpdateSequence();
	Check("still dying: no body, still there", AnimClass::Array.Count == anims && s.UnInits == 0);
	r.Type.DeadBodies.Clear();
	RulesClass::Instance->DeadBodies.Clear();
	// The bodies made are deleted again (their destructor takes them out of
	// AnimClass::Array).
	while (AnimClass::Array.Count > first) {
		delete AnimClass::Array.Items[AnimClass::Array.Count - 1];
	}
}

// ---- UpdateFiring's ILLEGAL branch (0x5206B0) -----------------------------

void TestHealer(Rig & r)
{
	Soldier & s = r.S;
	WeaponTypeClass * const heal = new WeaponTypeClass; // never deleted
	heal->Damage = -50;
	heal->AmbientDamage = 0;
	WeaponTypeClass * const gun = new WeaponTypeClass; // never deleted
	gun->Damage = 30;
	gun->AmbientDamage = 0;
	RulesClass::Instance->unknown_double_16F8 = 0.75;
	r.Type.Strength = 100;

	auto aim = [&](AbstractClass * target, WeaponTypeClass * weapon) {
		Arm(r);
		s.Target = target;
		s.FireErrorResult = 5;
		s.Slots[0].WeaponType = weapon;
	};

	aim(&r.Other, heal);
	r.Other.Health = 50;
	s.InfantryClass::UpdateFiring();
	Check("a healer at a wounded soldier (0.5 < 0.75): the target kept", s.TargetsSet == 0 && !s.IsFiring
		&& s.AnimsPlayed == 0);
	aim(&r.Other, heal);
	r.Other.Health = 75;
	s.InfantryClass::UpdateFiring();
	Check("a healer at a soldier healed to 0.75: dropped", s.TargetsSet == 1 && s.LastTargetSet == nullptr);
	aim(&r.Other, heal);
	r.Other.Health = 100;
	s.InfantryClass::UpdateFiring();
	Check("a healer at a healthy soldier: dropped", s.TargetsSet == 1 && s.LastTargetSet == nullptr);
	aim(&r.Car, heal);
	s.InfantryClass::UpdateFiring();
	Check("a healer at a vehicle: dropped", s.TargetsSet == 1 && s.LastTargetSet == nullptr);
	aim(&world->At(7, 5), heal);
	s.InfantryClass::UpdateFiring();
	Check("a healer at a cell (not an object): dropped", s.TargetsSet == 1 && s.LastTargetSet == nullptr);
	aim(&r.Other, gun);
	r.Other.Health = 100;
	s.InfantryClass::UpdateFiring();
	Check("a gunner: ILLEGAL keeps the target", s.TargetsSet == 0);
	aim(&r.Other, nullptr);
	s.InfantryClass::UpdateFiring();
	Check("no weapon (damage 0): the target kept", s.TargetsSet == 0);
	// The secondary weapon decides when it is chosen.
	aim(&r.Car, gun);
	s.Slots[1].WeaponType = heal;
	s.Weapon = 1;
	s.InfantryClass::UpdateFiring();
	Check("the healing secondary chosen: dropped", s.TargetsSet == 1);
	r.Type.Strength = 0;
}

// ---- UpdateMovement's zone test (0x520F40) -------------------------------

void Rezone()
{
	MapClass & map = MapClass::Instance;
	map.Update_Pathfinding_1();
	for (int level = 0; level < 3; ++level) {
		map.RebuildSubzones(level);
	}
}

void TestZones(Rig & r)
{
	Soldier & s = r.S;
	for (int x = 0; x < World::Side; ++x) {
		world->Entry(x, 7).CellPassability = 7;
	}
	Rezone();
	CellStruct const here{5, 5};
	CellStruct const beyond{5, 9};
	Check("precondition: the wall parts the zones", !MapClass::Instance.AreCellsInSameZone(&here, &beyond, 0, false,
		false, false));

	// The car headed for is asked for its destination (its own position):
	// the stand-in locomotor (Arm takes the car's away).
	StandInLocomotor carLegs;
	auto headFor = [&](int y) {
		Arm(r);
		r.Type.MovementZone = 0;
		Place(r.Car, Centre(5, y));
		r.Car.Locomotor = &carLegs;
		s.Destination = &r.Car;
		s.IsInPlayfield = true;
	};
	headFor(9);
	s.InfantryClass::UpdateMovement();
	Check("a destination beyond the wall: forgotten", s.DestinationsSet == 1 && s.LastDestinationSet == nullptr);
	headFor(6);
	s.InfantryClass::UpdateMovement();
	Check("a destination this side: kept", s.DestinationsSet == 0);
	headFor(9);
	r.Type.Infiltrate = true;
	s.InfantryClass::UpdateMovement();
	Check("an infiltrator: kept", s.DestinationsSet == 0);
	headFor(9);
	s.CurrentMission = Mission::Enter;
	s.InfantryClass::UpdateMovement();
	Check("on Enter: kept", s.DestinationsSet == 0);
	headFor(9);
	s.IsInPlayfield = false;
	s.InfantryClass::UpdateMovement();
	Check("outside the playfield: kept", s.DestinationsSet == 0);
	headFor(9);
	r.Loco.Moving = true;
	s.InfantryClass::UpdateMovement();
	Check("moving: kept", s.DestinationsSet == 0);
	headFor(9);
	s.unknown_bool_6DC = true;
	s.Occupied = 7;
	s.InfantryClass::UpdateMovement();
	Check("its cell found blocked and answering 7: kept", s.DestinationsSet == 0);
	headFor(9);
	s.unknown_bool_6DC = true;
	s.Occupied = 1;
	s.InfantryClass::UpdateMovement();
	Check("its cell found blocked, answering 1: forgotten", s.DestinationsSet == 1);
	headFor(9);
	r.Type.MovementZone = -1;
	s.InfantryClass::UpdateMovement();
	Check("no movement zone (-1): kept", s.DestinationsSet == 0);
	r.Type.MovementZone = 0;
	r.Car.Locomotor = nullptr;
	world->Reset();
	Place(r.Car, Centre(5, 5));
}

// ---- Update's scatter off a building (0x51BAB0) ---------------------------

void TestBuildingScatter(Rig & r)
{
	Soldier & s = r.S;
	// FootClass::Update divides the frame by RadApplicationDelay unchecked
	// (0 is a divide fault in the executable): the game's rules give 16,
	// not due on the quiet frame (97).
	RulesClass::Instance->RadApplicationDelay = 16;
	BuildingTypeClass * const type = new BuildingTypeClass("W21LHUT"); // never deleted
	FakeBuilding hut;
	hut.Type = type;
	hut.Owner = &r.Enemy;

	auto stand = [&](Mission mission) {
		Arm(r);
		Game::IsActive = true;
		s.CurrentMission = mission;
		world->At(5, 5).FirstObject = &hut;
		hut.NextObject = nullptr;
	};
	stand(Mission::Guard);
	s.InfantryClass::Update();
	Check("guarding over a building: scattered from the zero position, mission and destination ignored",
		s.Scatters == 1 && Same(s.LastScatter, CoordStruct{0, 0, 0}) && s.LastScatterMission
			&& s.LastScatterDestination);
	stand(Mission::Area_Guard);
	s.InfantryClass::Update();
	Check("on Area_Guard: scattered", s.Scatters == 1);
	stand(Mission::Sleep);
	s.InfantryClass::Update();
	Check("sleeping: not scattered", s.Scatters == 0);
	stand(Mission::Guard);
	s.InLimbo = true;
	s.InfantryClass::Update();
	Check("in limbo: not scattered", s.Scatters == 0);
	s.InLimbo = false;
	stand(Mission::Guard);
	type->InvisibleInGame = true;
	s.InfantryClass::Update();
	Check("an invisible building: not scattered", s.Scatters == 0);
	type->InvisibleInGame = false;
	stand(Mission::Guard);
	Game::IsActive = false;
	s.InfantryClass::Update();
	Check("the game not active (the cell answers no building): not scattered", s.Scatters == 0);
	world->At(5, 5).FirstObject = nullptr;
	Game::IsActive = false;
}

} // namespace

int main()
{
	RulesToTheEnd();
	world = new World;
	Rig & rig = *new Rig; // never deleted
	TestSounds(rig);
	TestBodies(rig);
	TestHealer(rig);
	TestZones(rig);
	TestBuildingScatter(rig);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
