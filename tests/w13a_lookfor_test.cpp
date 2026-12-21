// VERIFIES 0x709820 (TechnoClass::TargetAndEstimateDamage, slot 231)
// VERIFIES 0x524790 (InfantryTypeClass::GetRepairStep, slot 45)
// A techno's look for a target (wave 13a): the frame and the targeting
// timer, a kept target dropped by its fire error (or the spawn manager's
// target reset), and a new target taken from slot 241 with its expected
// health lowered; and the soldier's repair step.
//
// Expected values by hand from the disassembly, except where a line says
// "model": the scenario's random draw is predicted with a copy of the
// generator, and EstimateDamage (converted, tested in w13a_fire_test)
// gives the expected-health drop. The fire error (slot 240), the weapon
// choice (slot 185) and the threat search (slot 241, still a pending seam)
// are scripted by a small subclass; slot 242 records and keeps the target.
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "bullettype/bullettypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "spawn/spawnmanagerclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cstring>

using namespace W12n;

namespace {

World * world = nullptr;

struct Looker : FakeUnit
{
	int GetFireError(AbstractClass * target, int weaponIndex, bool checkRange) override
	{
		++ErrorsAsked;
		LastErrorTarget = target;
		LastErrorWeapon = weaponIndex;
		LastErrorRange = checkRange;
		return FireError;
	}
	AbstractClass * GreatestThreat(unsigned threat, CoordStruct * coords, bool onlyTargetHouseEnemy) override
	{
		++ThreatsAsked;
		LastThreat = threat;
		LastCoords = coords;
		LastOnlyEnemy = onlyTargetHouseEnemy;
		return Found;
	}
	int SelectWeapon(AbstractClass * target) const override
	{
		++WeaponsSelected;
		LastSelectedFor = target;
		return Selected;
	}
	void SetTarget(AbstractClass * target) override
	{
		FakeUnit::SetTarget(target);
		Target = target;
	}
	int FireError = 0;
	int ErrorsAsked = 0;
	AbstractClass * LastErrorTarget = nullptr;
	int LastErrorWeapon = -1;
	bool LastErrorRange = false;
	AbstractClass * Found = nullptr;
	int ThreatsAsked = 0;
	unsigned LastThreat = 0;
	CoordStruct * LastCoords = nullptr;
	bool LastOnlyEnemy = true;
	int Selected = 0;
	mutable int WeaponsSelected = 0;
	mutable AbstractClass * LastSelectedFor = nullptr;
};

struct Rig
{
	HouseClass House;
	HouseClass Enemy;
	HouseTypeClass Country; // armor 1 for the damage estimate
	UnitTypeClass Type;
	UnitTypeClass VictimType;
	WeaponTypeClass Weapon;
	WarheadTypeClass Warhead;
	BulletTypeClass Bullet;
	SpawnManagerClass Spawner;
	Looker Unit;
	FakeUnit Victim;
	CoordStruct Where{1000, 2000, 0};
};

// A vehicle with one weapon (40 damage, an accurate projectile) on the
// Guard mission, no target; a vehicle with 500 expected health as the
// candidate.
void Arm(Rig & r)
{
	r.House.ArrayIndex = 0;
	r.Enemy.ArrayIndex = 1;
	r.Enemy.Type = &r.Country;
	r.Weapon = WeaponTypeClass{};
	r.Weapon.Projectile = &r.Bullet;
	r.Weapon.Warhead = &r.Warhead;
	r.Weapon.Damage = 40;
	for (double & verses : r.Warhead.Verses) {
		verses = 1.0;
	}
	world->Rules.MaxDamage = 1000;
	r.Bullet.Inaccurate = false;
	r.Type.Weapon[0].WeaponType = &r.Weapon;
	r.Type.Weapon[1].WeaponType = nullptr;
	r.Type.DistributedFire = false;
	r.VictimType.Strength = 500;
	r.Unit.Type = &r.Type;
	r.Unit.Owner = &r.House;
	r.Unit.FirepowerMultiplier = 1.0;
	r.Unit.ArmorMultiplier = 1.0;
	r.Unit.CurrentMission = Mission::Guard;
	r.Unit.Target = nullptr;
	r.Unit.ShouldLoseTargetNow = 0;
	r.Unit.SpawnManager = nullptr;
	r.Unit.TargetingTimer = CDTimerClass{};
	r.Unit.unknown_4FC = 0;
	r.Unit.FireError = 0;
	r.Unit.ErrorsAsked = 0;
	r.Unit.Found = nullptr;
	r.Unit.ThreatsAsked = 0;
	r.Unit.Selected = 0;
	r.Unit.WeaponsSelected = 0;
	r.Unit.TargetsSet = 0;
	r.Unit.LastTargetSet = nullptr;
	r.Victim.Type = &r.VictimType;
	r.Victim.Owner = &r.Enemy;
	r.Victim.EstimatedHealth = 500;
	r.Spawner.Target = nullptr;
	r.Spawner.NewTarget = nullptr;
	r.Spawner.Status = 0;
	world->Rules.GuardAreaTargetingDelay = 36;
	world->Rules.NormalTargetingDelay = 27;
	Unsorted::CurrentFrame = 100;
}

void TestTimer(Rig & r)
{
	Arm(r);
	r.Unit.CurrentMission = Mission::Area_Guard;
	Unsorted::CurrentFrame = 140;
	Randomizer copy = world->Scenario.Random;
	int const extra = copy.RandomRanged(0, 2); // model
	Check("timer: no target found", !r.Unit.TechnoClass::TargetAndEstimateDamage(&r.Where, 0));
	CheckIs("timer: the frame noted", r.Unit.unknown_4FC, 140);
	CheckIs("timer: started now", r.Unit.TargetingTimer.StartTime, 140);
	CheckIs("timer: GuardAreaTargetingDelay and the draw (model)", r.Unit.TargetingTimer.TimeLeft, 36 + extra);
	Check("timer: one draw of the scenario's generator (model)", world->Scenario.Random.Next1 == copy.Next1
		&& world->Scenario.Random.Next2 == copy.Next2);
	r.Unit.CurrentMission = Mission::Guard;
	int const extra2 = copy.RandomRanged(0, 2); // model
	r.Unit.TechnoClass::TargetAndEstimateDamage(&r.Where, 0);
	CheckIs("timer: NormalTargetingDelay on another mission (model)", r.Unit.TargetingTimer.TimeLeft, 27 + extra2);

	// LIBRARY Delta6 (Phobos 0.5): the AI/Player delays, the techno's over
	// [General]'s over gamemd's; an attack move's (default the normal).
	CCINIClass rules;
	rules.WriteString("General", "AINormalTargetingDelay", "50");
	rules.WriteString("General", "PlayerGuardAreaTargetingDelay", "60");
	rules.WriteString("General", "AIAttackMoveTargetingDelay", "70");
	char savedId[sizeof(r.Type.ID)];
	std::memcpy(savedId, r.Type.ID, sizeof(savedId));
	std::strcpy(r.Type.ID, "W13ASCAN");
	rules.WriteString("W13ASCAN", "PlayerNormalTargetingDelay", "15");
	struct ScanCase
	{
		Library::Id Series;
		Mission Now;
		bool AttackMove;
		bool Human;
		int Delay;
		char const * What;
	};
	for (ScanCase const c : {ScanCase{Library::Id::Delta5, Mission::Guard, false, false, 27, "delta5 scan delay: gamemd's"},
			 ScanCase{Library::Id::Delta6, Mission::Guard, false, false, 50, "delta6 scan delay: [General] AI normal"},
			 ScanCase{Library::Id::Delta6, Mission::Guard, false, true, 15, "delta6 scan delay: the type's player normal"},
			 ScanCase{Library::Id::Delta6, Mission::Area_Guard, false, true, 60, "delta6 scan delay: [General] player guard"},
			 ScanCase{Library::Id::Delta6, Mission::Area_Guard, false, false, 36, "delta6 scan delay: AI guard, gamemd's"},
			 ScanCase{Library::Id::Delta6, Mission::Move, true, false, 70, "delta6 scan delay: [General] AI attack move"},
			 ScanCase{Library::Id::Delta6, Mission::Move, true, true, 27, "delta6 scan delay: player attack move, the normal"}}) {
		Library::Clear();
		Library::Select(c.Series);
		Library::Read_General(&rules);
		Library::Read_Techno_Type(&r.Type, &rules);
		Arm(r);
		r.Unit.CurrentMission = c.Now;
		r.Unit.MegaMission = c.AttackMove ? Mission::AttackMove : Mission::None;
		r.House.IsHumanPlayer = c.Human;
		Randomizer draw = world->Scenario.Random;
		int const more = draw.RandomRanged(0, 2);
		r.Unit.TechnoClass::TargetAndEstimateDamage(&r.Where, 0);
		CheckIs(c.What, r.Unit.TargetingTimer.TimeLeft, c.Delay + more);
	}
	Library::Clear();
	r.Unit.MegaMission = Mission::None;
	r.House.IsHumanPlayer = false;
	std::memcpy(r.Type.ID, savedId, sizeof(savedId));
}

void TestKeep(Rig & r)
{
	Arm(r);
	r.Unit.Target = &r.Victim;
	r.Unit.FireError = 6;
	Check("keep: a target is had", r.Unit.TechnoClass::TargetAndEstimateDamage(&r.Where, 0));
	CheckIs("keep: without the flag no fire error is asked", r.Unit.ErrorsAsked, 0);
	CheckIs("keep: no new search", r.Unit.ThreatsAsked, 0);
	CheckIs("keep: the target is not touched", r.Unit.TargetsSet, 0);
	// Only the flag's low byte is tested.
	r.Unit.ShouldLoseTargetNow = 0x100;
	r.Unit.TechnoClass::TargetAndEstimateDamage(&r.Where, 0);
	CheckIs("keep: a flag word without its low byte", r.Unit.ErrorsAsked, 0);

	// AMMO (1) and OK keep it.
	r.Unit.ShouldLoseTargetNow = 1;
	r.Unit.Selected = 1;
	r.Unit.FireError = 1;
	Check("keep: out of ammunition, kept", r.Unit.TechnoClass::TargetAndEstimateDamage(&r.Where, 0)
		&& r.Unit.Target == &r.Victim && r.Unit.TargetsSet == 0);
	Check("keep: the fire error is asked for the chosen weapon, with range", r.Unit.ErrorsAsked == 1
		&& r.Unit.LastErrorTarget == &r.Victim && r.Unit.LastErrorWeapon == 1 && r.Unit.LastErrorRange
		&& r.Unit.LastSelectedFor == &r.Victim);
}

void TestDrop(Rig & r)
{
	int const errors[] = {5, 6, 8};
	char const * const names[] = {"drop: ILLEGAL", "drop: CANT without a spawn manager", "drop: RANGE"};
	for (int i = 0; i < 3; ++i) {
		Arm(r);
		r.Unit.Target = &r.Victim;
		r.Unit.ShouldLoseTargetNow = 1;
		r.Unit.FireError = errors[i];
		bool const had = r.Unit.TechnoClass::TargetAndEstimateDamage(&r.Where, 0);
		Check(names[i], !had && r.Unit.Target == nullptr && r.Unit.TargetsSet == 1 && r.Unit.LastTargetSet == nullptr);
		// With the target gone the search runs in the same call.
		CheckIs("drop: then a search", r.Unit.ThreatsAsked, 1);
	}

	// CANT with a spawn manager: the spawner's target goes, not the
	// object's.
	Arm(r);
	r.Unit.Target = &r.Victim;
	r.Unit.ShouldLoseTargetNow = 1;
	r.Unit.FireError = 6;
	r.Unit.SpawnManager = &r.Spawner;
	r.Spawner.Target = &r.Victim;
	r.Spawner.NewTarget = &r.Victim;
	r.Spawner.Status = 3;
	Check("drop: CANT with a spawn manager keeps the target", r.Unit.TechnoClass::TargetAndEstimateDamage(&r.Where, 0)
		&& r.Unit.Target == &r.Victim && r.Unit.TargetsSet == 0);
	Check("drop: the spawn manager's target is reset", r.Spawner.Target == nullptr && r.Spawner.NewTarget == nullptr
		&& r.Spawner.Status == 0);
	CheckIs("drop: no search", r.Unit.ThreatsAsked, 0);
	r.Unit.SpawnManager = nullptr;
}

void TestFind(Rig & r)
{
	Arm(r);
	r.Unit.Found = &r.Victim;
	int const estimate = r.Unit.EstimateDamage(&r.Victim, &r.Weapon); // model
	// 40 damage, every multiplier 1: 40 by hand.
	CheckIs("find: the estimate (model against hand)", estimate, 40);
	Check("find: a target found", r.Unit.TechnoClass::TargetAndEstimateDamage(&r.Where, 0x1F));
	Check("find: the Range and Area kinds only, around the coordinates, of any house", r.Unit.ThreatsAsked == 1
		&& r.Unit.LastThreat == 3u && r.Unit.LastCoords == &r.Where && !r.Unit.LastOnlyEnemy);
	Check("find: taken", r.Unit.Target == &r.Victim && r.Unit.TargetsSet == 1);
	Check("find: the weapon is chosen for the new target", r.Unit.LastSelectedFor == &r.Victim);
	CheckIs("find: its expected health drops (model)", r.Victim.EstimatedHealth, 500 - estimate);

	// An Inaccurate projectile: no estimate.
	Arm(r);
	r.Unit.Found = &r.Victim;
	r.Bullet.Inaccurate = true;
	Check("find: inaccurate, taken", r.Unit.TechnoClass::TargetAndEstimateDamage(&r.Where, 0) && r.Unit.Target == &r.Victim);
	CheckIs("find: inaccurate, no estimate", r.Victim.EstimatedHealth, 500);
	r.Bullet.Inaccurate = false;

	// A weapon slot without a weapon: no estimate.
	Arm(r);
	r.Unit.Found = &r.Victim;
	r.Unit.Selected = 1;
	Check("find: no weapon, taken", r.Unit.TechnoClass::TargetAndEstimateDamage(&r.Where, 0) && r.Unit.Target == &r.Victim);
	CheckIs("find: no weapon, no estimate", r.Victim.EstimatedHealth, 500);

	// A cell (no techno flag): taken, nothing estimated.
	Arm(r);
	CellClass & cell = world->At(6, 6);
	r.Unit.Found = &cell;
	Check("find: a cell, taken", r.Unit.TechnoClass::TargetAndEstimateDamage(&r.Where, 0) && r.Unit.Target == &cell);
	CheckIs("find: a cell, the candidate untouched", r.Victim.EstimatedHealth, 500);

	// Nothing found: no target set, the weapon still chosen (for none).
	Arm(r);
	r.Unit.LastSelectedFor = &r.Victim;
	Check("find: nothing", !r.Unit.TechnoClass::TargetAndEstimateDamage(&r.Where, 0) && r.Unit.TargetsSet == 0);
	Check("find: nothing, the weapon is chosen for no target", r.Unit.WeaponsSelected == 1 && r.Unit.LastSelectedFor == nullptr);

	// A DistributedFire type: the search's answer is not used; the
	// distributed pick (no scanned targets) chooses nothing.
	Arm(r);
	r.Type.DistributedFire = true;
	r.Unit.Found = &r.Victim;
	Check("find: distributed fire takes nothing here", !r.Unit.TechnoClass::TargetAndEstimateDamage(&r.Where, 0)
		&& r.Unit.ThreatsAsked == 1 && r.Unit.TargetsSet == 0 && r.Unit.WeaponsSelected == 0);
	CheckIs("find: distributed fire, no estimate", r.Victim.EstimatedHealth, 500);
	r.Type.DistributedFire = false;
}

void TestRepairStep()
{
	InfantryTypeClass soldier;
	world->Rules.IRepairStep = 7;
	world->Rules.RepairStep = 3;
	CheckIs("repair step: the rules' IRepairStep", soldier.GetRepairStep(), 7);
	world->Rules.IRepairStep = 1;
	world->Rules.RepairStep = 0;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	Rig * const rig = new Rig;
	TestTimer(*rig);
	TestKeep(*rig);
	TestDrop(*rig);
	TestFind(*rig);
	TestRepairStep();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
