// TeamTypeClass::SuggestedTeams (wave 18b): the AI's next team types for a
// house. Expected values by hand from the disassembly. The AI triggers'
// conditions are the real ConditionMet (0x41E720) on triggers that pass
// everything but the base-defense rule: a skirmish (GameMode 5), the
// owner on normal (AIDifficulty 1), every house, side and tech level,
// condition kind -1, task forces without entries and no Max. The rules'
// UseMinDefenseRule is off. The scenario's generator is seeded; the
// expected picks come from a copy of it that draws what the function
// draws: Random(1, 100), then Random(1, total weight).
// VERIFIES 0x6F0AB0
#include "aitrigger/aitriggertypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "rules/rulesclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "team/taskforceclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

HouseClass * owner = nullptr;
HouseClass * enemy = nullptr;
TaskForceClass * force = nullptr;

TeamTypeClass * NewType(bool baseDefense)
{
	TeamTypeClass * const type = new TeamTypeClass; // kept to the end
	type->TaskForce = force;
	type->Max = -1;
	type->IsBaseDefense = baseDefense;
	return type;
}

AITriggerTypeClass * NewTrigger(TeamTypeClass * first, TeamTypeClass * second, double weight)
{
	AITriggerTypeClass * const trigger = new AITriggerTypeClass; // kept to the end
	trigger->Team1 = first;
	trigger->Team2 = second;
	trigger->Weight_Current = weight;
	trigger->IsEnabled = true;
	trigger->IsForSkirmish = true;
	trigger->Enabled_Normal = true;
	trigger->OwnerHouseType = 2; // every house
	trigger->SideIndex = 0;
	trigger->TechLevel = 0;
	trigger->ConditionType = -1;
	trigger->IsGlobal = 0;
	return trigger;
}

void UseTriggers(std::initializer_list<AITriggerTypeClass *> triggers)
{
	AITriggerTypeClass::Array.Clear();
	for (AITriggerTypeClass * trigger : triggers) {
		AITriggerTypeClass::Array.AddItem(trigger);
	}
}

TeamClass * NewTeam(TeamTypeClass * type, HouseClass * house, int frame)
{
	TeamClass * const team = new TeamClass; // the loading path: listed here
	team->Type = type;
	team->Owner = house;
	team->CreationFrame = frame;
	TeamClass::Array.AddItem(team);
	return team;
}

bool Listed(TeamClass const * team)
{
	for (int i = 0; i < TeamClass::Array.Count; ++i) {
		if (TeamClass::Array.Items[i] == team) {
			return true;
		}
	}
	return false;
}

// What the function will pick: the copy draws the gate's number, then the
// pick's.
unsigned Pick(unsigned total)
{
	Randomizer copy = ScenarioClass::Instance->Random;
	copy.RandomRanged(1, 100);
	return static_cast<unsigned>(copy.RandomRanged(1, static_cast<int>(total)));
}

bool SameRandom(Randomizer const & left, Randomizer const & right)
{
	return left.Next1 == right.Next1 && left.Next2 == right.Next2
		&& std::memcmp(left.Table, right.Table, sizeof left.Table) == 0;
}

// A list holding one stale entry, to show it is replaced.
DynamicVectorClass<TeamTypeClass *> Stale(TeamTypeClass * entry)
{
	DynamicVectorClass<TeamTypeClass *> list;
	list.CapacityIncrement = 3;
	list.AddItem(entry);
	return list;
}

bool Is(DynamicVectorClass<TeamTypeClass *> const & list, std::initializer_list<TeamTypeClass *> expected)
{
	if (list.Count != static_cast<int>(expected.size())) {
		return false;
	}
	int i = 0;
	for (TeamTypeClass * type : expected) {
		if (list.Items[i++] != type) {
			return false;
		}
	}
	return true;
}

void SetCaps(int teams, int defensive)
{
	RulesClass::Instance->TotalAITeamCap.Items[1] = teams;
	RulesClass::Instance->MaximumAIDefensiveTeams.Items[1] = defensive;
}

// The gate: Random(1, 100) within RatioAITriggerTeam and the AI triggers
// active.
void TestGate()
{
	TeamTypeClass * const first = NewType(false);
	TeamTypeClass * const stale = NewType(false);
	UseTriggers({NewTrigger(first, nullptr, 50.0)});
	SetCaps(10, 10);

	owner->RatioAITriggerTeam = 0;
	owner->AITriggersActive = true;
	DynamicVectorClass<TeamTypeClass *> list = Stale(stale);
	Randomizer expected = ScenarioClass::Instance->Random;
	expected.RandomRanged(1, 100);
	TeamTypeClass::SuggestedTeams(&list, owner, false);
	Check("gate, ratio 0: an empty list", list.Count == 0 && list.CapacityIncrement == 10 && !first->Autocreate);
	Check("gate, ratio 0: one number drawn", SameRandom(ScenarioClass::Instance->Random, expected));

	owner->RatioAITriggerTeam = 100;
	owner->AITriggersActive = false;
	list = Stale(stale);
	TeamTypeClass::SuggestedTeams(&list, owner, true);
	Check("gate, triggers inactive: an empty list", list.Count == 0 && !first->Autocreate);
	owner->AITriggersActive = true;
}

// One trigger met: its two team types, marked Autocreate.
void TestOne()
{
	TeamTypeClass * const first = NewType(false);
	TeamTypeClass * const second = NewType(false);
	UseTriggers({NewTrigger(first, second, 50.0)});
	SetCaps(10, 10);
	DynamicVectorClass<TeamTypeClass *> list = Stale(NewType(false));
	Randomizer expected = ScenarioClass::Instance->Random;
	expected.RandomRanged(1, 100);
	expected.RandomRanged(1, 50);
	TeamTypeClass::SuggestedTeams(&list, owner, false);
	Check("one: both team types", Is(list, {first, second}) && list.CapacityIncrement == 10);
	Check("one: marked Autocreate", first->Autocreate && second->Autocreate);
	Check("one: two numbers drawn", SameRandom(ScenarioClass::Instance->Random, expected));
}

// The enemy: the house's EnemyHouseIndex in HouseClass::Array; without
// one only base-defense triggers are met.
void TestEnemy()
{
	TeamTypeClass * const attack = NewType(false);
	TeamTypeClass * const defend = NewType(true);
	UseTriggers({NewTrigger(attack, nullptr, 50.0), NewTrigger(defend, nullptr, 50.0)});
	SetCaps(10, 10);
	owner->EnemyHouseIndex = -1;
	for (int i = 0; i < 10; ++i) {
		DynamicVectorClass<TeamTypeClass *> list;
		TeamTypeClass::SuggestedTeams(&list, owner, false);
		Check("no enemy: the base defense", Is(list, {defend}));
	}
	owner->EnemyHouseIndex = 1;
	bool sawAttack = false;
	for (int i = 0; i < 20; ++i) {
		unsigned const pick = Pick(100);
		DynamicVectorClass<TeamTypeClass *> list;
		TeamTypeClass::SuggestedTeams(&list, owner, false);
		Check("enemy: both met, by weight", Is(list, {pick <= 50 ? attack : defend}));
		sawAttack = sawAttack || pick <= 50;
	}
	Check("enemy: the attack picked at least once", sawAttack);
}

// The weights are truncated (_ftol); the running sum reaching the pick
// chooses.
void TestWeights()
{
	TeamTypeClass * const light = NewType(false);
	TeamTypeClass * const heavy = NewType(false);
	UseTriggers({NewTrigger(light, nullptr, 30.9), NewTrigger(heavy, nullptr, 70.2)});
	SetCaps(10, 10);
	int lights = 0;
	int heavies = 0;
	for (int i = 0; i < 40; ++i) {
		unsigned const pick = Pick(100);
		DynamicVectorClass<TeamTypeClass *> list;
		TeamTypeClass::SuggestedTeams(&list, owner, false);
		Check("weights: 30 and 70", Is(list, {pick <= 30 ? light : heavy}));
		(pick <= 30 ? lights : heavies) += 1;
	}
	Check("weights: both picked", lights > 0 && heavies > 0);
}

// A weight of 5000: from the first one on, only those of 5000 count.
void TestUrgent()
{
	TeamTypeClass * const before = NewType(false);
	TeamTypeClass * const first = NewType(false);
	TeamTypeClass * const second = NewType(false);
	TeamTypeClass * const after = NewType(false);
	UseTriggers({NewTrigger(before, nullptr, 70.0), NewTrigger(first, nullptr, 5000.7), NewTrigger(second, nullptr, 5000.0),
		NewTrigger(after, nullptr, 20.0)});
	SetCaps(10, 10);
	int firsts = 0;
	int seconds = 0;
	for (int i = 0; i < 30; ++i) {
		unsigned const pick = Pick(10000);
		DynamicVectorClass<TeamTypeClass *> list;
		TeamTypeClass::SuggestedTeams(&list, owner, false);
		Check("urgent: only the 5000s", Is(list, {pick <= 5000 ? first : second}));
		(pick <= 5000 ? firsts : seconds) += 1;
	}
	Check("urgent: both picked", firsts > 0 && seconds > 0);
}

// The team cap for the difficulty and the base defense.
void TestCaps()
{
	TeamTypeClass * const plain = NewType(false);
	TeamTypeClass * const guard = NewType(true);
	TeamTypeClass * const attack = NewType(false);
	TeamTypeClass * const defend = NewType(true);
	UseTriggers({NewTrigger(attack, nullptr, 50.0), NewTrigger(defend, nullptr, 5000.0)});

	// At the cap without half on base defense: nothing, nothing deleted.
	SetCaps(2, 1);
	TeamClass * const one = NewTeam(plain, owner, 1);
	TeamClass * const two = NewTeam(plain, owner, 2);
	TeamClass * const theirs = NewTeam(guard, enemy, 0);
	Randomizer expected = ScenarioClass::Instance->Random;
	expected.RandomRanged(1, 100);
	DynamicVectorClass<TeamTypeClass *> list;
	TeamTypeClass::SuggestedTeams(&list, owner, false);
	Check("cap: nothing", list.Count == 0 && Listed(one) && Listed(two) && Listed(theirs));
	Check("cap: one number drawn", SameRandom(ScenarioClass::Instance->Random, expected));
	delete two;

	// At the cap (3) with half on base defense: the oldest of the house's
	// base-defense teams deleted (not the enemy's older one), then a pick
	// told the defense is enough: the base-defense trigger is not met.
	SetCaps(3, 10);
	TeamClass * const younger = NewTeam(guard, owner, 10);
	TeamClass * const older = NewTeam(guard, owner, 5);
	int const count = TeamClass::Array.Count;
	TeamTypeClass::SuggestedTeams(&list, owner, false);
	Check("cap, defended: the oldest deleted", !Listed(older) && Listed(younger) && Listed(one) && Listed(theirs)
		&& TeamClass::Array.Count == count - 1);
	Check("cap, defended: below the cap, defense enough", Is(list, {attack}));
	// Of equal creation frames the first listed goes.
	delete younger;
	TeamClass * const sameFirst = NewTeam(guard, owner, 7);
	TeamClass * const sameSecond = NewTeam(guard, owner, 7);
	TeamTypeClass::SuggestedTeams(&list, owner, false);
	Check("cap, defended: the first of equal frames", !Listed(sameFirst) && Listed(sameSecond) && Is(list, {attack}));

	// Below the cap: more base-defense teams than the maximum tell the
	// triggers the defense is enough; otherwise the 5000 base defense.
	TeamClass * const third = NewTeam(guard, owner, 8);
	SetCaps(10, 1);
	TeamTypeClass::SuggestedTeams(&list, owner, false);
	Check("below the cap, 2 defending of 1: enough", Is(list, {attack}) && Listed(sameSecond) && Listed(third));
	SetCaps(10, 2);
	TeamTypeClass::SuggestedTeams(&list, owner, false);
	Check("below the cap, 2 defending of 2: not enough", Is(list, {defend}) && Listed(sameSecond) && Listed(third));
	delete one;
	delete sameSecond;
	delete third;
	delete theirs;
}

// A team of a listed type that is reforming or standing: none at all.
void TestRunning()
{
	TeamTypeClass * const first = NewType(false);
	TeamTypeClass * const second = NewType(false);
	UseTriggers({NewTrigger(first, second, 50.0)});
	SetCaps(10, 10);
	TeamClass * const team = NewTeam(second, owner, 1);

	team->IsReforming = false;
	team->IsMoving = true;
	DynamicVectorClass<TeamTypeClass *> list;
	TeamTypeClass::SuggestedTeams(&list, owner, false);
	Check("moving: both listed", Is(list, {first, second}) && first->Autocreate && second->Autocreate);

	first->Autocreate = false;
	second->Autocreate = false;
	team->IsMoving = false;
	list = Stale(first);
	TeamTypeClass::SuggestedTeams(&list, owner, false);
	Check("standing: none, nothing marked", list.Count == 0 && list.Items == nullptr && list.Capacity == 0
		&& !first->Autocreate && !second->Autocreate);

	team->IsMoving = true;
	team->IsReforming = true;
	TeamTypeClass::SuggestedTeams(&list, owner, false);
	Check("reforming: none", list.Count == 0 && !first->Autocreate);

	team->IsMoving = false;
	team->IsReforming = false;
	team->Owner = enemy;
	TeamTypeClass::SuggestedTeams(&list, owner, false);
	Check("another house's standing team: both listed", Is(list, {first, second}));
	delete team;
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass; // kept to the end
	RulesClass & rules = *RulesClass::Instance;
	rules.UseMinDefenseRule = false;
	for (int i = 0; i < 3; ++i) {
		rules.TotalAITeamCap.AddItem(0);
		rules.MaximumAIDefensiveTeams.AddItem(0);
	}
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	scenario.Random = Randomizer(4321u);
	SessionClass::Instance.GameMode = 5;
	Game::IsActive = false;

	force = new TaskForceClass; // no entries: always filled
	force->CountEntries = 0;
	owner = new HouseClass;
	enemy = new HouseClass;
	owner->AIDifficulty = 1;
	owner->TechLevel = 10;
	owner->RatioAITriggerTeam = 100;
	owner->AITriggersActive = true;
	owner->EnemyHouseIndex = 1;
	static HouseClass * houses[2] = {owner, enemy};
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 2;

	TestGate();
	TestOne();
	TestEnemy();
	TestWeights();
	TestUrgent();
	TestCaps();
	TestRunning();

	AITriggerTypeClass::Array.Clear();
	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
