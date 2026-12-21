// InfantryClass::Update (0x51BAB0) and the helpers it calls (wave 21a,
// foundation pass), run by their qualified names on the wave 10a world's
// fake soldier. The soldier's Scatter (slot 93), IsArmed (slot 171),
// SelectWeapon (slot 185), GetFireError (slot 240), Fire (slot 243),
// StopMoving (slot 320), UpdatePosition (slot 99), IsCellOccupied (slot 107)
// and RadarTrackingUpdate (slot 296) are the test's recorders; PlayAnim,
// SetDestination, SetTarget, EnterIdleMode, Uncloak, Mark, Disappear,
// SetOwningHouse, Stun and UnInit are fakes.h's. The locomotor is
// w12n_common.h's Motor (moving and class id scripted). Expected values by
// hand from the disassembly of each function. Not covered: the sequence
// sounds (VocClass::PlayAt), a body left by a death (AnimClass), the
// healer's ILLEGAL branch of UpdateFiring, UpdateMovement's zone test and
// Update's building scatter.
// VERIFIES 0x5200B0
// VERIFIES 0x5202F0
// VERIFIES 0x5206B0
// VERIFIES 0x520AE0
// VERIFIES 0x520F40
// VERIFIES 0x51B350
// VERIFIES 0x51BAB0
#include "w12n_common.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"

#include "anim/animclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"
#include "team/teamclass.h"
#include "tube/tubeclass.h"
#include "types/weapontypeclass.h"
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
		if (BurstDelay > 0) {
			// As TechnoClass::Fire steps a burst: the delay within it, the
			// weapon's ROF after its last shot.
			WeaponTypeClass const * const weapon = GetWeapon(weaponIndex)->WeaponType;
			++CurrentBurstIndex;
			RearmTimer.Start(CurrentBurstIndex < weapon->Burst ? BurstDelay : weapon->ROF);
			CurrentBurstIndex = CurrentBurstIndex % weapon->Burst;
		}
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
	int BurstDelay = 0;
	AbstractClass * LastShotTarget = nullptr;
	int LastShotWeapon = -1;
	int Stops = 0;
	int Arrivals = 0;
	int LastArrival = -1;
	int Occupied = 0;
	int Trackings = 0;
	bool LastTracking = true;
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

void TestPanic(Rig & r)
{
	Soldier & s = r.S;
	Arm(r);
	s.PanicDurationLeft = 10;
	s.InfantryClass::UpdatePanic();
	Check("panic: one frame less; under 50 standing, no sequence", s.PanicDurationLeft == 9 && s.AnimsPlayed == 0
		&& s.Scatters == 0);

	Arm(r);
	s.PanicDurationLeft = 60;
	s.InfantryClass::UpdatePanic();
	Check("panic 60, a computer player's: Down (not forced)", s.PanicDurationLeft == 59 && s.AnimsPlayed == 1
		&& s.LastAnimPlayed == Sequence::Down && !s.LastAnimForced);

	Arm(r);
	r.Type.Fearless = true;
	s.PanicDurationLeft = 60;
	s.InfantryClass::UpdatePanic();
	Check("Fearless: the panic stays, Down all the same", s.PanicDurationLeft == 60
		&& s.LastAnimPlayed == Sequence::Down);

	Arm(r);
	r.House.IsHumanPlayer = true;
	s.PanicDurationLeft = 60;
	s.Destination = &r.Car;
	s.InfantryClass::UpdatePanic();
	Check("a human's soldier with a destination: not down", s.AnimsPlayed == 0);
	s.Destination = nullptr;
	r.Loco.Moving = true;
	s.InfantryClass::UpdatePanic();
	Check("a human's soldier whose locomotor moves: not down", s.AnimsPlayed == 0);
	r.Loco.Moving = false;
	s.InfantryClass::UpdatePanic();
	Check("a human's soldier standing still: down", s.AnimsPlayed == 1 && s.LastAnimPlayed == Sequence::Down);

	Arm(r);
	s.Crawling = true;
	s.PanicDurationLeft = 40;
	s.InfantryClass::UpdatePanic();
	Check("crawling under 50: Up", s.AnimsPlayed == 1 && s.LastAnimPlayed == Sequence::Up);
	s.SequenceAnim = Sequence::Deployed;
	s.InfantryClass::UpdatePanic();
	Check("crawling in a deploy sequence: nothing", s.AnimsPlayed == 1);
	s.SequenceAnim = Sequence::Ready;
	s.PanicDurationLeft = 60;
	s.InfantryClass::UpdatePanic();
	Check("crawling at 50 or more: nothing", s.AnimsPlayed == 1);

	Arm(r);
	s.PanicDurationLeft = 1;
	s.Ammo = 0;
	s.Armed = true;
	s.InfantryClass::UpdatePanic();
	Check("calm, armed, no ammunition: the type's Ammo", s.PanicDurationLeft == 0 && s.Ammo == 3);
	Arm(r);
	s.PanicDurationLeft = 1;
	s.Ammo = 0;
	s.InfantryClass::UpdatePanic();
	Check("calm, unarmed: no ammunition", s.Ammo == 0);

	Arm(r);
	r.Type.Fraidycat = true;
	s.PanicDurationLeft = 60;
	s.InfantryClass::UpdatePanic();
	Check("a Fraidycat: not down; scattered from the zero position (mission ignored, destination not)",
		s.AnimsPlayed == 0 && s.Scatters == 1 && Same(s.LastScatter, CoordStruct{0, 0, 0}) && s.LastScatterMission
			&& !s.LastScatterDestination);
	s.PanicDurationLeft = 51;
	s.InfantryClass::UpdatePanic();
	Check("a Fraidycat down to 50: no scatter", s.Scatters == 1);
	s.PanicDurationLeft = 60;
	s.IsFallingDown = true;
	s.InfantryClass::UpdatePanic();
	Check("a Fraidycat falling: no scatter", s.Scatters == 1);
	s.IsFallingDown = false;
	s.Destination = &r.Car;
	s.InfantryClass::UpdatePanic();
	Check("a Fraidycat with a destination: no scatter", s.Scatters == 1);
}

// ---- UpdateVehicleTheft (0x5202F0) --------------------------------------

void TestTheft(Rig & r)
{
	Soldier & s = r.S;
	// The vehicle is asked for its destination (a COM error without a
	// locomotor): it stands on a stand-in after each Arm. The soldier's own
	// locomotor is asked where it goes when it keeps after the vehicle (a
	// null one faults in the executable): a stand-in going nowhere (the
	// zero position).
	StandInLocomotor carLegs;
	StandInLocomotor soldierLegs;
	Arm(r);
	s.Locomotor = &soldierLegs;
	r.Car.Locomotor = &carLegs;
	s.Destination = &r.Car;
	Check("not a Thief: no", !s.InfantryClass::UpdateVehicleTheft() && s.DestinationsSet == 0);

	r.Type.Thief = true;
	bool const stolen = s.InfantryClass::UpdateVehicleTheft();
	Check("a Thief on a strange vehicle: true", stolen);
	Check("the vehicle: disappeared for the moment, the soldier's owner's (announced)",
		r.Car.Disappears == 1 && !r.Car.LastDisappearPermanent && r.Car.OwningHousesSet == 1
			&& r.Car.LastOwningHouseSet == &r.House && r.Car.LastOwningHouseAnnounce);
	Check("the vehicle's HijackerInfantryType is the soldier's type's index", r.Car.HijackerInfantryType == 7);
	Check("the soldier is gone (UnInit)", s.UnInits == 1);

	Arm(r);
	r.Type.Thief = true;
	s.Locomotor = &soldierLegs;
	r.Car.Locomotor = &carLegs;
	s.Destination = &r.Car;
	r.Car.Owner = &r.House;
	Check("an own vehicle: no, nothing set", !s.InfantryClass::UpdateVehicleTheft() && s.DestinationsSet == 0
		&& r.Car.OwningHousesSet == 0);

	Arm(r);
	r.Type.Thief = true;
	s.Locomotor = &soldierLegs;
	r.Car.Locomotor = &carLegs;
	s.Destination = &r.Other;
	Check("a soldier as the destination: no", !s.InfantryClass::UpdateVehicleTheft() && s.DestinationsSet == 0);

	Arm(r);
	r.Type.Thief = true;
	s.Locomotor = &soldierLegs;
	r.Car.Locomotor = &carLegs;
	s.Destination = &r.Car;
	r.Car.Location.X += 0x80;
	Check("0x80 away: not stolen; the destination set again (true)", !s.InfantryClass::UpdateVehicleTheft()
		&& r.Car.OwningHousesSet == 0 && s.DestinationsSet == 1 && s.LastDestinationSet == &r.Car);

	Arm(r);
	r.Type.Thief = true;
	s.Locomotor = &soldierLegs;
	r.Car.Locomotor = &carLegs;
	s.Destination = &r.Car;
	r.Car.Location.Z += InitialValues::g_a8f240;
	Check("a level above: not stolen; the destination set again", !s.InfantryClass::UpdateVehicleTheft()
		&& r.Car.OwningHousesSet == 0 && s.DestinationsSet == 1);
	r.Car.Location.Z -= 1;
	s.DestinationsSet = 0;
	Check("a lepton under a level above: stolen", s.InfantryClass::UpdateVehicleTheft() && s.DestinationsSet == 0);
	r.Car.Locomotor = nullptr;
	s.Locomotor = nullptr;
}

// ---- UpdateFiring (0x5206B0) --------------------------------------------

void TestFiring(Rig & r)
{
	Soldier & s = r.S;
	// After a shot the type's primary weapon is read unchecked (its speed
	// against the rules' Incoming; no primary is a fault in the
	// executable): one at Speed 0, not below Incoming (0), so nothing
	// scatters.
	WeaponTypeClass primary;
	r.Type.Weapon[0].WeaponType = &primary;
	Arm(r);
	s.IsFiring = true;
	s.InfantryClass::UpdateFiring();
	Check("no target: IsFiring cleared, nothing asked", !s.IsFiring && s.FireErrorsAsked == 0);

	Arm(r);
	r.Car.Location = Centre(7, 5);
	s.Target = &r.Car;
	s.InfantryClass::UpdateFiring();
	Check("OK standing: FireUp (not forced), firing", s.AnimsPlayed == 1 && s.LastAnimPlayed == Sequence::FireUp
		&& !s.LastAnimForced && s.IsFiring);
	Check("turned east at once (Direction_Between of due east: 0x3FFF)",
		s.PrimaryFacing.Current().Raw == 0x3FFF && s.Stops == 0);
	Check("frame 0 is not FireUp's 3: no shot", s.Shots == 0);

	Arm(r);
	s.Target = &r.Car;
	s.Destination = &r.Car;
	s.InfantryClass::UpdateFiring();
	Check("at its destination: stopped", s.Stops == 1);

	Arm(r);
	s.Target = &r.Car;
	s.Crawling = true;
	s.InfantryClass::UpdateFiring();
	Check("OK crawling: FireProne", s.LastAnimPlayed == Sequence::FireProne);

	Arm(r);
	s.Target = &r.Car;
	s.Weapon = 1;
	s.InfantryClass::UpdateFiring();
	Check("the secondary weapon without the art's sequence: FireUp", s.LastAnimPlayed == Sequence::FireUp);
	r.Art.Sequences[40].StartFrame = 12;
	s.IsFiring = false;
	s.InfantryClass::UpdateFiring();
	Check("with SecondaryFire's frames: SecondaryFire", s.LastAnimPlayed == Sequence::SecondaryFire);
	s.IsFiring = false;
	s.Crawling = true;
	s.InfantryClass::UpdateFiring();
	Check("crawling without SecondaryProne's frames: SecondaryFire (quirk)",
		s.LastAnimPlayed == Sequence::SecondaryFire);
	r.Art.Sequences[41].StartFrame = 20;
	s.IsFiring = false;
	s.InfantryClass::UpdateFiring();
	Check("crawling with them: SecondaryProne", s.LastAnimPlayed == Sequence::SecondaryProne);

	Arm(r);
	s.Target = &r.Car;
	s.SequenceAnim = Sequence::DeployedIdle;
	s.InfantryClass::UpdateFiring();
	Check("deployed: DeployedFire", s.LastAnimPlayed == Sequence::DeployedFire);

	Arm(r);
	s.Target = &r.Car;
	r.Type.JumpJet = true;
	s.InfantryClass::UpdateFiring();
	Check("JumpJet on another locomotor: FireUp", s.LastAnimPlayed == Sequence::FireUp);
	r.Loco.Id = JumpjetID;
	s.IsFiring = false;
	s.InfantryClass::UpdateFiring();
	Check("JumpJet on the jumpjet locomotor: FireFly", s.LastAnimPlayed == Sequence::FireFly);

	Arm(r);
	int strike = 0;
	s.Target = &r.Car;
	s.Airstrike = reinterpret_cast<AirstrikeClass *>(&strike);
	s.SequenceAnim = Sequence::SecondaryFire;
	s.Animation.Value = 4;
	s.InfantryClass::UpdateFiring();
	Check("calling in an air strike in a secondary sequence: started over, no new sequence",
		s.Animation.Value == 0 && s.AnimsPlayed == 0 && s.IsFiring);
	s.Airstrike = nullptr;

	Arm(r);
	s.Target = &r.Car;
	s.FireErrorResult = 9;
	s.InfantryClass::UpdateFiring();
	Check("CLOAKED: uncloaks, not firing", s.Uncloaks == 1 && !s.IsFiring && s.AnimsPlayed == 0);
	s.FireErrorResult = 4;
	s.InfantryClass::UpdateFiring();
	Check("another error: nothing", s.Uncloaks == 1 && !s.IsFiring && s.AnimsPlayed == 0);

	Arm(r);
	s.Target = &r.Car;
	s.IsFiring = true;
	s.Animation.Value = 3;
	s.InfantryClass::UpdateFiring();
	Check("on FireUp's frame: the shot at the target with the weapon chosen", s.Shots == 1
		&& s.LastShotTarget == &r.Car && s.LastShotWeapon == 0 && s.IsFiring && s.AnimsPlayed == 0);
	s.Weapon = 1;
	s.InfantryClass::UpdateFiring();
	Check("the secondary weapon on FireUp's frame (no SecondaryFire frames): shot", s.Shots == 2);
	r.Art.Sequences[40].StartFrame = 12;
	s.InfantryClass::UpdateFiring();
	Check("with SecondaryFire's frames it waits for frame 5", s.Shots == 2);
	s.Animation.Value = 5;
	s.InfantryClass::UpdateFiring();
	Check("on frame 5: shot", s.Shots == 3 && s.LastShotWeapon == 1);

	Arm(r);
	s.Target = &r.Car;
	s.IsFiring = true;
	s.Crawling = true;
	s.Animation.Value = 4;
	s.FireErrorResult = 4;
	s.InfantryClass::UpdateFiring();
	Check("crawling on FireProne's frame, the shot refused: Prone, firing over", s.Shots == 0 && !s.IsFiring
		&& s.LastAnimPlayed == Sequence::Prone && !s.LastAnimForced);
	Arm(r);
	s.Target = &r.Car;
	s.IsFiring = true;
	s.Animation.Value = 3;
	s.FireErrorResult = 4;
	s.InfantryClass::UpdateFiring();
	Check("standing, refused: Ready", s.LastAnimPlayed == Sequence::Ready);
	r.Type.Weapon[0].WeaponType = nullptr;
}

// LIBRARY Delta4 Burst.FireWithinSequence= (Phobos 0.4): the later shots
// of a burst within the same firing sequence, each the burst delay after.
void TestBurstWithin(Rig & r)
{
	Soldier & s = r.S;
	WeaponTypeClass & gun = *new WeaponTypeClass("W21ABURST"); // kept
	gun.Burst = 3;
	gun.ROF = 50;
	r.Type.Weapon[0].WeaponType = &gun;
	CCINIClass ini;
	ini.WriteString("W21ABURST", "Burst.FireWithinSequence", "yes");
	auto start = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Delta4::Read_Weapon_Firing(&gun, &ini);
		Arm(r);
		r.Art.Sequences[static_cast<int>(Sequence::FireUp)].CountFrames = 12;
		r.House.ROFMultiplier = 1.0;
		s.Target = &r.Car;
		s.IsFiring = true;
		s.SequenceAnim = Sequence::FireUp;
		s.CurrentBurstIndex = 0;
		s.RearmTimer = CDTimerClass{};
		s.BurstDelay = 4;
		s.Shots = 0;
	};
	auto at = [&](int frame) {
		s.Animation.Value = frame;
		s.InfantryClass::UpdateFiring();
		return s.Shots;
	};
	start(Library::Id::Delta3);
	Check("burst, delta3: the first on FireUp's frame", at(3) == 1 && s.CurrentBurstIndex == 1);
	Check("burst, delta3: nothing more within the sequence", at(7) == 1 && at(11) == 1);

	start(Library::Id::Delta4);
	Check("burst, delta4: the first on FireUp's frame", at(3) == 1);
	Check("burst, delta4: not on FireUp's frame again", at(4) == 1 && at(3) == 1);
	Check("burst, delta4: the second 4 frames on", at(7) == 2 && s.CurrentBurstIndex == 2);
	Check("burst, delta4: the third 4 frames on, the burst over", at(11) == 3 && s.CurrentBurstIndex == 0
		&& s.RearmTimer.TimeLeft == 50);
	Check("burst, delta4: the next burst on FireUp's frame", at(7) == 3 && at(3) == 4);

	gun.Burst = 4;
	start(Library::Id::Delta4);
	at(3);
	at(7);
	Check("burst of 4: the third on frame 11", at(11) == 3);
	Check("burst of 4: the fourth would be past the 12 frames: the burst ends, the weapon reloads",
		s.CurrentBurstIndex == 0 && s.RearmTimer.TimeLeft >= 50 && s.RearmTimer.TimeLeft <= 52
		&& s.ChargeTurretDelay == s.RearmTimer.TimeLeft);
	Check("burst of 4: then FireUp's frame again", at(3) == 4 && s.CurrentBurstIndex == 1);

	// Stopped mid-burst: the next sequence fires on the next shot's frame.
	start(Library::Id::Delta4);
	at(3);
	s.IsFiring = false;
	s.FireErrorResult = 4;
	s.InfantryClass::UpdateFiring();
	s.FireErrorResult = 0;
	s.IsFiring = true;
	Check("stopped mid-burst: the count stays, no shot on FireUp's frame", s.CurrentBurstIndex == 1 && at(3) == 1);
	Check("stopped mid-burst: the shot on its own frame", at(7) == 2);

	// LIBRARY Delta6 Burst.NoDelay= (Phobos 0.5): the whole burst on
	// FireUp's frame; stopped by a fire error after the first shot.
	gun.Burst = 3;
	ini.WriteString("W21ABURST", "Burst.NoDelay", "yes");
	start(Library::Id::Delta6);
	Library::Read_Weapon_Type(&gun, &ini);
	Check("burst, delta6 Burst.NoDelay: all three on FireUp's frame", at(3) == 3 && s.CurrentBurstIndex == 0);
	start(Library::Id::Delta5);
	Library::Read_Weapon_Type(&gun, &ini);
	Check("burst, delta5 Burst.NoDelay: one", at(3) == 1);
	s.BurstDelay = 0;
	gun.Burst = 1;
	r.Type.Weapon[0].WeaponType = nullptr;
	Library::Clear();
}

// ---- UpdateSequence (0x520AE0) ------------------------------------------

void Sequenced(Rig & r, Sequence sequence, int frames, int frame)
{
	Arm(r);
	r.S.SequenceAnim = sequence;
	r.Art.Sequences[static_cast<int>(sequence)].CountFrames = frames;
	r.S.Animation.Value = frame;
}

void TestSequence(Rig & r)
{
	Soldier & s = r.S;
	Sequenced(r, Sequence::Walk, 6, 2);
	s.InfantryClass::UpdateSequence();
	Check("a walk still playing: nothing", s.AnimsPlayed == 0);

	Sequenced(r, Sequence::Walk, 6, 6);
	s.InfantryClass::UpdateSequence();
	Check("a walk run through, still: Ready (forced)", s.AnimsPlayed == 1 && s.LastAnimPlayed == Sequence::Ready
		&& s.LastAnimForced);
	Sequenced(r, Sequence::Walk, 6, 6);
	s.Crawling = true;
	s.InfantryClass::UpdateSequence();
	Check("crawling: Prone", s.LastAnimPlayed == Sequence::Prone);
	Sequenced(r, Sequence::Walk, 6, 6);
	s.SequenceAnim = Sequence::Deployed;
	r.Art.Sequences[static_cast<int>(Sequence::Deployed)].CountFrames = 6;
	s.InfantryClass::UpdateSequence();
	Check("a deployed sequence run through: Deployed", s.LastAnimPlayed == Sequence::Deployed);

	Sequenced(r, Sequence::Walk, 6, 6);
	r.Art.Sequences[static_cast<int>(Sequence::Walk)].Facing = 2;
	s.InfantryClass::UpdateSequence();
	Check("the sequence's facing 2: 0x4000 at once", s.PrimaryFacing.Current().Raw == 0x4000);

	Sequenced(r, Sequence::Walk, 6, 6);
	r.Loco.Moving = true;
	s.SpeedPercentage = 0.5;
	s.InfantryClass::UpdateSequence();
	Check("moving above 0.1: Walk (forced)", s.LastAnimPlayed == Sequence::Walk && s.LastAnimForced);
	s.Crawling = true;
	s.InfantryClass::UpdateSequence();
	Check("moving and crawling: Crawl", s.LastAnimPlayed == Sequence::Crawl);
	s.Crawling = false;
	s.SpeedPercentage = 0.1;
	s.InfantryClass::UpdateSequence();
	Check("moving at 0.1: Ready", s.LastAnimPlayed == Sequence::Ready);

	int strike = 0;
	Sequenced(r, Sequence::SecondaryFire, 4, 4);
	s.Airstrike = reinterpret_cast<AirstrikeClass *>(&strike);
	s.Target = &r.Car;
	s.IsFiring = true;
	s.InfantryClass::UpdateSequence();
	Check("an air strike's secondary sequence run through: again, not firing",
		s.LastAnimPlayed == Sequence::SecondaryFire && s.LastAnimForced && !s.IsFiring);
	s.Airstrike = nullptr;

	Sequenced(r, Sequence::Deploy, 5, 5);
	s.InfantryClass::UpdateSequence();
	Check("Deploy run through: Deployed (forced), uncrushable", s.LastAnimPlayed == Sequence::Deployed
		&& s.LastAnimForced && s.Uncrushable);
	Sequenced(r, Sequence::Deploy, 5, 5);
	r.Type.DeployedCrushable = true;
	s.InfantryClass::UpdateSequence();
	Check("DeployedCrushable: left crushable", s.LastAnimPlayed == Sequence::Deployed && !s.Uncrushable);
	Sequenced(r, Sequence::Undeploy, 5, 5);
	s.Uncrushable = true;
	s.InfantryClass::UpdateSequence();
	Check("Undeploy run through: Ready, crushable", s.LastAnimPlayed == Sequence::Ready && !s.Uncrushable);

	Sequenced(r, Sequence::AirDeathStart, 3, 3);
	s.InfantryClass::UpdateSequence();
	Check("AirDeathStart: AirDeathFalling (forced)", s.LastAnimPlayed == Sequence::AirDeathFalling
		&& s.LastAnimForced);
	Sequenced(r, Sequence::WetDie1, 3, 3);
	s.InfantryClass::UpdateSequence();
	Check("WetDie1 run through: gone", s.UnInits == 1 && s.AnimsPlayed == 0);
	Sequenced(r, Sequence::AirDeathFinish, 3, 3);
	s.InfantryClass::UpdateSequence();
	Check("AirDeathFinish run through: gone", s.UnInits == 1);

	int const anims = AnimClass::Array.Count;
	Sequenced(r, Sequence::Die2, 3, 3);
	s.InfantryClass::UpdateSequence();
	Check("Die2 run through, NotHuman without bodies: gone, no body", s.UnInits == 1
		&& AnimClass::Array.Count == anims);
	if constexpr (Fixes::Enabled) {
		// The executable takes the draw modulo the rules' empty DeadBodies
		// list (an integer divide fault): fix only.
		Sequenced(r, Sequence::Die2, 3, 3);
		r.Type.NotHuman = false;
		s.InfantryClass::UpdateSequence();
		Check("human with no rules' bodies: gone, no body (fix)", s.UnInits == 1
			&& AnimClass::Array.Count == anims);
	}

	Sequenced(r, Sequence::Shovel, 3, 3);
	s.CurrentMission = Mission::Harvest;
	s.InfantryClass::UpdateSequence();
	Check("Shovel on Harvest: Shovel again", s.LastAnimPlayed == Sequence::Shovel);
	s.CurrentMission = Mission::Guard;
	s.InfantryClass::UpdateSequence();
	Check("Shovel otherwise: Ready", s.LastAnimPlayed == Sequence::Ready);

	Sequenced(r, Sequence::Paradrop, 10, 0);
	s.InfantryClass::UpdateSequence();
	Check("paradropping, not falling: Ready (forced)", s.AnimsPlayed == 1 && s.LastAnimPlayed == Sequence::Ready
		&& s.LastAnimForced);
	Sequenced(r, Sequence::Paradrop, 10, 0);
	s.IsFallingDown = true;
	s.InfantryClass::UpdateSequence();
	Check("paradropping, falling: nothing", s.AnimsPlayed == 0);

	Arm(r);
	s.SequenceAnim = Sequence::Nothing;
	s.InfantryClass::UpdateSequence();
	Check("no sequence: Ready", s.AnimsPlayed == 1 && s.LastAnimPlayed == Sequence::Ready);
}

// ---- UpdateMovement (0x520F40) ------------------------------------------

void TestMovement(Rig & r)
{
	Soldier & s = r.S;
	Arm(r);
	s.CurrentMission = Mission::Move;
	s.InfantryClass::UpdateMovement();
	Check("on Move, still, no destination: idle (not initial, following the path)", s.EnterIdles == 1
		&& !s.LastEnterIdleInitial && s.LastEnterIdleUnused);

	Arm(r);
	s.CurrentMission = Mission::Move;
	s.Destination = &r.Car;
	StandInLocomotor carLegs; // the vehicle asked for its destination
	r.Car.Locomotor = &carLegs;
	s.SpeedPercentage = 0.25;
	s.InfantryClass::UpdateMovement();
	Check("on Move, still, a destination: set again, full speed", s.DestinationsSet == 1
		&& s.LastDestinationSet == &r.Car && s.SpeedPercentage == 1.0 && s.EnterIdles == 0);
	r.Car.Locomotor = nullptr;

	struct Stop
	{
		Sequence From;
		Sequence To;
		char const * Name;
	};
	Stop const stops[] = {
		{Sequence::Walk, Sequence::Ready, "still: Walk to Ready"},
		{Sequence::Fly, Sequence::Ready, "still: Fly to Ready"},
		{Sequence::Hover, Sequence::Ready, "still: Hover to Ready"},
		{Sequence::Crawl, Sequence::Prone, "still: Crawl to Prone"},
		{Sequence::Swim, Sequence::Tread, "still: Swim to Tread"},
	};
	for (Stop const & stop : stops) {
		Arm(r);
		s.SequenceAnim = stop.From;
		s.InfantryClass::UpdateMovement();
		Check(stop.Name, s.AnimsPlayed == 1 && s.LastAnimPlayed == stop.To && !s.LastAnimForced);
	}
	Arm(r);
	s.SequenceAnim = Sequence::Guard;
	s.InfantryClass::UpdateMovement();
	Check("still in another sequence: nothing", s.AnimsPlayed == 0);

	Arm(r);
	r.Loco.Moving = true;
	s.InfantryClass::UpdateMovement();
	Check("moving: Walk", s.LastAnimPlayed == Sequence::Walk && !s.LastAnimForced);
	s.Crawling = true;
	s.InfantryClass::UpdateMovement();
	Check("moving crawling: Crawl", s.LastAnimPlayed == Sequence::Crawl);
	Arm(r);
	r.Loco.Moving = true;
	r.Type.JumpJet = true;
	r.Loco.Id = JumpjetID;
	s.SpeedPercentage = 0.9;
	s.InfantryClass::UpdateMovement();
	Check("a jumpjet soldier above 0.8: Fly", s.LastAnimPlayed == Sequence::Fly);
	s.SpeedPercentage = 0.8;
	s.InfantryClass::UpdateMovement();
	Check("at 0.8: Hover", s.LastAnimPlayed == Sequence::Hover);
	s.IsFiring = true;
	s.InfantryClass::UpdateMovement();
	Check("firing: nothing", s.AnimsPlayed == 2);
}

// ---- UpdateTube (0x51B350) ----------------------------------------------

void Tubed(Rig & r)
{
	Arm(r);
	TubeClass & tube = *r.Tube;
	tube.EnterCell = CellStruct{5, 5};
	tube.ExitCell = CellStruct{6, 5};
	tube.FaceCount = 2;
	for (int & face : tube.Faces) {
		face = -1;
	}
	tube.Faces[0] = 2;
	r.S.TubeIndex = static_cast<signed char>(r.TubeIndex);
	r.S.TubeFaceIndex = 0;
	r.S.CurrentTunnelCoords = Centre(6, 5);
	r.S.Destination = &r.Car;
}

void TestTube(Rig & r)
{
	Soldier & s = r.S;
	Tubed(r);
	s.InfantryClass::UpdateTube();
	Check("on the way: the type's 10 leptons due east (heading 0x3FFF, angle 0)",
		Same(s.Location, CoordStruct{5 * 256 + 128 + 10, 5 * 256 + 128, 0}) && s.TubeFaceIndex == 0
			&& s.TubeIndex == r.TubeIndex);

	Tubed(r);
	s.Location = Centre(6, 5);
	s.InfantryClass::UpdateTube();
	Check("at the point, the last step: out of the tunnel", s.TubeFaceIndex == 1 && s.TubeIndex == -1
		&& s.unknown_bool_68B);
	Check("in the exit cell, marked down, arrived (2), full speed", s.Location.X / 256 == 6
		&& s.Location.Y / 256 == 5 && s.Marks >= 1 && s.LastMark == MarkType::Down && s.Arrivals == 1
		&& s.LastArrival == 2 && s.SpeedPercentage == 1.0 && s.Scatters == 0);

	Tubed(r);
	s.Location = Centre(6, 5);
	s.Destination = &world->At(6, 5);
	s.InfantryClass::UpdateTube();
	Check("out at its destination cell: scattered (zero, both flags), speed left", s.Scatters == 1
		&& Same(s.LastScatter, CoordStruct{0, 0, 0}) && s.LastScatterMission && s.LastScatterDestination
		&& s.SpeedPercentage == 0.0);

	Tubed(r);
	s.Location = Centre(6, 5);
	s.Occupied = 1;
	s.SpeedPercentage = 0.5;
	world->At(6, 5).FirstObject = &r.Other;
	r.Other.NextObject = nullptr;
	StandInLocomotor otherLegs; // the one standing there asked whether it moves: still
	r.Other.Locomotor = &otherLegs;
	s.InfantryClass::UpdateTube();
	Check("the exit cell taken: a soldier standing there scatters, the soldier waits",
		r.Other.Scatters == 1 && Same(r.Other.LastScatter, CoordStruct{0, 0, 0}) && s.TubeIndex == r.TubeIndex
			&& s.SpeedPercentage == 0.0 && s.Arrivals == 0);
	r.Other.Locomotor = nullptr;
	world->At(6, 5).FirstObject = nullptr;
}

// ---- Update (0x51BAB0) --------------------------------------------------

void TestUpdate(Rig & r)
{
	Soldier & s = r.S;
	// FootClass::Update divides the frame by RadApplicationDelay unchecked
	// (0 is a divide fault in the executable): the game's rules give 16,
	// not due on the quiet frame (97).
	RulesClass::Instance->RadApplicationDelay = 16;
	Tubed(r);
	s.Location = Centre(6, 5);
	s.PanicDurationLeft = 10;
	s.InfantryClass::Update();
	Check("in a tunnel: the tube walked, the radar tracking (false), nothing else", s.TubeIndex == -1
		&& s.Trackings == 1 && !s.LastTracking && s.PanicDurationLeft == 10);

	Arm(r);
	s.BeingWarpedOut = true;
	s.Target = &r.Car;
	s.Destination = &r.Car;
	s.PanicDurationLeft = 10;
	s.InfantryClass::Update();
	Check("warped out: target and destination dropped, the frame ends", s.TargetsSet == 1
		&& s.LastTargetSet == nullptr && s.DestinationsSet == 1 && s.LastDestinationSet == nullptr
		&& s.PanicDurationLeft == 10);

	Arm(r);
	s.Health = 0;
	s.PanicDurationLeft = 10;
	s.InfantryClass::Update();
	Check("no health outside a death: 1; the frame goes on to the panic", s.Health == 1
		&& s.PanicDurationLeft == 9);

	Arm(r);
	s.Team = &r.Team;
	s.IsInPlayfield = true;
	s.InfantryClass::Update();
	Check("a team member in the playfield: IsLeavingMap set (quirk)", r.Team.IsLeavingMap);
	s.Team = nullptr;

	Arm(r);
	s.Location = Centre(1, 1);
	s.PanicDurationLeft = 10;
	s.InfantryClass::Update();
	Check("a guard with no team off the map's diamond: stunned and gone", s.Stuns == 1 && s.UnInits >= 1
		&& s.PanicDurationLeft == 10);

	Arm(r);
	r.Type.Thief = true;
	StandInLocomotor soldierLegs; // its own locomotor, going nowhere
	s.Locomotor = &soldierLegs;
	s.Destination = &r.Car;
	StandInLocomotor carLegs; // the vehicle asked for its destination
	r.Car.Locomotor = &carLegs;
	s.PanicDurationLeft = 10;
	s.InfantryClass::Update();
	Check("a vehicle stolen: the frame ends", r.Car.OwningHousesSet == 1 && s.PanicDurationLeft == 10);
	r.Car.Locomotor = nullptr;
	s.Locomotor = nullptr;

	Arm(r);
	s.IsFiring = true;
	s.Animation.Rate = 0;
	s.InfantryClass::Update();
	Check("firing with a stopped sequence: firing over", !s.IsFiring);

	Arm(r);
	s.unknown_bool_6DA = true;
	s.unknown_Timer_6C8.Start(0);
	s.InfantryClass::Update();
	Check("unknown_bool_6DA with its timer out: cleared", !s.unknown_bool_6DA);
	s.unknown_bool_6DA = true;
	s.unknown_Timer_6C8.Start(50);
	s.InfantryClass::Update();
	Check("with time left: kept", s.unknown_bool_6DA);
}

} // namespace

int main()
{
	RulesToTheEnd();
	world = new World;
	Rig & rig = *new Rig; // never deleted
	CellStruct const zero{0, 0};
	rig.Tube = new TubeClass(&zero, 0);
	rig.TubeIndex = TubeClass::Array.Count - 1;
	TestPanic(rig);
	TestTheft(rig);
	TestFiring(rig);
	TestBurstWithin(rig);
	TestSequence(rig);
	TestMovement(rig);
	TestTube(rig);
	TestUpdate(rig);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
