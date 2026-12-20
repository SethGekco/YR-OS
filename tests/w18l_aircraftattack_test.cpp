// AircraftClass::Mission_Attack step by step (wave 18, lower range), on the
// wave 10a ground with the wave 13a flight harness. Expected values by
// hand from the disassembly; the delay is predicted with a copy of the
// scenario's generator. The aircraft's fire error, weapon choice, shots,
// closeness, FLH, uncloaking, mission queue and destination are the
// test's (recorded); IFlyControl's Is_Strafe and Is_Fighter run their
// converted bodies (weapon 0's projectile ROT and the type's Fighter), and
// FindFireLocation answers the target itself for a strafing aircraft.
// Facings: the target stands straight south of the aircraft, which the
// game's atan2 answers with its float half pi, so the direction is
// 0x7FFF; a point straight north is 0 (the two differ from the double
// quarter turn by less than one unit). The scatter is seen on a unit in
// the target's cell, with the Rules' PlayerScatter set so it is always
// asked. The edge cell of step 10 is the converted
// MapClass::PickCellOnEdge's answer for the same arguments (separately
// verified).
// VERIFIES 0x417FE0
#include "w13f_common.h"
#include "w12a_typerules.h"

#include "airstrike/airstrikeclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

using namespace W13f;

namespace {

World * world = nullptr;

// The target and the onlooker: at their Location.
struct Victim : FakeUnit
{
	CoordStruct * GetCoords(CoordStruct * result) const override
	{
		*result = Location;
		return result;
	}
};

struct Onlooker : Victim
{
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		++Scatters;
		LastFrom = coords;
		LastIgnoreMission = ignoreMission;
		LastIgnoreDestination = ignoreDestination;
	}
	int Scatters = 0;
	CoordStruct LastFrom{};
	bool LastIgnoreMission = false;
	bool LastIgnoreDestination = true;
};

struct Attacker : Plane
{
	CoordStruct * GetCoords(CoordStruct * result) const override
	{
		*result = Location;
		return result;
	}
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		Destinations.push_back(destination);
		Unknowns.push_back(unknown);
		Destination = Refuse ? nullptr : destination;
	}
	int SelectWeapon(AbstractClass * target) const override
	{
		++Selects;
		LastSelectTarget = target;
		return 0;
	}
	int GetFireError(AbstractClass * target, int weaponIndex, bool checkRange) override
	{
		++Errors;
		LastErrorTarget = target;
		LastErrorWeapon = weaponIndex;
		LastCheckRange = checkRange;
		return Error;
	}
	BulletClass * Fire(AbstractClass * target, int weaponIndex) override
	{
		Shots.push_back(target);
		LastShotWeapon = weaponIndex;
		return nullptr;
	}
	WeaponStruct * GetWeapon(int index) override
	{
		WeaponsAsked.push_back(index);
		return &Weapon;
	}
	bool IsCloseEnoughToAttack(AbstractClass * target) const override
	{
		LastCloseTarget = target;
		return Close;
	}
	void Uncloak(bool silent) override
	{
		++Uncloaks;
		LastSilent = silent;
	}
	void QueueMission(Mission mission, bool start) override
	{
		Queued.push_back(mission);
		LastQueueStart = start;
	}
	CoordStruct * GetFLH(CoordStruct * result, int weaponIndex, CoordStruct base) const override
	{
		FlhWeapon = weaponIndex;
		FlhBase = base;
		*result = Flh;
		return result;
	}

	WeaponStruct Weapon{};
	bool Refuse = false;
	int Error = 0;
	bool Close = false;
	CoordStruct Flh{};
	std::vector<AbstractClass *> Destinations;
	std::vector<bool> Unknowns;
	mutable int Selects = 0;
	mutable AbstractClass * LastSelectTarget = nullptr;
	int Errors = 0;
	AbstractClass * LastErrorTarget = nullptr;
	int LastErrorWeapon = -1;
	bool LastCheckRange = false;
	std::vector<AbstractClass *> Shots;
	int LastShotWeapon = -1;
	std::vector<int> WeaponsAsked;
	mutable AbstractClass * LastCloseTarget = nullptr;
	int Uncloaks = 0;
	bool LastSilent = true;
	std::vector<Mission> Queued;
	bool LastQueueStart = true;
	mutable int FlhWeapon = -1;
	mutable CoordStruct FlhBase{1, 1, 1};
};

// A locomotor whose "moving now" (slot 32) the test sets.
struct Mover : Motor
{
	bool OPENYR_SYSTEM_CALL Is_Moving_Now() override { return MovingNow; }
	bool MovingNow = true;
};

struct Things
{
	HouseTypeClass Country;
	HouseClass House;
	AircraftTypeClass Type;
	WeaponTypeClass Gun;
	BulletTypeClass Shell;
	Attacker Jet;
	Mover Loco;
	Victim Target;
	Onlooker Bystander;
	Victim Spot;
	HouseClass * OldPlayer = nullptr;
	int OldMode = 0;
	bool OldScatter = false;
	bool OldShuffle = false;
	double OldRate = 0.0;
	Things()
	{
		House.Type = &Country;
		House.ArrayIndex = 0;
		House.Edge = 0;
		Type.Speed = 20;
		Gun.Burst = 3;
		Gun.ROF = 40;
		Gun.Range = 1280;
		Gun.Projectile = &Shell;
		Shell.ROT = 0; // strafing
		Jet.Weapon.WeaponType = &Gun;
		Jet.Type = &Type;
		Jet.Owner = &House;
		Jet.CurrentMission = Mission::Attack;
		Jet.Locomotor = &Loco;
		Jet.Ammo = 5;
		Place(Jet, Centre(5, 5, 600));
		Place(Target, Centre(5, 8)); // 768 leptons straight south
		Target.Owner = &House;
		Place(Bystander, Centre(5, 8));
		Bystander.Owner = &House;
		world->At(5, 8).FirstObject = &Bystander;
		Bystander.NextObject = nullptr;
		Jet.Target = &Target;
		Jet.PrimaryFacing.DesiredFacing.Raw = 0x1234;
		Jet.SecondaryFacing.DesiredFacing.Raw = 0x1234;
		OldPlayer = HouseClass::CurrentPlayer;
		HouseClass::CurrentPlayer = &House;
		OldMode = SessionClass::Instance.GameMode;
		SessionClass::Instance.GameMode = 0;
		OldScatter = RulesClass::Instance->PlayerScatter;
		RulesClass::Instance->PlayerScatter = true;
		OldShuffle = RulesClass::Instance->CurleyShuffle;
		RulesClass::Instance->CurleyShuffle = false;
		MissionControlClass & control = MissionControlClass::Array[static_cast<int>(Mission::Attack)];
		OldRate = control.Rate;
		control.Rate = 0.5; // 450 frames
	}
	~Things()
	{
		world->At(5, 8).FirstObject = nullptr;
		Jet.Locomotor = nullptr;
		Jet.Destination = nullptr;
		Jet.Target = nullptr;
		Jet.Airstrike = nullptr;
		Jet.Type = nullptr;
		Jet.Owner = nullptr;
		Jet.Weapon.WeaponType = nullptr;
		Gun.Projectile = nullptr;
		HouseClass::CurrentPlayer = OldPlayer;
		SessionClass::Instance.GameMode = OldMode;
		RulesClass::Instance->PlayerScatter = OldScatter;
		RulesClass::Instance->CurleyShuffle = OldShuffle;
		MissionControlClass::Array[static_cast<int>(Mission::Attack)].Rate = OldRate;
	}
	// The facings back at the marker value.
	void Unface()
	{
		Jet.PrimaryFacing.DesiredFacing.Raw = 0x1234;
		Jet.SecondaryFacing.DesiredFacing.Raw = 0x1234;
	}
};

int NextDraw()
{
	Randomizer copy = ScenarioClass::Instance->Random;
	return copy.RandomRanged(0, 2);
}

int Run(Attacker & jet)
{
	return jet.AircraftClass::Mission_Attack();
}

void TestStartAndHead()
{
	Things t;
	Attacker & jet = t.Jet;

	// 0: unlocked; 1 with a target, 10 without.
	jet.MissionStatus = 0;
	jet.IsLocked = true;
	CheckIs("0: 1", Run(jet), 1);
	Check("0: unlocked, 1", !jet.IsLocked && jet.MissionStatus == 1);
	jet.Target = nullptr;
	jet.MissionStatus = 0;
	CheckIs("0, no target: 1", Run(jet), 1);
	Check("0, no target: 10", jet.MissionStatus == 10);
	jet.Target = &t.Target;

	// 1: the owed shot taken, then heads for the fire location (the target
	// itself when strafing), 3; the delay.
	jet.MissionStatus = 1;
	jet.ShouldLoseAmmo = true;
	jet.IsLocked = true;
	int draw = NextDraw();
	CheckIs("1: the delay", Run(jet), 450 + draw);
	Check("1: a shot taken", jet.Ammo == 4 && !jet.ShouldLoseAmmo && !jet.IsLocked);
	Check("1: heads for the target with true, 3", jet.Destinations == std::vector<AbstractClass *>{&t.Target}
		&& jet.Unknowns.back() && jet.Destination == &t.Target && jet.MissionStatus == 3);
	// No destination taken: 10.
	jet.Refuse = true;
	jet.MissionStatus = 1;
	draw = NextDraw();
	CheckIs("1, refused: the delay", Run(jet), 450 + draw);
	Check("1, refused: 10", jet.Destinations.size() == 2 && jet.MissionStatus == 10);
	jet.Refuse = false;
	// The last shot owed: out of ammunition, 10, not sent.
	jet.Ammo = 1;
	jet.ShouldLoseAmmo = true;
	jet.MissionStatus = 1;
	draw = NextDraw();
	CheckIs("1, last shot: the delay", Run(jet), 450 + draw);
	Check("1, last shot: 0 left, 10, not sent", jet.Ammo == 0 && jet.MissionStatus == 10 && jet.Destinations.size() == 2);
	// Quirk kept: with none left the owed shot goes below 0, which is not
	// "none", so the attack goes on.
	jet.ShouldLoseAmmo = true;
	jet.MissionStatus = 1;
	Run(jet);
	Check("1, below 0: -1 and on to 3", jet.Ammo == -1 && jet.MissionStatus == 3 && jet.Destinations.size() == 3);
	jet.Ammo = 5;
	// No target: 10.
	jet.Target = nullptr;
	jet.MissionStatus = 1;
	Run(jet);
	Check("1, no target: 10", jet.MissionStatus == 10 && jet.Destinations.size() == 3);
	jet.Target = &t.Target;

	// Unknown steps and 2: the delay alone.
	for (int status : {2, 11, -1}) {
		jet.MissionStatus = status;
		draw = NextDraw();
		CheckIs("2 and unknown: the delay", Run(jet), 450 + draw);
		Check("2 and unknown: unchanged", jet.MissionStatus == status && jet.Destinations.size() == 3);
	}
}

void TestApproach()
{
	Things t;
	Attacker & jet = t.Jet;

	// 3 without a target or ammunition: 10, answering 1.
	jet.Target = nullptr;
	jet.MissionStatus = 3;
	jet.IsLocked = true;
	CheckIs("3, no target: 1", Run(jet), 1);
	Check("3, no target: 10, unlocked", jet.MissionStatus == 10 && !jet.IsLocked);
	jet.Target = &t.Target;
	jet.Ammo = 1;
	jet.ShouldLoseAmmo = true;
	jet.MissionStatus = 3;
	CheckIs("3, last shot: 1", Run(jet), 1);
	Check("3, last shot: 0, 10", jet.Ammo == 0 && !jet.ShouldLoseAmmo && jet.MissionStatus == 10);
	jet.Ammo = 5;

	// Strafing within Range (768 < 1280): 4.
	jet.MissionStatus = 3;
	CheckIs("3, strafing in range: 1", Run(jet), 1);
	Check("3, strafing in range: 4, not sent", jet.MissionStatus == 4 && jet.Destinations.empty());
	// Out of Range (768 >= 512): heads for the target; it is 0x200 or more
	// away, so the second facing turns from the FLH toward it: the FLH
	// straight south of the target, so north: 0.
	t.Gun.Range = 512;
	jet.Flh = CoordStruct{t.Target.Location.X, t.Target.Location.Y + 824, 0};
	jet.MissionStatus = 3;
	CheckIs("3, strafing out of range: 1", Run(jet), 1);
	Check("3, strafing out of range: heads for the target", jet.Destinations == std::vector<AbstractClass *>{&t.Target}
		&& jet.Unknowns.back() && jet.MissionStatus == 3);
	Check("3, far: the FLH of weapon 0 with no offset", jet.FlhWeapon == 0 && jet.FlhBase.X == 0 && jet.FlhBase.Y == 0
		&& jet.FlhBase.Z == 0);
	Check("3, far: the second facing from the FLH (0), the first kept",
		jet.SecondaryFacing.DesiredFacing.Raw == 0 && jet.PrimaryFacing.DesiredFacing.Raw == 0x1234);
	t.Gun.Range = 1280;
	t.Unface();

	// Not strafing: a fighter is 4 at once.
	t.Shell.ROT = 5;
	t.Type.Fighter = true;
	jet.Destination = nullptr;
	jet.MissionStatus = 3;
	CheckIs("3, fighter: 1", Run(jet), 1);
	Check("3, fighter: 4", jet.MissionStatus == 4 && jet.Destinations.size() == 1);
	t.Type.Fighter = false;
	// Not moving now: 4. FIX AircraftAttackNoLocomotor: no locomotor counts
	// as not moving (the executable raises E_POINTER).
	t.Loco.MovingNow = false;
	jet.MissionStatus = 3;
	Run(jet);
	Check("3, not moving: 4", jet.MissionStatus == 4);
	t.Loco.MovingNow = true;
	if constexpr (Fixes::Enabled) {
		jet.Locomotor = nullptr;
		jet.MissionStatus = 3;
		Run(jet);
		Check("3, no locomotor: 4", jet.MissionStatus == 4);
		jet.Locomotor = &t.Loco;
	}
	// Moving without a destination: 1.
	jet.MissionStatus = 3;
	CheckIs("3, no destination: 1", Run(jet), 1);
	Check("3, no destination: 1", jet.MissionStatus == 1);
	// A destination 100 away: the second facing to the target (south),
	// still 3.
	Place(t.Spot, CoordStruct{jet.Location.X + 100, jet.Location.Y, 0});
	jet.Destination = &t.Spot;
	jet.MissionStatus = 3;
	CheckIs("3, near: 1", Run(jet), 1);
	Check("3, near: faces the target, 3", jet.SecondaryFacing.DesiredFacing.Raw == 0x7FFF
		&& jet.PrimaryFacing.DesiredFacing.Raw == 0x1234 && jet.MissionStatus == 3 && jet.Destination == &t.Spot);
	// 10 away: 4 and no destination.
	t.Unface();
	t.Spot.Location.X = jet.Location.X + 10;
	jet.MissionStatus = 3;
	CheckIs("3, there: 1", Run(jet), 1);
	Check("3, there: faces the target, 4, destination dropped with true",
		jet.SecondaryFacing.DesiredFacing.Raw == 0x7FFF && jet.MissionStatus == 4 && jet.Destination == nullptr
		&& jet.Destinations.back() == nullptr && jet.Unknowns.back());
}

void TestFire()
{
	Things t;
	Attacker & jet = t.Jet;

	// 4 without a target or ammunition: 10.
	jet.MissionStatus = 4;
	jet.Ammo = 0;
	CheckIs("4, no ammo: 1", Run(jet), 1);
	Check("4, no ammo: 10, nothing asked", jet.MissionStatus == 10 && jet.Errors == 0);
	jet.Ammo = 5;

	// OK, strafing: a shot owed, the burst at the target, the scatter,
	// locked, 6, the ROF; the facings are left alone.
	jet.MissionStatus = 4;
	jet.Error = 0;
	CheckIs("4, OK strafing: the ROF", Run(jet), 40);
	Check("4: the fire error of the selected weapon, range checked", jet.Errors == 1 && jet.LastErrorTarget == &t.Target
		&& jet.LastErrorWeapon == 0 && jet.LastCheckRange && jet.LastSelectTarget == &t.Target);
	Check("4, OK strafing: three shots at the target", jet.Shots.size() == 3 && jet.Shots[0] == &t.Target
		&& jet.LastShotWeapon == 0);
	Check("4, OK strafing: owed, locked, 6", jet.ShouldLoseAmmo && jet.IsLocked && jet.MissionStatus == 6
		&& jet.Ammo == 5);
	Check("4, OK: the target's cell scattered from the aircraft", t.Bystander.Scatters == 1
		&& t.Bystander.LastFrom.X == jet.Location.X && t.Bystander.LastFrom.Y == jet.Location.Y
		&& t.Bystander.LastFrom.Z == jet.Location.Z && t.Bystander.LastIgnoreMission
		&& !t.Bystander.LastIgnoreDestination);
	Check("4, strafing: the facings untouched", jet.PrimaryFacing.DesiredFacing.Raw == 0x1234
		&& jet.SecondaryFacing.DesiredFacing.Raw == 0x1234);

	// Not strafing: both facings to the target; OK and a fighter: locked,
	// 1, the ROF.
	t.Shell.ROT = 5;
	t.Type.Fighter = true;
	jet.IsLocked = false;
	jet.MissionStatus = 4;
	CheckIs("4, OK fighter: the ROF", Run(jet), 40);
	Check("4, not strafing: both facings to the target", jet.PrimaryFacing.DesiredFacing.Raw == 0x7FFF
		&& jet.SecondaryFacing.DesiredFacing.Raw == 0x7FFF);
	Check("4, OK fighter: locked, 1", jet.IsLocked && jet.MissionStatus == 1 && jet.Shots.size() == 6);
	// Quirk kept: below 0 ammunition passes the first test, and a fighter
	// then goes to 10.
	jet.Ammo = -1;
	jet.MissionStatus = 4;
	Run(jet);
	Check("4, OK fighter, -1: 10", jet.MissionStatus == 10);
	jet.Ammo = 5;
	t.Type.Fighter = false;
	// OK otherwise: 5, answering 1.
	jet.IsLocked = false;
	jet.MissionStatus = 4;
	CheckIs("4, OK: 1", Run(jet), 1);
	Check("4, OK: 5, not locked", jet.MissionStatus == 5 && !jet.IsLocked && jet.Shots.size() == 12
		&& t.Bystander.Scatters == 4);

	// FACING: close and not strafing: shuffle (4 without CurleyShuffle, 1
	// with), 4 for a fighter; not close: 1.
	jet.Error = 2;
	jet.Close = true;
	jet.MissionStatus = 4;
	CheckIs("4, FACING: 1", Run(jet), 1);
	Check("4, FACING close: 4", jet.MissionStatus == 4 && jet.LastCloseTarget == &t.Target);
	RulesClass::Instance->CurleyShuffle = true;
	Run(jet);
	Check("4, FACING close, CurleyShuffle: 1", jet.MissionStatus == 1);
	t.Type.Fighter = true;
	jet.MissionStatus = 4;
	Run(jet);
	Check("4, FACING close, fighter: 4", jet.MissionStatus == 4);
	t.Type.Fighter = false;
	RulesClass::Instance->CurleyShuffle = false;
	// Library Delta 6 (Phobos 0.5): the aircraft's own CurleyShuffle=.
	{
		std::strncpy(t.Type.ID, "D6CURLEY", sizeof(t.Type.ID) - 1);
		CCINIClass ini;
		ini.WriteString("D6CURLEY", "CurleyShuffle", "yes");
		auto read = [&](Library::Id id) {
			Library::Clear();
			Library::Select(id);
			Library::Read_Techno_Type(&t.Type, &ini);
		};
		read(Library::Id::Delta5);
		jet.MissionStatus = 4;
		Run(jet);
		Check("4, FACING close, Delta 5: [General]'s no, 4", jet.MissionStatus == 4);
		read(Library::Id::Delta6);
		jet.MissionStatus = 4;
		Run(jet);
		Check("4, FACING close, Delta 6: its own yes, 1", jet.MissionStatus == 1);
		RulesClass::Instance->CurleyShuffle = true;
		ini.WriteString("D6CURLEY", "CurleyShuffle", "no");
		read(Library::Id::Delta6);
		jet.MissionStatus = 4;
		Run(jet);
		Check("4, FACING close, Delta 6: its own no over [General]'s yes, 4", jet.MissionStatus == 4);
		RulesClass::Instance->CurleyShuffle = false;
		Library::Clear();
		t.Type.ID[0] = '\0';
	}
	jet.Close = false;
	Run(jet);
	Check("4, FACING not close: 1", jet.MissionStatus == 1);
	// Strafing: 1, answering 45.
	t.Shell.ROT = 1;
	jet.Close = true;
	jet.MissionStatus = 4;
	CheckIs("4, FACING strafing: 45", Run(jet), 45);
	Check("4, FACING strafing: 1", jet.MissionStatus == 1);
	t.Shell.ROT = 5;

	// REARM: nothing. CLOAKED: uncloaks (not silently).
	jet.Error = 3;
	jet.MissionStatus = 4;
	CheckIs("4, REARM: 1", Run(jet), 1);
	Check("4, REARM: still 4", jet.MissionStatus == 4 && jet.Uncloaks == 0);
	jet.Error = 9;
	CheckIs("4, CLOAKED: 1", Run(jet), 1);
	Check("4, CLOAKED: uncloaked, still 4", jet.Uncloaks == 1 && !jet.LastSilent && jet.MissionStatus == 4);
	// Others (RANGE): 5; strafing: unchanged.
	jet.Error = 8;
	CheckIs("4, RANGE: 1", Run(jet), 1);
	Check("4, RANGE: 5", jet.MissionStatus == 5);
	t.Shell.ROT = 0;
	jet.MissionStatus = 4;
	Run(jet);
	Check("4, RANGE strafing: still 4", jet.MissionStatus == 4 && jet.Shots.size() == 12);
}

void TestSecondPass()
{
	Things t;
	Attacker & jet = t.Jet;
	t.Shell.ROT = 5;

	// 5 without a target: 10.
	jet.Target = nullptr;
	jet.MissionStatus = 5;
	CheckIs("5, no target: 1", Run(jet), 1);
	Check("5, no target: 10", jet.MissionStatus == 10);
	jet.Target = &t.Target;

	// OK: both facings, one shot, the scatter, 4 (no CurleyShuffle); the
	// delay.
	jet.Error = 0;
	jet.MissionStatus = 5;
	int draw = NextDraw();
	CheckIs("5, OK: the delay", Run(jet), 450 + draw);
	Check("5, OK: faces, one shot, scattered, 4", jet.PrimaryFacing.DesiredFacing.Raw == 0x7FFF
		&& jet.SecondaryFacing.DesiredFacing.Raw == 0x7FFF && jet.Shots.size() == 1 && t.Bystander.Scatters == 1
		&& jet.MissionStatus == 4 && !jet.ShouldLoseAmmo);
	// The facings even when strafing.
	t.Unface();
	t.Shell.ROT = 0;
	RulesClass::Instance->CurleyShuffle = true;
	jet.MissionStatus = 5;
	Run(jet);
	Check("5, OK strafing, CurleyShuffle: faced, 1", jet.PrimaryFacing.DesiredFacing.Raw == 0x7FFF
		&& jet.MissionStatus == 1 && jet.Shots.size() == 2);
	RulesClass::Instance->CurleyShuffle = false;
	t.Shell.ROT = 5;
	// Out of ammunition: the shot still fired, 10.
	jet.Ammo = 0;
	jet.MissionStatus = 5;
	Run(jet);
	Check("5, OK no ammo: fired, 10", jet.Shots.size() == 3 && jet.MissionStatus == 10);

	// FACING: no ammunition 10; close not strafing: shuffle; strafing: 1
	// and 45.
	jet.Error = 2;
	jet.MissionStatus = 5;
	draw = NextDraw();
	CheckIs("5, FACING no ammo: the delay", Run(jet), 450 + draw);
	Check("5, FACING no ammo: 10", jet.MissionStatus == 10);
	jet.Ammo = 5;
	jet.Close = true;
	jet.MissionStatus = 5;
	Run(jet);
	Check("5, FACING close: 4", jet.MissionStatus == 4);
	jet.Close = false;
	jet.MissionStatus = 5;
	Run(jet);
	Check("5, FACING not close: 1", jet.MissionStatus == 1);
	t.Shell.ROT = 0;
	jet.Close = true;
	jet.MissionStatus = 5;
	CheckIs("5, FACING strafing: 45", Run(jet), 45);
	Check("5, FACING strafing: 1", jet.MissionStatus == 1);
	t.Shell.ROT = 5;

	// REARM: the delay only; CLOAKED: uncloaks.
	jet.Error = 3;
	jet.MissionStatus = 5;
	draw = NextDraw();
	CheckIs("5, REARM: the delay", Run(jet), 450 + draw);
	Check("5, REARM: 5", jet.MissionStatus == 5);
	jet.Error = 9;
	Run(jet);
	Check("5, CLOAKED: uncloaked, 5", jet.Uncloaks == 1 && jet.MissionStatus == 5);
	// Others: close shuffle, not close 1, no ammunition 10.
	jet.Error = 6;
	jet.Close = true;
	Run(jet);
	Check("5, CANT close: 4", jet.MissionStatus == 4);
	jet.Close = false;
	jet.MissionStatus = 5;
	Run(jet);
	Check("5, CANT not close: 1", jet.MissionStatus == 1);
	jet.Ammo = 0;
	jet.MissionStatus = 5;
	Run(jet);
	Check("5, CANT no ammo: 10", jet.MissionStatus == 10 && jet.Shots.size() == 3);
}

void TestStrafe()
{
	Things t;
	Attacker & jet = t.Jet;

	// 6, 7, 8: one shot each, the scatter, heading for the target again,
	// the next step, the ROF.
	jet.Error = 0;
	for (int step = 6; step <= 8; ++step) {
		jet.MissionStatus = step;
		std::size_t const before = jet.Destinations.size();
		CheckIs("6-8, OK: the ROF", Run(jet), 40);
		Check("6-8, OK: one shot, scattered, sent once, next", jet.Shots.size() == static_cast<std::size_t>(step - 5)
			&& t.Bystander.Scatters == step - 5 && jet.Destinations.size() == before + 1
			&& jet.Destinations.back() == &t.Target && jet.Unknowns.back() && jet.MissionStatus == step + 1);
	}
	// RANGE: sent before and after the shot.
	jet.Error = 8;
	jet.MissionStatus = 7;
	CheckIs("7, RANGE: the ROF", Run(jet), 40);
	Check("7, RANGE: sent twice, 8", jet.Destinations.size() == 5 && jet.Shots.size() == 4 && jet.MissionStatus == 8);
	// FACING and CLOAKED fire too.
	jet.Error = 2;
	jet.MissionStatus = 6;
	CheckIs("6, FACING: the ROF", Run(jet), 40);
	jet.Error = 9;
	jet.MissionStatus = 6;
	Run(jet);
	Check("6, FACING and CLOAKED: fired, not uncloaked", jet.Shots.size() == 6 && jet.Uncloaks == 0
		&& jet.MissionStatus == 7);
	// Others: nothing with ammunition; out of it 10 and unlocked.
	jet.Error = 1;
	jet.IsLocked = true;
	jet.MissionStatus = 8;
	CheckIs("8, AMMO: 1", Run(jet), 1);
	Check("8, AMMO with ammunition: unchanged", jet.MissionStatus == 8 && jet.IsLocked && jet.Shots.size() == 6);
	jet.Ammo = 0;
	Run(jet);
	Check("8, AMMO without: 10, unlocked", jet.MissionStatus == 10 && !jet.IsLocked);
	jet.Ammo = 5;
	// Without a target: 10.
	jet.Target = nullptr;
	jet.MissionStatus = 7;
	CheckIs("7, no target: 1", Run(jet), 1);
	Check("7, no target: 10", jet.MissionStatus == 10);
	jet.Target = &t.Target;

	// 9: one shot, the scatter, not sent, 3; (1280 + 1024) / 20 = 115.
	std::size_t const sent = jet.Destinations.size();
	jet.Error = 0;
	jet.MissionStatus = 9;
	CheckIs("9, OK: the run's time", Run(jet), 115);
	Check("9, OK: one shot, not sent, 3", jet.Shots.size() == 7 && jet.Destinations.size() == sent
		&& jet.MissionStatus == 3);
	jet.Error = 8;
	jet.MissionStatus = 9;
	Run(jet);
	Check("9, RANGE: fired, not sent, 3", jet.Shots.size() == 8 && jet.Destinations.size() == sent
		&& jet.MissionStatus == 3);
	// -1000 + 1024 over 20: 1 (truncated). FIX AircraftAttackNoSpeed: a
	// Speed of 0 answers 1 (the executable divides by zero).
	t.Gun.Range = -1000;
	jet.MissionStatus = 9;
	CheckIs("9: 24 / 20", Run(jet), 1);
	t.Gun.Range = -1100;
	jet.MissionStatus = 9;
	CheckIs("9: -76 / 20 toward zero", Run(jet), -3);
	t.Gun.Range = 1280;
	std::size_t shots = 10;
	if constexpr (Fixes::Enabled) {
		t.Type.Speed = 0;
		jet.MissionStatus = 9;
		CheckIs("9, Speed 0: 1", Run(jet), 1);
		t.Type.Speed = 20;
		shots = 11;
	}
	jet.Error = 5;
	jet.MissionStatus = 9;
	CheckIs("9, ILLEGAL: 1", Run(jet), 1);
	Check("9, ILLEGAL: still 9", jet.MissionStatus == 9 && jet.Shots.size() == shots);
}

void TestHome()
{
	Things t;
	Attacker & jet = t.Jet;
	CellStruct const none{InitialValues::g_889e68, InitialValues::g_889e6a};
	CellStruct edge;
	CellClass * const home = MapClass::Instance.GetCellAt(
		*MapClass::Instance.PickCellOnEdge(&edge, 0, none, none, 4, true, static_cast<MovementZone>(0)));

	// A shot owed is taken; ammunition and a target: 1.
	jet.MissionStatus = 10;
	jet.ShouldLoseAmmo = true;
	jet.IsLocked = true;
	jet.Ammo = 2;
	CheckIs("10, target: 1", Run(jet), 1);
	Check("10, target: one taken, unlocked, 1", jet.Ammo == 1 && !jet.ShouldLoseAmmo && !jet.IsLocked
		&& jet.MissionStatus == 1 && jet.Destinations.empty());
	// Out of ammunition (the owed shot not below 0), a computer house: the
	// target kept; home to the edge, idle.
	jet.Ammo = 0;
	jet.ShouldLoseAmmo = true;
	jet.MissionStatus = 10;
	CheckIs("10, out: 1", Run(jet), 1);
	Check("10, out: not below 0, target kept", jet.Ammo == 0 && jet.Target == &t.Target && jet.TargetsSet == 0);
	Check("10, out: the edge cell with true", jet.Destinations == std::vector<AbstractClass *>{home}
		&& jet.Unknowns.back() && home != nullptr);
	Check("10, out: idle (false, true), returning", jet.EnterIdles == 1 && !jet.LastEnterIdleInitial
		&& jet.LastEnterIdleUnused && jet.IsReturningFromAttackRun && jet.Queued.empty() && jet.MissionStatus == 10);
	// A human house, or a spawned aircraft: the target dropped.
	t.House.IsInPlayerControl = true;
	Run(jet);
	Check("10, human: target dropped", jet.TargetsSet == 1 && jet.LastTargetSet == nullptr && jet.Target == nullptr);
	t.House.IsInPlayerControl = false;
	jet.Target = &t.Target;
	jet.Spawned = true;
	Run(jet);
	Check("10, spawned: target dropped", jet.TargetsSet == 2 && jet.Target == nullptr && jet.EnterIdles == 3);
	jet.Spawned = false;
	// Ammunition but no target: home; with an air strike it queues
	// Retreat instead of idling.
	AirstrikeClass * const strike = new AirstrikeClass; // kept to the end
	jet.Airstrike = strike;
	jet.Ammo = 3;
	jet.IsReturningFromAttackRun = false;
	CheckIs("10, strike: 1", Run(jet), 1);
	Check("10, strike: Retreat queued (false), no idle", jet.Queued == std::vector<Mission>{Mission::Retreat}
		&& !jet.LastQueueStart && jet.EnterIdles == 3 && jet.IsReturningFromAttackRun
		&& jet.Destinations.size() == 4 && jet.Destinations.back() == home);
	// No ammunition with a strike: idle.
	jet.Ammo = 0;
	Run(jet);
	Check("10, strike, out: idle", jet.Queued.size() == 1 && jet.EnterIdles == 4);
	jet.Airstrike = nullptr;
}

} // namespace

// LIBRARY Delta4 (Phobos 0.4): Strafing= (and none with a Trajectory=),
// Strafing.Shots= past 5 counted by the run, every run's end delay
// (Strafing.EndDelay=), Strafing.UseAmmoPerShot=, SimulateBurst='s shot
// numbers, a spy plane's pictures; Delta 2's runs for comparison.
void TestDelta4Strafe()
{
	Things t;
	Attacker & jet = t.Jet;
	std::strcpy(t.Gun.ID, "W18LGUN");
	std::strcpy(t.Shell.ID, "W18LSHELL");
	t.Gun.Burst = 1;
	auto read = [&](Library::Id id, CCINIClass & ini) {
		Library::Clear();
		Library::Select(id);
		Library::Read_Bullet_Type(&t.Shell, &ini);
		Library::Read_Weapon_Type(&t.Gun, &ini);
	};
	auto strafes = [&]() {
		return jet.AircraftClass::Is_Strafe();
	};
	// A run from step 4: the steps' answers until it is over (at most 20).
	auto run = [&](std::vector<int> & answers) {
		answers.clear();
		jet.Error = 0;
		jet.MissionStatus = 4;
		answers.push_back(Run(jet));
		while (jet.MissionStatus == 6 && answers.size() < 20) {
			answers.push_back(Run(jet));
		}
	};
	std::vector<int> answers;

	{
		CCINIClass ini;
		ini.WriteString("W18LGUN", "Strafing", "no");
		read(Library::Id::Delta4, ini);
		Check("delta4 Strafing=no: no strafing", strafes() == 0);
		ini.WriteString("W18LGUN", "Strafing", "yes");
		t.Shell.ROT = 5;
		read(Library::Id::Delta4, ini);
		Check("delta4 Strafing=yes: strafing with ROT 5", strafes() == 1);
		t.Shell.ROT = 0;
	}
	{
		CCINIClass ini;
		ini.WriteString("W18LSHELL", "Trajectory", "Straight");
		read(Library::Id::Delta3, ini);
		Check("delta3: a Trajectory= strafes (gamemd's rule)", strafes() == 1);
		read(Library::Id::Delta4, ini);
		Check("delta4: a Trajectory= does not strafe", strafes() == 0);
		ini.WriteString("W18LGUN", "Strafing", "yes");
		read(Library::Id::Delta4, ini);
		Check("delta4: Strafing=yes over the Trajectory=", strafes() == 1);
	}
	{
		CCINIClass ini;
		ini.WriteString("W18LGUN", "Strafing.Shots", "7");
		ini.WriteString("W18LGUN", "Strafing.SimulateBurst", "yes");
		read(Library::Id::Delta2, ini);
		jet.MissionStatus = 4;
		jet.Error = 0;
		Run(jet);
		CheckIs("delta2 Strafing.Shots=7: held to 5 (step 6)", jet.MissionStatus, 6);
		read(Library::Id::Delta4, ini);
		std::size_t const before = jet.Shots.size();
		jet.Ammo = 5;
		jet.ShouldLoseAmmo = false;
		run(answers);
		bool rof = answers.size() == 7;
		for (std::size_t i = 0; i + 1 < answers.size(); ++i) {
			rof = rof && answers[i] == 40;
		}
		Check("delta4 Strafing.Shots=7: seven shots, the ROF between", rof && jet.Shots.size() == before + 7);
		Check("delta4 Strafing.Shots=7: over after (1280 + 1024) / 20", answers.back() == 115 && jet.MissionStatus == 3);
		Check("delta4: ammunition once for the run (gamemd)", jet.Ammo == 5 && jet.ShouldLoseAmmo);
		CheckIs("delta4 SimulateBurst: the last shot numbered 6", jet.CurrentBurstIndex, 6);
	}
	{
		CCINIClass ini;
		ini.WriteString("W18LGUN", "Strafing.Shots", "1");
		read(Library::Id::Delta2, ini);
		jet.MissionStatus = 4;
		CheckIs("delta2 one shot: the ROF", Run(jet), 40);
		CheckIs("delta2 one shot: over at once", jet.MissionStatus, 3);
		read(Library::Id::Delta4, ini);
		run(answers);
		Check("delta4 one shot: over after the end delay", answers.size() == 1 && answers[0] == 115
			&& jet.MissionStatus == 3);
		ini.WriteString("W18LGUN", "Strafing.EndDelay", "30");
		read(Library::Id::Delta4, ini);
		run(answers);
		Check("delta4 Strafing.EndDelay=30", answers.size() == 1 && answers[0] == 30);
	}
	{
		CCINIClass ini;
		ini.WriteString("W18LGUN", "Strafing.Shots", "3");
		ini.WriteString("W18LGUN", "Strafing.UseAmmoPerShot", "yes");
		read(Library::Id::Delta4, ini);
		jet.Ammo = 5;
		jet.ShouldLoseAmmo = false;
		run(answers);
		Check("delta4 UseAmmoPerShot: a round a shot, none owed", answers.size() == 3 && jet.Ammo == 2
			&& !jet.ShouldLoseAmmo && jet.MissionStatus == 3);
		jet.Ammo = 5;
	}
	{
		CCINIClass ini;
		read(Library::Id::Delta4, ini);
		Check("delta4 spy plane, no Strafing.Shots=: pictures unlimited", Library::Delta4::Picture_Allowed(&jet)
			&& Library::Delta4::Picture_Allowed(&jet) && Library::Delta4::Picture_Allowed(&jet));
		ini.WriteString("W18LGUN", "Strafing.Shots", "2");
		read(Library::Id::Delta4, ini);
		bool const first = Library::Delta4::Picture_Allowed(&jet);
		bool const second = Library::Delta4::Picture_Allowed(&jet);
		Check("delta4 spy plane, Strafing.Shots=2: two pictures", first && second
			&& !Library::Delta4::Picture_Allowed(&jet));
		Library::Delta4::Forget_Strafe(&jet);
	}
	Library::Clear();
	t.Gun.ID[0] = '\0';
	t.Shell.ID[0] = '\0';
}

int main()
{
	RulesToTheEnd();
	static World w;
	world = &w;
	TestStartAndHead();
	TestApproach();
	TestFire();
	TestSecondPass();
	TestStrafe();
	TestHome();
	TestDelta4Strafe();
	if (failures == 0) {
		std::printf("w18l_aircraftattack: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
