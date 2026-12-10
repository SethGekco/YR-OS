// VERIFIES 0x4D5660 (FootClass::Stun)
// VERIFIES 0x44EB10 (BuildingClass::GetCrew)
// VERIFIES 0x4555D0 (BuildingClass::IsPowerOnline)
// VERIFIES 0x443B90 (BuildingClass::SetTarget)
// VERIFIES 0x51B1F0 (InfantryClass::SetTarget)
// VERIFIES 0x5228D0 (InfantryClass::IsDeployed)
// The slots the foundation pass of wave 8 converted on FootClass,
// BuildingClass and InfantryClass. The fakes keep their recorders for
// slots 232 and 242, so each body is called by its qualified name.
// Expected values are worked out by hand from the pseudocode; the random
// draws are compared with a second generator started from the same seed.
#include "fakes.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <new>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

struct World
{
	World()
	{
		ScenarioClass::Instance = &Scenario;
		RulesClass::Instance = &Rules;
	}
	ScenarioClass Scenario;
	RulesClass Rules;
};

World & TheWorld()
{
	static World world;
	return world;
}

struct TechnoArrayGuard
{
	int Count = TechnoClass::Array.Count;
	~TechnoArrayGuard()
	{
		while (TechnoClass::Array.Count > Count) {
			TechnoClass::Array.RemoveItem(TechnoClass::Array.Count - 1);
		}
	}
};

template<class T>
void Revive(T & object)
{
	object.IsAlive = true;
	object.Health = 10;
}

struct StoppingLocomotor : FakeLocomotion
{
	void OPENYR_SYSTEM_CALL Stop_Moving() override { ++Stops; }
	int Stops = 0;
};

void TestFootStun()
{
	TheWorld();
	TechnoArrayGuard guard;
	// The destination and the path go, the locomotor is stopped, then
	// TechnoClass's part: the target, the destination once more, gone
	// from the map for good.
	{
		FakeFoot foot(AbstractType::Unit);
		StoppingLocomotor locomotor;
		foot.Locomotor = &locomotor;
		foot.PathDirections[0] = 3;
		foot.PathDirections[1] = 4;
		foot.FootClass::Stun();
		Check("foot stun: the destination is dropped twice", foot.DestinationsSet == 2
			&& foot.LastDestinationSet == nullptr);
		Check("foot stun: the path is dropped (its first step only)", foot.PathDirections[0] == -1
			&& foot.PathDirections[1] == 4);
		Check("foot stun: the locomotor is stopped once", locomotor.Stops == 1);
		Check("foot stun: the target is dropped", foot.TargetsSet == 1 && foot.LastTargetSet == nullptr);
		Check("foot stun: disappears for good", foot.Disappears == 1 && foot.LastDisappearPermanent);
		Check("foot stun: the fake's own recorder was not the one called", foot.Stuns == 0);
		foot.Locomotor = nullptr;
	}
	// Held by a locomotor weapon: FootClass's part is the same, the craft
	// stays on the map.
	{
		FakeFoot held(AbstractType::Unit);
		StoppingLocomotor locomotor;
		held.Locomotor = &locomotor;
		held.IsAttackedByLocomotor = true;
		held.IsSelected = true;
		held.PathDirections[0] = 7;
		held.FootClass::Stun();
		Check("foot stun held: stopped all the same", locomotor.Stops == 1 && held.PathDirections[0] == -1
			&& held.DestinationsSet == 2 && held.TargetsSet == 1);
		Check("foot stun held: stays, deselected", held.Disappears == 0 && !held.IsSelected);
		held.Locomotor = nullptr;
	}
	// FIX FootStopNoLocomotor: without a locomotor nothing is stopped;
	// the rest happens (the executable raises a COM error in StopMoving).
	if constexpr (Fixes::Enabled) {
		FakeFoot foot(AbstractType::Unit);
		foot.PathDirections[0] = 2;
		foot.FootClass::Stun();
		Check("foot stun: no locomotor (fix)", foot.PathDirections[0] == -1 && foot.DestinationsSet == 2
			&& foot.Disappears == 1);
	}
}

void TestBuildingCrew()
{
	World & world = TheWorld();
	TechnoArrayGuard guard;
	static InfantryTypeClass engineer;
	static InfantryTypeClass technician;
	static InfantryTypeClass conscript;
	static BuildingTypeClass yardType;
	static BuildingTypeClass plantType;
	static WeaponTypeClass gun;
	InfantryTypeClass * const savedEngineer = world.Rules.Engineer;
	InfantryTypeClass * const savedTechnician = world.Rules.Technician;
	InfantryTypeClass * const savedSoviet = world.Rules.SovietCrew;
	world.Rules.Engineer = &engineer;
	world.Rules.Technician = &technician;
	world.Rules.SovietCrew = &conscript;
	// A construction yard: the type that builds buildings.
	yardType.Factory = AbstractType::BuildingType;
	yardType.Crewed = true;
	plantType.Factory = AbstractType::None;
	plantType.Crewed = true;

	HouseTypeClass country;
	country.SideIndex = 1;
	HouseClass owner;
	owner.Type = &country;
	owner.SideIndex = 1; // SovietCrew

	// An unarmed yard that never changed hands: 25 in 100 an Engineer,
	// else the side's crew; one number per call.
	{
		FakeBuilding yard;
		yard.Type = &yardType;
		yard.Owner = &owner;
		new (&world.Scenario.Random) Randomizer(1234);
		Randomizer model(1234);
		int engineers = 0;
		int crews = 0;
		bool same = true;
		for (int i = 0; i < 400; ++i) {
			InfantryTypeClass * const expected = model.RandomRanged(0, 99) < 25 ? &engineer : &conscript;
			InfantryTypeClass * const crew = static_cast<BuildingClass const &>(yard).GetCrew();
			same = same && crew == expected;
			engineers += crew == &engineer;
			crews += crew == &conscript;
		}
		Check("crew: the yard's Engineer one time in four, by the draw", same);
		Check("crew: both answers were seen", engineers > 50 && crews > 200 && engineers + crews == 400);
		Check("crew: one number per call", world.Scenario.Random.RandomRanged(0, 99999) == model.RandomRanged(0, 99999));

		// Captured once: TechnoClass's answer, and no number.
		yard.HasBeenCaptured = true;
		same = true;
		for (int i = 0; i < 50; ++i) {
			same = same && static_cast<BuildingClass const &>(yard).GetCrew() == &conscript;
		}
		Check("crew: a captured yard has the side's crew", same);
		Check("crew: and draws nothing", world.Scenario.Random.RandomRanged(0, 99999) == model.RandomRanged(0, 99999));
	}
	// Another building: never the Engineer, but the number is drawn
	// before the type is looked at.
	{
		FakeBuilding plant;
		plant.Type = &plantType;
		plant.Owner = &owner;
		new (&world.Scenario.Random) Randomizer(77);
		Randomizer model(77);
		bool same = true;
		for (int i = 0; i < 100; ++i) {
			model.RandomRanged(0, 99);
			same = same && static_cast<BuildingClass const &>(plant).GetCrew() == &conscript;
		}
		Check("crew: no Engineer outside a yard", same);
		Check("crew: the number is drawn all the same", world.Scenario.Random.RandomRanged(0, 99999) == model.RandomRanged(0, 99999));

		// Not Crewed: nobody, after the draw.
		plantType.Crewed = false;
		model.RandomRanged(0, 99);
		Check("crew: an uncrewed building", static_cast<BuildingClass const &>(plant).GetCrew() == nullptr);
		Check("crew: drew its number", world.Scenario.Random.RandomRanged(0, 99999) == model.RandomRanged(0, 99999));
		plantType.Crewed = true;
	}
	// An armed yard: when the first number says no Engineer, TechnoClass
	// draws a second one (15 in 100 a Technician).
	{
		yardType.Weapon[0].WeaponType = &gun;
		FakeBuilding yard;
		yard.Type = &yardType;
		yard.Owner = &owner;
		new (&world.Scenario.Random) Randomizer(99);
		Randomizer model(99);
		int seen[3] = {0, 0, 0};
		bool same = true;
		for (int i = 0; i < 600; ++i) {
			InfantryTypeClass * expected = &engineer;
			if (model.RandomRanged(0, 99) >= 25) {
				expected = model.RandomRanged(0, 99) < 15 ? &technician : &conscript;
			}
			InfantryTypeClass * const crew = static_cast<BuildingClass const &>(yard).GetCrew();
			same = same && crew == expected;
			seen[crew == &engineer ? 0 : crew == &technician ? 1 : 2] += 1;
		}
		Check("crew: armed, the second draw is TechnoClass's", same);
		Check("crew: all three answers were seen", seen[0] > 0 && seen[1] > 0 && seen[2] > 0);
		Check("crew: the generators agree at the end", world.Scenario.Random.RandomRanged(0, 99999) == model.RandomRanged(0, 99999));
		yardType.Weapon[0].WeaponType = nullptr;
	}
	world.Rules.Engineer = savedEngineer;
	world.Rules.Technician = savedTechnician;
	world.Rules.SovietCrew = savedSoviet;
}

void TestPowerOnline()
{
	TheWorld();
	TechnoArrayGuard guard;
	static BuildingTypeClass type;
	int const savedFrame = Unsorted::CurrentFrame;
	HouseClass owner;
	FakeBuilding building;
	building.Type = &type;
	building.Owner = &owner;
	building.Health = 10;
	building.HasPower = true;
	building.CurrentMission = Mission::Guard;
	BuildingClass const & asked = building;

	Check("power: a working building", asked.IsPowerOnline());

	// Its own switch, unless two or more infantry overpower it.
	building.HasPower = false;
	Check("power: switched off", !asked.IsPowerOnline());
	building.Overpowerers.Count = 1;
	Check("power: one infantry is not enough", !asked.IsPowerOnline());
	building.Overpowerers.Count = 2;
	Check("power: two overpower it", asked.IsPowerOnline());
	// EMP and a dead building whatever else.
	building.EMPLockRemaining = 1;
	Check("power: under EMP", !asked.IsPowerOnline());
	building.EMPLockRemaining = 0;
	building.Health = 0;
	Check("power: no health", !asked.IsPowerOnline());
	building.Health = 1;
	Check("power: one point of health", asked.IsPowerOnline());
	building.Overpowerers.Count = 0;
	building.HasPower = true;

	// A Powered type that draws power needs a house with enough of it.
	type.Powered = true;
	type.Drain = 10;
	owner.PowerOutput = 199;
	owner.PowerDrain = 200;
	Check("power: the house is short", !asked.IsPowerOnline());
	building.Overpowerers.Count = 2;
	Check("power: short, but overpowered", asked.IsPowerOnline());
	building.Overpowerers.Count = 1;
	Check("power: short, one infantry", !asked.IsPowerOnline());
	building.Overpowerers.Count = 0;
	owner.PowerOutput = 200;
	Check("power: the house has just enough", asked.IsPowerOnline());
	owner.PowerOutput = 0;
	type.Drain = 0;
	Check("power: a type that draws nothing", asked.IsPowerOnline());
	type.Drain = 10;
	type.Powered = false;
	Check("power: a type that is not Powered", asked.IsPowerOnline());
	type.Drain = 0;

	// PoweredSpecial: not during the house's blackout, not while drained.
	type.PoweredSpecial = true;
	Check("power special: no blackout", asked.IsPowerOnline());
	owner.PowerBlackoutTimer.StartTime = -1; // a stopped timer keeps its time
	owner.PowerBlackoutTimer.TimeLeft = 5;
	Check("power special: a stopped timer with time on it", !asked.IsPowerOnline());
	owner.PowerBlackoutTimer.StartTime = 100;
	owner.PowerBlackoutTimer.TimeLeft = 50;
	Unsorted::CurrentFrame = 149;
	Check("power special: one frame of blackout left", !asked.IsPowerOnline());
	Unsorted::CurrentFrame = 150;
	Check("power special: the blackout is over", asked.IsPowerOnline());
	Unsorted::CurrentFrame = 900;
	Check("power special: long over", asked.IsPowerOnline());
	owner.IsBeingDrained = true;
	Check("power special: drained", !asked.IsPowerOnline());
	type.PoweredSpecial = false;
	Check("power: the blackout is nothing to other types", asked.IsPowerOnline());
	owner.IsBeingDrained = false;
	owner.PowerBlackoutTimer.StartTime = -1;
	owner.PowerBlackoutTimer.TimeLeft = 0;

	// NeedsEngineer.
	type.NeedsEngineer = true;
	Check("power: needs an engineer", !asked.IsPowerOnline());
	building.HasEngineer = true;
	Check("power: has its engineer", asked.IsPowerOnline());
	type.NeedsEngineer = false;
	building.HasEngineer = false;

	// Not while it is built or sold; the queued mission counts when there
	// is none (slot 97).
	building.CurrentMission = Mission::Construction;
	Check("power: under construction", !asked.IsPowerOnline());
	building.CurrentMission = Mission::Selling;
	Check("power: being sold", !asked.IsPowerOnline());
	building.CurrentMission = Mission::None;
	building.QueuedMission = Mission::Construction;
	Check("power: construction queued, no mission yet", !asked.IsPowerOnline());
	building.QueuedMission = Mission::Selling;
	Check("power: sale queued, no mission yet", !asked.IsPowerOnline());
	building.CurrentMission = Mission::Guard;
	Check("power: sale queued behind another mission", asked.IsPowerOnline());
	building.QueuedMission = Mission::None;

	Unsorted::CurrentFrame = savedFrame;
}

struct StunnedGun : FakeBuilding
{
	bool IsUnderEMP() const override { return true; }
};

void TestBuildingSetTarget()
{
	TheWorld();
	TechnoArrayGuard guard;
	static BuildingTypeClass type;
	static WeaponTypeClass cannon;
	static BulletTypeClass shell;
	cannon.Projectile = &shell;
	shell.AA = false;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;

	HouseClass owner; // a computer's
	FakeObject target(AbstractType::Bullet);
	FakeObject other(AbstractType::Bullet);
	Revive(target);
	Revive(other);

	auto Fresh = [&](FakeBuilding & gun) {
		gun.Type = &type;
		gun.Owner = &owner;
		Revive(gun);
		gun.HasPower = true;
		gun.CurrentMission = Mission::Guard;
		gun.QueuedMission = Mission::None;
		gun.Target = &other;
	};

	// Being sold, or without power: the target goes.
	{
		FakeBuilding gun;
		Fresh(gun);
		gun.CurrentMission = Mission::Selling;
		gun.BuildingClass::SetTarget(&target);
		Check("building target: none while it is sold", gun.Target == nullptr && gun.CloseEnoughAsked == 0);
		Fresh(gun);
		gun.HasPower = false;
		gun.BuildingClass::SetTarget(&target);
		Check("building target: none without power", gun.Target == nullptr && gun.CloseEnoughAsked == 0);
		Check("building target: the fake's recorder was not the one called", gun.TargetsSet == 0);
	}
	// No weapon: any target is taken, unasked.
	{
		FakeBuilding gun;
		Fresh(gun);
		type.Weapon[0].WeaponType = nullptr;
		gun.BuildingClass::SetTarget(&target);
		Check("building target: unarmed takes it", gun.Target == &target && gun.CloseEnoughAsked == 0);
		gun.BuildingClass::SetTarget(nullptr);
		Check("building target: cleared", gun.Target == nullptr && gun.CloseEnoughAsked == 0);
	}
	type.Weapon[0].WeaponType = &cannon;
	// An anti-air weapon: taken whatever the range.
	{
		FakeBuilding gun;
		Fresh(gun);
		shell.AA = true;
		gun.CloseEnough = false;
		gun.BuildingClass::SetTarget(&target);
		Check("building target: an AA weapon takes it", gun.Target == &target && gun.CloseEnoughAsked == 0);
		shell.AA = false;
	}
	// Another weapon: only in range (slot 235: weapon by slot 185, range
	// by slot 234).
	{
		FakeBuilding gun;
		Fresh(gun);
		gun.CloseEnough = true;
		gun.BuildingClass::SetTarget(&target);
		Check("building target: in range", gun.Target == &target);
		Check("building target: the range was asked about", gun.CloseEnoughAsked == 1
			&& gun.LastCloseEnoughTarget == &target && gun.LastCloseEnoughWeapon == 0);
		// A null target is not asked about.
		gun.BuildingClass::SetTarget(nullptr);
		Check("building target: a null target is not asked about", gun.Target == nullptr && gun.CloseEnoughAsked == 1);

		Fresh(gun);
		gun.CloseEnough = false;
		gun.BuildingClass::SetTarget(&target);
		Check("building target: out of range it has none", gun.Target == nullptr && gun.CloseEnoughAsked == 2);
		Check("building target: and stays as it is", gun.CurrentMission == Mission::Guard
			&& gun.QueuedMission == Mission::None);
	}
	// A deployed tank (TickTank) or artillery piece of a computer packs up
	// when its target is out of range.
	for (int which = 0; which < 2; ++which) {
		type.TickTank = which == 0;
		type.Artillary = which == 1;
		{
			FakeBuilding gun;
			Fresh(gun);
			gun.CloseEnough = false;
			gun.BuildingClass::SetTarget(&target);
			Check("building target: out of range, the computer sells", gun.Target == nullptr
				&& gun.CurrentMission == Mission::Selling && gun.QueuedMission == Mission::None);
		}
		{
			FakeBuilding gun;
			Fresh(gun);
			gun.CloseEnough = true;
			gun.BuildingClass::SetTarget(&target);
			Check("building target: in range it stays", gun.Target == &target && gun.CurrentMission == Mission::Guard);
		}
		{
			// A human's does not.
			HouseClass human;
			human.IsHumanPlayer = true;
			FakeBuilding gun;
			Fresh(gun);
			gun.Owner = &human;
			gun.CloseEnough = false;
			gun.BuildingClass::SetTarget(&target);
			Check("building target: a human's stays", gun.Target == nullptr && gun.CurrentMission == Mission::Guard
				&& gun.QueuedMission == Mission::None);
		}
		{
			// Nor one under EMP (slot 223; with the real slot 212 such a
			// building never gets this far).
			StunnedGun gun;
			Fresh(gun);
			gun.CloseEnough = false;
			gun.BuildingClass::SetTarget(&target);
			Check("building target: not under EMP", gun.Target == nullptr && gun.CurrentMission == Mission::Guard
				&& gun.QueuedMission == Mission::None);
		}
	}
	type.TickTank = false;
	type.Artillary = false;
	type.Weapon[0].WeaponType = nullptr;
	SessionClass::Instance.GameMode = savedMode;
}

void TestInfantry()
{
	TheWorld();
	TechnoArrayGuard guard;
	static InfantryTypeClass type;
	static BuildingTypeClass houseType;
	type.Deployer = false;
	type.DeployFire = false;
	type.Infiltrate = false;
	type.Agent = false;

	// Slot 341: a Deployer in one of the four deployed sequences.
	{
		FakeInfantry soldier;
		soldier.Type = &type;
		InfantryClass const & asked = soldier;
		bool none = true;
		for (int sequence = -1; sequence <= 41; ++sequence) {
			soldier.SequenceAnim = static_cast<Sequence>(sequence);
			none = none && !asked.IsDeployed();
		}
		Check("deployed: never when the type cannot deploy", none);
		type.Deployer = true;
		bool right = true;
		for (int sequence = -1; sequence <= 41; ++sequence) {
			soldier.SequenceAnim = static_cast<Sequence>(sequence);
			right = right && asked.IsDeployed() == (sequence >= 27 && sequence <= 30);
		}
		Check("deployed: Deploy, Deployed, DeployedFire, DeployedIdle", right);
		type.Deployer = false;
	}

	FakeObject target(AbstractType::Bullet);
	FakeObject other(AbstractType::Bullet);
	Revive(target);
	Revive(other);

	// A new target: stops firing, stands ready, forgets its path.
	{
		FakeInfantry soldier;
		soldier.Type = &type;
		Revive(soldier);
		soldier.IsFiring = true;
		soldier.unknown_bool_68E = true;
		soldier.PathDirections[0] = 5;
		soldier.InfantryClass::SetTarget(&target);
		Check("infantry target: taken", soldier.Target == &target);
		Check("infantry target: stops firing", !soldier.IsFiring);
		Check("infantry target: stands ready", soldier.AnimsPlayed == 1 && soldier.LastAnimPlayed == Sequence::Ready
			&& !soldier.LastAnimForced && !soldier.LastAnimRandomStart);
		Check("infantry target: the path is dropped", soldier.PathDirections[0] == -1);
		Check("infantry target: the flag at +0x68E is cleared", !soldier.unknown_bool_68E);
		Check("infantry target: the fake's recorder was not the one called", soldier.TargetsSet == 0
			&& soldier.DestinationsSet == 0);

		// The same target again: nothing is played, firing goes on; the
		// path and the flag go all the same.
		soldier.IsFiring = true;
		soldier.unknown_bool_68E = true;
		soldier.PathDirections[0] = 5;
		soldier.InfantryClass::SetTarget(&target);
		Check("infantry target: the same again", soldier.Target == &target && soldier.IsFiring
			&& soldier.AnimsPlayed == 1 && soldier.PathDirections[0] == -1 && !soldier.unknown_bool_68E);

		// Crawling: prone.
		soldier.Crawling = true;
		soldier.InfantryClass::SetTarget(&other);
		Check("infantry target: prone when crawling", soldier.Target == &other && soldier.AnimsPlayed == 2
			&& soldier.LastAnimPlayed == Sequence::Prone && !soldier.IsFiring);

		// Dead: nothing is played and firing is left alone.
		soldier.Health = 0;
		soldier.IsFiring = true;
		soldier.InfantryClass::SetTarget(nullptr);
		Check("infantry target: a dead one plays nothing", soldier.Target == nullptr && soldier.AnimsPlayed == 2
			&& soldier.IsFiring);
	}
	// The rocker link goes with a new target, at both ends.
	{
		FakeInfantry soldier;
		soldier.Type = &type;
		Revive(soldier);
		FakeFoot rocked(AbstractType::Unit);
		soldier.DirectRockerLinkedUnit = &rocked;
		rocked.DirectRockerLinkedUnit = &soldier;
		soldier.Target = &target;
		soldier.InfantryClass::SetTarget(&target);
		Check("infantry target: the same target keeps the rocker link", soldier.DirectRockerLinkedUnit == &rocked
			&& rocked.DirectRockerLinkedUnit == &soldier);
		soldier.InfantryClass::SetTarget(&other);
		Check("infantry target: a new one drops it at both ends", soldier.DirectRockerLinkedUnit == nullptr
			&& rocked.DirectRockerLinkedUnit == nullptr && soldier.Target == &other);
		// Dead: the link goes all the same.
		soldier.DirectRockerLinkedUnit = &rocked;
		rocked.DirectRockerLinkedUnit = &soldier;
		soldier.Health = 0;
		soldier.InfantryClass::SetTarget(nullptr);
		Check("infantry target: also for a dead one", soldier.DirectRockerLinkedUnit == nullptr
			&& rocked.DirectRockerLinkedUnit == nullptr);
	}
	// Deployed: the deployed sequence is played; without DeployFire the
	// target is not taken, and neither the path nor the flag is touched.
	for (int sequence = 27; sequence <= 30; ++sequence) {
		FakeInfantry soldier;
		soldier.Type = &type;
		Revive(soldier);
		soldier.SequenceAnim = static_cast<Sequence>(sequence);
		soldier.Crawling = true; // the deployed sequence comes first
		soldier.unknown_bool_68E = true;
		soldier.PathDirections[0] = 5;
		soldier.Target = &other;
		type.DeployFire = false;
		soldier.InfantryClass::SetTarget(&target);
		Check("infantry target: deployed, plays Deployed", soldier.AnimsPlayed == 1
			&& soldier.LastAnimPlayed == Sequence::Deployed);
		Check("infantry target: deployed without DeployFire keeps what it had", soldier.Target == &other
			&& soldier.PathDirections[0] == 5 && soldier.unknown_bool_68E);
		type.DeployFire = true;
		soldier.InfantryClass::SetTarget(&target);
		Check("infantry target: deployed with DeployFire takes it", soldier.Target == &target
			&& soldier.PathDirections[0] == -1 && !soldier.unknown_bool_68E && soldier.AnimsPlayed == 2);
		type.DeployFire = false;
	}
	// Undeploy (31) is not a deployed sequence.
	{
		FakeInfantry soldier;
		soldier.Type = &type;
		Revive(soldier);
		soldier.SequenceAnim = Sequence::Undeploy;
		soldier.InfantryClass::SetTarget(&target);
		Check("infantry target: undeploying takes it", soldier.Target == &target
			&& soldier.LastAnimPlayed == Sequence::Ready);
	}
	// An infiltrator with nowhere to go walks to a building it may enter:
	// an engineer to a Capturable one, an agent to a Spyable one.
	{
		FakeBuilding house;
		house.Type = &houseType;
		Revive(house);
		struct Case
		{
			bool Infiltrate;
			bool Agent;
			bool Capturable;
			bool Spyable;
			bool Goes;
		};
		Case const cases[] = {
			{true, false, true, false, true},
			{true, false, false, true, false},
			{true, false, true, true, true},
			{true, true, false, true, true},
			{true, true, true, false, false},
			{true, true, true, true, true},
			{true, false, false, false, false},
			{false, false, true, true, false},
			{false, true, true, true, false},
		};
		for (Case const & one : cases) {
			type.Infiltrate = one.Infiltrate;
			type.Agent = one.Agent;
			houseType.Capturable = one.Capturable;
			houseType.Spyable = one.Spyable;
			FakeInfantry soldier;
			soldier.Type = &type;
			Revive(soldier);
			soldier.unknown_bool_68E = true;
			soldier.InfantryClass::SetTarget(&house);
			Check("infiltrator: the building is the target", soldier.Target == &house && !soldier.unknown_bool_68E);
			Check("infiltrator: goes there or not", soldier.DestinationsSet == (one.Goes ? 1 : 0)
				&& (!one.Goes || soldier.LastDestinationSet == &house));
		}
		type.Infiltrate = true;
		type.Agent = false;
		houseType.Capturable = true;
		// Not when it is going somewhere already.
		{
			FakeInfantry soldier;
			soldier.Type = &type;
			Revive(soldier);
			soldier.Destination = &other;
			soldier.InfantryClass::SetTarget(&house);
			Check("infiltrator: already under way", soldier.Target == &house && soldier.DestinationsSet == 0);
		}
		// Not to something that is no building, and not to nothing.
		{
			FakeInfantry soldier;
			soldier.Type = &type;
			Revive(soldier);
			soldier.unknown_bool_68E = true;
			soldier.InfantryClass::SetTarget(&target);
			Check("infiltrator: not a building", soldier.Target == &target && soldier.DestinationsSet == 0
				&& !soldier.unknown_bool_68E);
			soldier.InfantryClass::SetTarget(nullptr);
			Check("infiltrator: no target", soldier.Target == nullptr && soldier.DestinationsSet == 0);
		}
		// A deployed one without DeployFire does not get that far.
		{
			FakeInfantry soldier;
			soldier.Type = &type;
			Revive(soldier);
			soldier.SequenceAnim = Sequence::Deployed;
			soldier.InfantryClass::SetTarget(&house);
			Check("infiltrator: deployed stays", soldier.Target == nullptr && soldier.DestinationsSet == 0);
		}
		type.Infiltrate = false;
		houseType.Capturable = false;
		houseType.Spyable = false;
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	TestFootStun();
	TestBuildingCrew();
	TestPowerOnline();
	TestBuildingSetTarget();
	TestInfantry();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures;
}
