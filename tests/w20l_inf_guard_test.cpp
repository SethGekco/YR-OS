// InfantryClass::Mission_Guard, Mission_AreaGuard, the deployer logic
// they share (Guard_Deployer) and ApproachTarget (wave 20b, lower range),
// run by their qualified names on the wave 10a world; FootClass's
// ApproachTarget (0x4D5690, converted in wave 21a) runs for real. Expected values by hand from the
// disassembly of 0x51F620, 0x51F640 and 0x521320: the delays are Rate x 900
// (Rate 0.5: 450, exact) plus the scenario draw read from a copy of the
// generator, the sequence frames are the type's CountFrames, and the cell
// comparisons divide toward zero and compare shorts (0x522340 and the
// deploy step's copy 0x522550 by hand likewise).
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "mission/missioncontrolclass.h"
#include "radsite/radsiteclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <cstring>
#include <string>

using namespace W12n;

namespace {

World * world = nullptr;
HouseClass * me = nullptr;    // the player, a human
HouseClass * enemy = nullptr; // a computer house
HouseClass * houses[2] = {};

// A locomotor whose motion the test sets; Stop_Moving counts.
struct Legs : FakeLocomotion
{
	bool OPENYR_SYSTEM_CALL Is_Moving() override { return Moving; }
	void OPENYR_SYSTEM_CALL Stop_Moving() override { ++Stops; }
	bool Moving = false;
	int Stops = 0;
};

// A soldier whose sequence, look-around, targeting, fire error, firing
// and weapons the test reads or scripts. SetTarget really sets Target.
struct Soldier : FakeInfantry
{
	bool PlayAnim(Sequence index, bool force, bool randomStartFrame) override
	{
		Anims += std::to_string(static_cast<int>(index)) + (force ? "f" : "") + (randomStartFrame ? "r" : "") + ";";
		return true;
	}
	void vt_entry_428() override { ++LookArounds; }
	void SetTarget(AbstractClass * target) override
	{
		Targets += target == nullptr ? std::string("0;") : std::string("t;");
		Target = target;
	}
	int GetFireError(AbstractClass * target, int weaponIndex, bool checkRange) override
	{
		++ErrorsAsked;
		ErrorTarget = target;
		ErrorWeapon = weaponIndex;
		ErrorRange = checkRange;
		return Error;
	}
	BulletClass * Fire(AbstractClass * target, int weaponIndex) override
	{
		++Fired;
		FiredAt = target;
		FiredWeapon = weaponIndex;
		return nullptr;
	}
	WeaponStruct * GetWeapon(int index) override
	{
		WeaponsAsked += std::to_string(index) + ";";
		return &Weapons[index & 1];
	}
	HouseClass * GetOwningHouse() const override { return Owning != nullptr ? Owning : Owner; }

	std::string Anims;
	std::string Targets;
	std::string WeaponsAsked;
	int LookArounds = 0;
	int Error = 0;
	int ErrorsAsked = 0;
	AbstractClass * ErrorTarget = nullptr;
	int ErrorWeapon = -1;
	bool ErrorRange = false;
	int Fired = 0;
	AbstractClass * FiredAt = nullptr;
	int FiredWeapon = -1;
	WeaponStruct Weapons[2] = {};
	HouseClass * Owning = nullptr;
};

struct Mark : FakeInfantry
{
};

WeaponTypeClass * radWeapon = nullptr;
RadSiteClass * site = nullptr;

bool Same(Randomizer const & left, Randomizer const & right)
{
	return left.Next1 == right.Next1 && left.Next2 == right.Next2
		&& std::memcmp(left.Table, right.Table, sizeof left.Table) == 0;
}

void Fresh()
{
	world->Reset();
	HouseClass::CurrentPlayer = me;
	me->IsHumanPlayer = true;
	enemy->IsHumanPlayer = false;
	enemy->AIDifficulty = 1;
	SessionClass::Instance.GameMode = 0;
	MissionControlClass::Array[static_cast<int>(Mission::Guard)].Rate = 0.5;
	MissionControlClass::Array[static_cast<int>(Mission::Area_Guard)].Rate = 0.5;
	Unsorted::CurrentFrame = 1000;
	ScenarioClass::Instance->Random = Randomizer(77u);
	site->RadLevel = 100;
	site->RadDuration = 10;
	site->RadTimeLeft = 10; // GetRadLevel: 10 x 100 / 10 = 100
	radWeapon->RadLevel = 303;
}

// A soldier at cell (3, 7) of the given owner, guarding since frame 0.
Soldier * Trooper(HouseClass * owner)
{
	Soldier * const soldier = new Soldier; // never deleted
	InfantryTypeClass * const type = new InfantryTypeClass; // never deleted
	type->Sequence = new SequenceStruct; // never deleted
	type->Sequence->Sequences[static_cast<int>(Sequence::Deploy)].CountFrames = 11;
	type->Sequence->Sequences[static_cast<int>(Sequence::DeployedFire)].CountFrames = 13;
	type->Sequence->Sequences[static_cast<int>(Sequence::Undeploy)].CountFrames = 17;
	type->Strength = 100;
	type->UndeployDelay = -1;
	soldier->Type = type;
	soldier->Owner = owner;
	soldier->Location = CoordStruct{3 * 256 + 100, 7 * 256 + 20, 0};
	soldier->CurrentMission = Mission::Guard;
	soldier->CurrentMissionStartTime = 0;
	soldier->Weapons[1].WeaponType = radWeapon;
	return soldier;
}

int Rate(int low, int high)
{
	Randomizer twin = ScenarioClass::Instance->Random;
	return 450 + twin.RandomRanged(low, high);
}

Randomizer After(int low, int high)
{
	Randomizer twin = ScenarioClass::Instance->Random;
	twin.RandomRanged(low, high);
	return twin;
}

void TestDeployedUndeploy()
{
	Fresh();
	Soldier * const soldier = Trooper(me);
	soldier->SequenceAnim = Sequence::DeployedIdle;
	soldier->Type->UndeployDelay = 0;
	Randomizer const before = ScenarioClass::Instance->Random;
	// VERIFIES 0x521320
	CheckIs("deployed, UndeployDelay 0: the Undeploy frames", soldier->InfantryClass::Guard_Deployer(), 17);
	Check("deployed, UndeployDelay 0: Undeploy, not forced, no draw",
		soldier->Anims == "31;" && Same(before, ScenarioClass::Instance->Random));

	for (Sequence playing : {Sequence::Deploy, Sequence::Deployed, Sequence::DeployedFire}) {
		soldier->SequenceAnim = playing;
		soldier->Anims.clear();
		// VERIFIES 0x521320
		Check("each deployed sequence undeploys",
			soldier->InfantryClass::Guard_Deployer() == 17 && soldier->Anims == "31;");
	}

	// A human's soldier too: the owner is not asked while deployed.
	soldier->SequenceAnim = Sequence::Deployed;
	soldier->Type->UndeployDelay = -1;
	soldier->Anims.clear();
	// VERIFIES 0x521320
	CheckIs("deployed, no UndeployDelay, not DeployFire: -1", soldier->InfantryClass::Guard_Deployer(), -1);
	Check("deployed, not DeployFire: nothing played", soldier->Anims.empty() && soldier->LookArounds == 0);
}

void TestDeployedLookAround()
{
	Fresh();
	Soldier * const soldier = Trooper(me);
	soldier->SequenceAnim = Sequence::Deployed;
	soldier->Type->DeployFire = true;
	int const expected = Rate(0, 2);
	Randomizer const after = After(0, 2);
	// VERIFIES 0x521320
	CheckIs("deployed DeployFire, not immune: Rate x 900 plus 0 to 2", soldier->InfantryClass::Guard_Deployer(), expected);
	Check("deployed DeployFire, not immune: looked around once, the draw made",
		soldier->LookArounds == 1 && Same(after, ScenarioClass::Instance->Random) && soldier->Anims.empty()
			&& soldier->Targets.empty() && soldier->WeaponsAsked.empty());
}

void TestDeployedRadiation()
{
	CellClass & cell = world->At(3, 7);
	// No site: fires at its own cell.
	{
		Fresh();
		Soldier * const soldier = Trooper(me);
		soldier->SequenceAnim = Sequence::DeployedIdle;
		soldier->Type->DeployFire = true;
		soldier->Type->ImmuneToRadiation = true;
		cell.RadSite = nullptr;
		Randomizer const before = ScenarioClass::Instance->Random;
		// VERIFIES 0x521320
		CheckIs("immune, no site: the DeployedFire frames", soldier->InfantryClass::Guard_Deployer(), 13);
		Check("immune, no site: the own cell targeted, asked (weapon 1, in range), fired, target dropped",
			soldier->Targets == "t;0;" && soldier->ErrorsAsked == 1 && soldier->ErrorTarget == &cell
				&& soldier->ErrorWeapon == 1 && soldier->ErrorRange && soldier->Fired == 1 && soldier->FiredAt == &cell
				&& soldier->FiredWeapon == 1 && soldier->Target == nullptr);
		Check("immune, no site: DeployedFire played, not forced; weapon 1 read; no draw",
			soldier->Anims == "29;" && soldier->WeaponsAsked == "1;" && Same(before, ScenarioClass::Instance->Random)
				&& soldier->LookArounds == 0);
	}
	// A site below a third of RadLevel 303 (101): fires.
	{
		Fresh();
		Soldier * const soldier = Trooper(me);
		soldier->SequenceAnim = Sequence::Deployed;
		soldier->Type->DeployFire = true;
		soldier->Type->ImmuneToRadiation = true;
		cell.RadSite = site;
		// VERIFIES 0x521320
		CheckIs("site 100 < 303 / 3: fires", soldier->InfantryClass::Guard_Deployer(), 13);
		Check("site 100 < 101: fired once", soldier->Fired == 1 && soldier->Anims == "29;");
	}
	// RadLevel 302: a third is 100 (toward zero); 100 is not below it.
	{
		Fresh();
		radWeapon->RadLevel = 302;
		Soldier * const soldier = Trooper(me);
		soldier->SequenceAnim = Sequence::Deployed;
		soldier->Type->DeployFire = true;
		soldier->Type->ImmuneToRadiation = true;
		cell.RadSite = site;
		int const expected = Rate(10, 20);
		Randomizer const after = After(10, 20);
		// VERIFIES 0x521320
		CheckIs("site 100, 302 / 3 = 100: Rate x 900 plus 10 to 20", soldier->InfantryClass::Guard_Deployer(), expected);
		Check("site 100, 302 / 3: no target set, nothing fired, the draw made",
			soldier->Targets.empty() && soldier->Fired == 0 && soldier->ErrorsAsked == 0 && soldier->Anims.empty()
				&& Same(after, ScenarioClass::Instance->Random));
	}
	// A fire error: the target is set and dropped, nothing fires.
	{
		Fresh();
		Soldier * const soldier = Trooper(me);
		soldier->SequenceAnim = Sequence::Deployed;
		soldier->Type->DeployFire = true;
		soldier->Type->ImmuneToRadiation = true;
		soldier->Error = 5;
		cell.RadSite = nullptr;
		int const expected = Rate(10, 20);
		// VERIFIES 0x521320
		CheckIs("fire error: Rate x 900 plus 10 to 20", soldier->InfantryClass::Guard_Deployer(), expected);
		Check("fire error: set, asked, dropped; nothing fired or played",
			soldier->Targets == "t;0;" && soldier->ErrorsAsked == 1 && soldier->Fired == 0 && soldier->Anims.empty());
	}
	cell.RadSite = nullptr;
}

// A computer player's Deployer: the conditions one at a time.
Soldier * AutoDeployer(Legs * legs)
{
	Soldier * const soldier = Trooper(enemy);
	soldier->SequenceAnim = Sequence::Ready;
	soldier->Type->Deployer = true;
	soldier->Type->DeployFire = true;
	soldier->Locomotor = legs;
	return soldier;
}

void TestAutoDeploy()
{
	Legs * const legs = new Legs; // never deleted
	// Rules: hard 5000, normal 900, easy 7000; the house is normal.
	world->Rules.AIAutoDeployFrameDelay.Items[0] = 5000;
	world->Rules.AIAutoDeployFrameDelay.Items[1] = 900;
	world->Rules.AIAutoDeployFrameDelay.Items[2] = 7000;

	Fresh();
	Soldier * const soldier = AutoDeployer(legs);
	soldier->CurrentMissionStartTime = 99; // 900 + 99 < 1000
	// VERIFIES 0x521320
	CheckIs("standing, delay passed: the Deploy frames", soldier->InfantryClass::Guard_Deployer(), 11);
	Check("standing: Deploy played, not forced; nothing stopped", soldier->Anims == "27;" && legs->Stops == 0
		&& !soldier->unknown_bool_6E4);

	soldier->Anims.clear();
	soldier->CurrentMissionStartTime = 100; // 900 + 100 = 1000, not below the frame
	// VERIFIES 0x521320
	CheckIs("delay + start equal to the frame: -1", soldier->InfantryClass::Guard_Deployer(), -1);
	enemy->AIDifficulty = 0; // 5000
	soldier->CurrentMissionStartTime = 0;
	// VERIFIES 0x521320
	CheckIs("the hard list entry (5000): -1", soldier->InfantryClass::Guard_Deployer(), -1);
	enemy->AIDifficulty = 1;
	Check("nothing played while waiting", soldier->Anims.empty());

	// Moving: stopped, the flag set, Rate x 900 plus 0 to 2.
	legs->Moving = true;
	int const expected = Rate(0, 2);
	Randomizer const after = After(0, 2);
	// VERIFIES 0x521320
	CheckIs("moving: Rate x 900 plus 0 to 2", soldier->InfantryClass::Guard_Deployer(), expected);
	Check("moving: stopped once, unknown_bool_6E4 set, nothing played, the draw made",
		legs->Stops == 1 && soldier->unknown_bool_6E4 && soldier->Anims.empty() && Same(after, ScenarioClass::Instance->Random));

	// The deploy step by itself (the executable's out-of-line copy, 0x522550,
	// which Guard_Deployer and ApproachTarget run in line): moving, then
	// standing.
	soldier->unknown_bool_6E4 = false;
	int const again = Rate(0, 2);
	Randomizer const later = After(0, 2);
	// VERIFIES 0x522550
	CheckIs("deploy step, moving: Rate x 900 plus 0 to 2", soldier->InfantryClass::Begin_Deploy(), again);
	Check("deploy step, moving: stopped, the flag set, the draw made", legs->Stops == 2 && soldier->unknown_bool_6E4
		&& soldier->Anims.empty() && Same(later, ScenarioClass::Instance->Random));
	legs->Moving = false;
	// VERIFIES 0x522550
	CheckIs("deploy step, standing: the Deploy frames", soldier->InfantryClass::Begin_Deploy(), 11);
	Check("deploy step, standing: Deploy played, nothing stopped", soldier->Anims == "27;" && legs->Stops == 2);
	soldier->Anims.clear();
	soldier->unknown_bool_6E4 = true;

	// Each condition that stops it.
	struct Case
	{
		char const * label;
		void (*set)(Soldier *);
	};
	static Mark target;
	Case const cases[] = {
		{"a human's: -1", [](Soldier * s) { s->Owner = me; }},
		{"slot 15 answers a human's (Owner the computer's): -1", [](Soldier * s) { s->Owning = me; }},
		{"not a Deployer: -1", [](Soldier * s) { s->Type->Deployer = false; }},
		{"not DeployFire: -1", [](Soldier * s) { s->Type->DeployFire = false; }},
		{"UndeployDelay 0: -1", [](Soldier * s) { s->Type->UndeployDelay = 0; }},
		{"a destination: -1", [](Soldier * s) { s->Destination = &target; }},
		{"ImmuneToRadiation: -1", [](Soldier * s) { s->Type->ImmuneToRadiation = true; }},
		{"an archive target in another cell: -1", [](Soldier * s) {
			 target.Location = CoordStruct{4 * 256, 7 * 256, 0};
			 s->ArchiveTarget = &target;
		 }},
	};
	for (Case const & one : cases) {
		Soldier * const s = AutoDeployer(legs);
		one.set(s);
		// VERIFIES 0x521320
		Check(one.label, s->InfantryClass::Guard_Deployer() == -1 && s->Anims.empty());
	}

	// The archive target's cell is compared after a division toward zero,
	// as shorts: -10 and 200 are both cell 0; 0x10005 is cell 5.
	{
		Soldier * const s = AutoDeployer(legs);
		s->Location = CoordStruct{-10, 7 * 256, 0};
		target.Location = CoordStruct{200, 7 * 256 + 255, 0};
		s->ArchiveTarget = &target;
		// VERIFIES 0x521320
		CheckIs("archive target: -10 and 200 share cell 0 (toward zero)", s->InfantryClass::Guard_Deployer(), 11);
		Soldier * const t = AutoDeployer(legs);
		t->Location = CoordStruct{5 * 256 + 3, 7 * 256, 0};
		target.Location = CoordStruct{0x10005 * 256, 7 * 256, 0};
		t->ArchiveTarget = &target;
		// VERIFIES 0x521320
		CheckIs("archive target: cell 0x10005 compares as 5", t->InfantryClass::Guard_Deployer(), 11);
	}

	// No locomotor: E_POINTER in the executable; FIX InfantryNullLocomotor
	// counts the soldier as standing.
	if constexpr (Fixes::Enabled) {
		Soldier * const s = AutoDeployer(nullptr);
		CheckIs("no locomotor: Deploy (fix)", s->InfantryClass::Guard_Deployer(), 11);
	}
}

// The missions: the deployer's delay, else FootClass's body.
void TestMissions()
{
	Fresh();
	Soldier * const deployed = Trooper(me);
	deployed->SequenceAnim = Sequence::Deployed;
	deployed->Type->UndeployDelay = 3;
	// VERIFIES 0x51F620
	CheckIs("Mission_Guard: the deployer's delay", deployed->InfantryClass::Mission_Guard(), 17);
	deployed->Anims.clear();
	deployed->CurrentMission = Mission::Area_Guard;
	// VERIFIES 0x51F640
	CheckIs("Mission_AreaGuard: the deployer's delay", deployed->InfantryClass::Mission_AreaGuard(), 17);
	Check("both played Undeploy", deployed->Anims == "31;");

	// Nothing to deploy: FootClass's bodies, compared with a direct call
	// from the same generator.
	Soldier * const plain = Trooper(me);
	plain->Weapons[1].WeaponType = nullptr; // FootClass's body reads its warhead
	Randomizer const before = ScenarioClass::Instance->Random;
	int const idles = plain->IdleActionUpdates;
	int const guard = plain->InfantryClass::Mission_Guard();
	Randomizer const afterGuard = ScenarioClass::Instance->Random;
	ScenarioClass::Instance->Random = before;
	int const footGuard = plain->FootClass::Mission_Guard();
	// VERIFIES 0x51F620
	Check("Mission_Guard: -1 from the deployer, FootClass's body",
		guard == footGuard && guard >= 450 && guard <= 452 && Same(afterGuard, ScenarioClass::Instance->Random)
			&& plain->IdleActionUpdates == idles + 2);

	// AreaGuard: a soldier linked to a bunker takes FootClass's first
	// answer, Guard queued and 1.
	static Mark bunker;
	plain->CurrentMission = Mission::Area_Guard;
	plain->BunkerLinkedItem = &bunker;
	plain->QueuedMission = Mission::None;
	// VERIFIES 0x51F640
	CheckIs("Mission_AreaGuard: -1 from the deployer, FootClass's body (1)", plain->InfantryClass::Mission_AreaGuard(), 1);
	Check("Mission_AreaGuard: FootClass's Guard queued (or started), nothing played",
		(plain->QueuedMission == Mission::Guard || plain->CurrentMission == Mission::Guard) && plain->Anims.empty());
	plain->BunkerLinkedItem = nullptr;
}


// ApproachTarget: FootClass's body for a soldier not deployed, else the
// deployer's checks.
void TestApproach()
{
	Fresh();
	static Mark target;

	Soldier * const soldier = Trooper(enemy);
	// VERIFIES 0x522340
	Check("no target: null, FootClass's body not asked", soldier->InfantryClass::ApproachTarget(true) == nullptr
		&& soldier->CloseEnoughAsked == 0 && soldier->DestinationsSet == 0);
	soldier->Target = &target;
	soldier->SequenceAnim = Sequence::Ready;
	// FootClass's body, asked with false (it acts): a soldier out of reach
	// on a Sticky mission drops its target and destination.
	soldier->CurrentMission = Mission::Sticky;
	soldier->CloseEnough = false;
	// VERIFIES 0x522340
	Check("not deployed: FootClass's answer, asked with false (it acts)", soldier->InfantryClass::ApproachTarget(true) == nullptr
		&& soldier->CloseEnoughAsked == 1 && soldier->Targets == "0;" && soldier->Target == nullptr
		&& soldier->DestinationsSet == 1 && soldier->LastDestinationSet == nullptr);
	soldier->Target = &target;
	soldier->CurrentMission = Mission::Guard;
	soldier->CloseEnoughAsked = 0;
	soldier->WeaponsAsked.clear();
	soldier->Targets.clear();
	int const calls = soldier->DestinationsSet; // FootClass's body sets one; not asked again below

	// Deployed: the deployer's checks; FootClass's body is not asked again.
	soldier->SequenceAnim = Sequence::Deployed;
	soldier->Type->Deployer = true;
	soldier->Type->DeployFire = true;
	soldier->Type->DeployFireWeapon = 1;
	soldier->CloseEnough = false;
	// VERIFIES 0x522340
	Check("deployed, out of reach: Undeploy (not forced), null", soldier->InfantryClass::ApproachTarget(false) == nullptr
		&& soldier->Anims == "31;" && soldier->CloseEnoughAsked == 1 && soldier->LastCloseEnoughTarget == &target
		&& soldier->LastCloseEnoughWeapon == 1 && soldier->WeaponsAsked == "1;" && soldier->DestinationsSet == calls);
	soldier->Anims.clear();
	// VERIFIES 0x522340
	Check("deployed, out of reach, asked with true: stays", soldier->InfantryClass::ApproachTarget(true) == nullptr
		&& soldier->Anims.empty());
	soldier->CloseEnough = true;
	// VERIFIES 0x522340
	Check("deployed, in reach: stays", soldier->InfantryClass::ApproachTarget(false) == nullptr && soldier->Anims.empty());
	soldier->CloseEnough = false;

	struct Case
	{
		char const * label;
		void (*set)(Soldier *);
		void (*undo)(Soldier *);
	};
	Case const cases[] = {
		{"deployed, a human's (slot 15): null", [](Soldier * s) { s->Owning = me; }, [](Soldier * s) { s->Owning = nullptr; }},
		{"deployed, not a Deployer: null", [](Soldier * s) { s->Type->Deployer = false; },
			[](Soldier * s) { s->Type->Deployer = true; }},
		{"deployed, not DeployFire: null", [](Soldier * s) { s->Type->DeployFire = false; },
			[](Soldier * s) { s->Type->DeployFire = true; }},
		{"deployed, no deploy weapon: null", [](Soldier * s) { s->Weapons[1].WeaponType = nullptr; },
			[](Soldier * s) { s->Weapons[1].WeaponType = radWeapon; }},
		{"deployed, an AreaFire deploy weapon: null", [](Soldier *) { radWeapon->AreaFire = true; },
			[](Soldier *) { radWeapon->AreaFire = false; }},
	};
	for (Case const & one : cases) {
		one.set(soldier);
		soldier->Anims.clear();
		// VERIFIES 0x522340
		Check(one.label, soldier->InfantryClass::ApproachTarget(false) == nullptr && soldier->Anims.empty() && soldier->DestinationsSet == calls);
		one.undo(soldier);
	}
}

} // namespace

int main()
{
	RulesToTheEnd();
	world = new World;
	me = new HouseClass;    // never deleted
	enemy = new HouseClass; // never deleted
	me->ArrayIndex = 0;
	enemy->ArrayIndex = 1;
	me->Type = new HouseTypeClass;    // never deleted
	enemy->Type = new HouseTypeClass; // never deleted
	houses[0] = me;
	houses[1] = enemy;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 2;
	for (int difficulty = 0; difficulty < 3; ++difficulty) {
		world->Rules.AIAutoDeployFrameDelay.AddItem(0);
	}
	radWeapon = new WeaponTypeClass; // never deleted
	site = new RadSiteClass();       // never deleted

	TestDeployedUndeploy();
	TestDeployedLookAround();
	TestDeployedRadiation();
	TestAutoDeploy();
	TestMissions();
	TestApproach();

	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
