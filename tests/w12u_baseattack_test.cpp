// TechnoClass::BaseIsAttacked: an AI house answering an attack (wave 12b,
// upper range).
// VERIFIES 0x708080
//
// Expected values by hand from the disassembly. The candidates are fakes
// whose IsArmed, fire error (slot 239), GetDestination (their Location),
// IsOnBridge (false), QueueMission, SetTarget and threat (slot 176) the
// test answers or records; the foot's value (0x4D97A0, not converted) is
// answered through its seam. The rescue-or-guard rolls are expected from
// a copy of the scenario's randomizer. The world is the 16 x 16 one of
// wave 10a, one zone inside the rim.
#include "w10a_world.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "mission/missioncontrolclass.h"
#include "runtime/pending.h"
#include "session/sessionclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <map>
#include <vector>

using namespace W10a;

namespace {

std::vector<TechnoClass *> dispatched;

template<class Base>
class Defender : public Base
{
public:
	bool IsArmed() const override { return Armed; }
	int GetFireErrorWithoutRange(AbstractClass *, int weaponIndex) override
	{
		LastWeapon = weaponIndex;
		return FireError;
	}
	CoordStruct * GetDestination(CoordStruct * result, TechnoClass *) const override
	{
		*result = this->Location;
		return result;
	}
	bool IsOnBridge(TechnoClass *) const override { return false; }
	void QueueMission(Mission mission, bool start) override
	{
		Queued = mission;
		QueuedStart = start;
		++Queues;
		dispatched.push_back(this);
	}
	void SetTarget(AbstractClass * target) override { Targeted = target; }
	int GetThreatValue() const override { return Threat; }

	bool Armed = true;
	int FireError = 0;
	int Threat = 0;
	int LastWeapon = -1;
	Mission Queued = Mission::None;
	bool QueuedStart = true;
	int Queues = 0;
	AbstractClass * Targeted = nullptr;
};

using Soldier = Defender<FakeInfantry>;
using Tank = Defender<FakeUnit>;

CoordStruct Center(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

struct Fixture
{
	Fixture()
	{
		me.ArrayIndex = 0;
		them.ArrayIndex = 1;
		me.Type = &country;
		them.Type = &country;
		lowType.Priority = 2;
		low.Type = &lowType;
		low.Owner = &me;
		plainType.IsBaseDefense = false;
		plain.Type = &plainType;
		baseType.IsBaseDefense = true;
		based.Type = &baseType;
		harvester->ResourceGatherer = true;
	}
	HouseTypeClass country;
	HouseClass me;
	HouseClass them;
	InfantryTypeClass * rifle = new InfantryTypeClass;
	UnitTypeClass * tank = new UnitTypeClass;
	UnitTypeClass * harvester = new UnitTypeClass;
	TeamTypeClass lowType;
	TeamClass low;
	TeamTypeClass plainType;
	TeamClass plain;
	TeamTypeClass baseType;
	TeamClass based;
};

Fixture * fx = nullptr;

template<class T>
void Ready(T & foot, HouseClass * owner, int x, int y, int threat)
{
	foot.Owner = owner;
	foot.IsAlive = true;
	foot.InLimbo = false;
	foot.Location = Center(x, y);
	foot.RecruitableA = true;
	foot.RecruitableB = true;
	foot.CurrentMission = Mission::Guard;
	foot.Threat = threat;
	if constexpr (std::is_same_v<T, Soldier>) {
		foot.Type = fx->rifle;
	} else {
		foot.Type = fx->tank;
	}
}

// The values 0x4D97A0 answers, and what it was asked.
struct Values
{
	Values()
		: Seam(0x4D97A0, [this](FootClass * self, TechnoClass * attacker) -> int {
			  Asked.push_back(self);
			  LastAttacker = attacker;
			  auto const found = Of.find(self);
			  return found == Of.end() ? 0 : found->second;
		  })
	{
	}
	std::map<FootClass *, int> Of;
	std::vector<FootClass *> Asked;
	TechnoClass * LastAttacker = nullptr;
	Pending::Handler Seam;
};

// The attacked object and the attacker every case starts from.
struct Scene
{
	Scene()
	{
		Ready(self, &fx->me, 5, 5, 0);
		self.Armed = false;
		Ready(enemy, &fx->them, 9, 9, 10);
		enemy.AbstractFlags |= static_cast<unsigned char>(AbstractFlag::Foot);
		fx->low.IsSuspended = false;
		fx->me.IsHumanPlayer = false;
		fx->tank->Insignificant = false;
		dispatched.clear();
	}
	Tank self;
	Tank enemy;
};

bool Asked(Values const & values, std::vector<FootClass *> const & expected)
{
	return values.Asked == expected;
}

// Mission a foot is sent on for a roll of the copied randomizer.
Mission Sent(Randomizer & copy, bool baseDefense)
{
	int const roll = copy.RandomRanged(0, 99);
	return roll < 66 && !baseDefense ? Mission::Rescue : Mission::Area_Guard;
}

void TestAnswer()
{
	Scene scene;
	Values values;
	SessionClass::Instance.GameMode = 1;
	RulesClass & rules = *RulesClass::Instance;
	rules.ComputerBaseDefenseResponse = 3; // 10 x 3 = 30 wanted
	rules.BaseDefenseDelay = 0.5;          // 450 frames
	rules.SuspendPriority = 4;
	Unsorted::CurrentFrame = 200;

	Soldier i1, i2, i3, iOther, iDead, iTeam, iBase, iProud, iUnarmed, iIllegal;
	Ready(i1, &fx->me, 6, 5, 10);
	Ready(i2, &fx->me, 6, 6, 10);
	Ready(i3, &fx->me, 5, 6, 10);
	Ready(iOther, &fx->them, 6, 7, 10);
	Ready(iDead, &fx->me, 7, 6, 10);
	iDead.IsAlive = false;
	Ready(iTeam, &fx->me, 7, 7, 10);
	iTeam.Team = &fx->plain;
	Ready(iBase, &fx->me, 7, 5, 10);
	iBase.Team = &fx->based;
	Ready(iProud, &fx->me, 8, 7, 10);
	iProud.RecruitableB = false;
	Ready(iUnarmed, &fx->me, 7, 8, 10);
	iUnarmed.Armed = false;
	Ready(iIllegal, &fx->me, 8, 8, 10);
	iIllegal.FireError = 5;
	Tank u1, uHarvester, uBunkered, uNegative;
	Ready(u1, &fx->me, 8, 6, 10);
	Ready(uHarvester, &fx->me, 6, 8, 10);
	uHarvester.Type = fx->harvester;
	Ready(uBunkered, &fx->me, 9, 7, 10);
	uBunkered.BunkerLinkedItem = &scene.self;
	Ready(uNegative, &fx->me, 9, 8, 10);
	values.Of = {{&i1, 5}, {&i2, 9}, {&i3, 0}, {&iBase, 6}, {&u1, 7}, {&uNegative, -4}, {&iOther, 50}, {&iDead, 50},
		{&iTeam, 50}, {&iProud, 50}, {&iUnarmed, 50}, {&iIllegal, 50}, {&uHarvester, 50}, {&uBunkered, 50}};

	InfantryClass * soldiers[] = {&i1, nullptr, &i2, &i3, &iOther, &iDead, &iTeam, &iBase, &iProud, &iUnarmed, &iIllegal};
	UnitClass * tanks[] = {&u1, &uHarvester, &uBunkered, &uNegative};
	TeamClass * teams[] = {&fx->low};
	LentArray<InfantryClass *> lentSoldiers(InfantryClass::Array, soldiers, 11);
	LentArray<UnitClass *> lentTanks(UnitClass::Array, tanks, 4);
	LentArray<TeamClass *> lentTeams(TeamClass::Array, teams, 1);

	Randomizer copy = ScenarioClass::Instance->Random;
	scene.self.BaseIsAttacked(&scene.enemy);

	Check("answer: the teams below SuspendPriority suspended", fx->low.IsSuspended);
	Check("answer: the candidates valued, in order", Asked(values, {&i1, &i2, &i3, &iBase, &u1, &uNegative})
		&& values.LastAttacker == &scene.enemy);
	Check("answer: the fire error asked of weapon 0", i1.LastWeapon == 0 && iIllegal.LastWeapon == 0);
	// Wanted 30 - 4 = 26; the best first: i2 (9), u1 (7), iBase (6), then
	// i1 (5) after 30 > 26 is met.
	Check("answer: the best first, until the threat is met",
		dispatched == std::vector<TechnoClass *>{&i2, &u1, &iBase} && i1.Queues == 0 && i1.Targeted == nullptr);
	Mission const m1 = Sent(copy, false);
	Mission const m2 = Sent(copy, false);
	Mission const m3 = Sent(copy, true);
	Check("answer: rescue or area guard, never started", i2.Queued == m1 && u1.Queued == m2 && iBase.Queued == m3
		&& m3 == Mission::Area_Guard && !i2.QueuedStart && !u1.QueuedStart);
	Check("answer: the answers remember the base and target the enemy", i2.ArchiveTarget == &scene.self
		&& u1.ArchiveTarget == &scene.self && iBase.ArchiveTarget == &scene.self && i2.Targeted == &scene.enemy
		&& iBase.Targeted == &scene.enemy && i1.ArchiveTarget == nullptr);
	CDTimerClass const & timer = scene.enemy.unknown_timer_650;
	Check("answer: the enemy left alone for BaseDefenseDelay", timer.StartTime == 200 && timer.TimeLeft == 450);

	// The same enemy again at once: its timer runs, nothing happens.
	values.Asked.clear();
	fx->low.IsSuspended = false;
	scene.self.BaseIsAttacked(&scene.enemy);
	Check("answer: a running timer, nothing", values.Asked.empty() && !fx->low.IsSuspended);
	// Run out (10 frames of 10): answered again.
	scene.enemy.unknown_timer_650.StartTime = 190;
	scene.enemy.unknown_timer_650.TimeLeft = 10;
	scene.self.BaseIsAttacked(&scene.enemy);
	Check("answer: a run-out timer, answered", !values.Asked.empty() && fx->low.IsSuspended);
}

void TestMultipliers()
{
	Scene scene;
	Values values;
	SessionClass::Instance.GameMode = 1;
	RulesClass::Instance->ComputerBaseDefenseResponse = 30; // 300 wanted
	Soldier i1, i2;
	Ready(i1, &fx->me, 6, 5, 10);
	Ready(i2, &fx->me, 6, 6, 10);
	Tank u1, u2;
	Ready(u1, &fx->me, 8, 6, 10);
	Ready(u2, &fx->me, 7, 7, 10);
	// The base remembering itself: infantry values x 100, a vehicle's
	// positive one x 10, its negative one as it is.
	scene.self.ArchiveTarget = &scene.self;
	values.Of = {{&i1, 5}, {&i2, 2}, {&u1, 7}, {&u2, -4}};
	InfantryClass * soldiers[] = {&i1, &i2};
	UnitClass * tanks[] = {&u1, &u2};
	LentArray<InfantryClass *> lentSoldiers(InfantryClass::Array, soldiers, 2);
	LentArray<UnitClass *> lentTanks(UnitClass::Array, tanks, 2);
	LentArray<TeamClass *> lentTeams(TeamClass::Array, nullptr, 0);
	// (FootClass's constructor starts the timer with nothing left.)
	int const started = scene.enemy.unknown_timer_650.StartTime;
	Unsorted::CurrentFrame = started + 50;
	scene.self.BaseIsAttacked(&scene.enemy);
	// i1 500, i2 200, u1 70: all sent (30 of 296), no timer.
	Check("multiplied: 500, 200, 70", dispatched == std::vector<TechnoClass *>{&i1, &i2, &u1});
	Check("multiplied: wanted not passed, no timer", scene.enemy.unknown_timer_650.StartTime == started
		&& scene.enemy.unknown_timer_650.TimeLeft == 0);

	// With a SlaveOwner the base takes no vehicle, which is still valued.
	dispatched.clear();
	values.Asked.clear();
	FakeUnit master;
	scene.self.SlaveOwner = &master;
	scene.self.BaseIsAttacked(&scene.enemy);
	Check("slave owner: vehicles valued, not taken", Asked(values, {&i1, &i2, &u1, &u2})
		&& dispatched == std::vector<TechnoClass *>{&i1, &i2});
	scene.self.SlaveOwner = nullptr;
	scene.self.ArchiveTarget = nullptr;
	RulesClass::Instance->ComputerBaseDefenseResponse = 3;
}

void TestFullList()
{
	Scene scene;
	Values values;
	SessionClass::Instance.GameMode = 1;
	RulesClass::Instance->ComputerBaseDefenseResponse = 30;
	Soldier feet[8];
	InfantryClass * soldiers[8];
	int const cells[8][2] = {{5, 6}, {6, 5}, {6, 6}, {6, 7}, {7, 6}, {7, 7}, {7, 8}, {8, 7}};
	for (int i = 0; i < 8; ++i) {
		Ready(feet[i], &fx->me, cells[i][0], cells[i][1], 1);
		values.Of[&feet[i]] = i + 1;
		soldiers[i] = &feet[i];
	}
	LentArray<InfantryClass *> lentSoldiers(InfantryClass::Array, soldiers, 8);
	LentArray<UnitClass *> lentTanks(UnitClass::Array, nullptr, 0);
	LentArray<TeamClass *> lentTeams(TeamClass::Array, nullptr, 0);
	scene.self.BaseIsAttacked(&scene.enemy);
	// Six fill the list (1 to 6, the lowest still 0); 7 replaces nothing
	// and makes 1 the lowest; 8 replaces 1. Sent: 8, 6, 5, 4, 3, 2.
	Check("full list: 7 dropped, 8 in place of 1", dispatched == std::vector<TechnoClass *>{&feet[7], &feet[5],
		&feet[4], &feet[3], &feet[2], &feet[1]});
	RulesClass::Instance->ComputerBaseDefenseResponse = 3;
}

void TestOverwhelmed()
{
	Scene scene;
	Values values;
	SessionClass::Instance.GameMode = 1;
	Unsorted::CurrentFrame = 300;
	Soldier i1, i2;
	Ready(i1, &fx->me, 6, 5, 10);
	Ready(i2, &fx->me, 6, 6, 10);
	Tank u1;
	Ready(u1, &fx->me, 8, 6, 10);
	values.Of = {{&i1, -40}, {&i2, 9}, {&u1, 7}};
	InfantryClass * soldiers[] = {&i1, &i2};
	UnitClass * tanks[] = {&u1};
	LentArray<InfantryClass *> lentSoldiers(InfantryClass::Array, soldiers, 2);
	LentArray<UnitClass *> lentTanks(UnitClass::Array, tanks, 1);
	LentArray<TeamClass *> lentTeams(TeamClass::Array, nullptr, 0);
	scene.self.BaseIsAttacked(&scene.enemy);
	// 30 - 40: nothing more is valued and nobody sent, but 0 answered
	// passes -10 wanted, so the timer starts (quirk kept).
	Check("overwhelmed: valuing stops", Asked(values, {&i1}) && dispatched.empty());
	Check("overwhelmed: the timer starts all the same", scene.enemy.unknown_timer_650.StartTime == 300
		&& scene.enemy.unknown_timer_650.TimeLeft == 450);
}

void TestGuards()
{
	Soldier i1;
	Values values;
	InfantryClass * soldiers[] = {&i1};
	TeamClass * teams[] = {&fx->low};
	LentArray<InfantryClass *> lentSoldiers(InfantryClass::Array, soldiers, 1);
	LentArray<UnitClass *> lentTanks(UnitClass::Array, nullptr, 0);
	LentArray<TeamClass *> lentTeams(TeamClass::Array, teams, 1);
	values.Of = {{&i1, 5}};
	auto const quiet = [&values]() { return values.Asked.empty() && !fx->low.IsSuspended && dispatched.empty(); };
	SessionClass::Instance.GameMode = 1;
	{
		Scene scene;
		Ready(i1, &fx->me, 6, 5, 10);
		scene.self.BaseIsAttacked(nullptr);
		Check("guard: no enemy", quiet());
		scene.enemy.Owner = &fx->me;
		scene.self.BaseIsAttacked(&scene.enemy);
		Check("guard: an ally", quiet());
		scene.enemy.Owner = &fx->them;
		fx->me.IsHumanPlayer = true;
		scene.self.BaseIsAttacked(&scene.enemy);
		Check("guard: a human owner", quiet());
		fx->me.IsHumanPlayer = false;
		scene.enemy.InLimbo = true;
		scene.self.BaseIsAttacked(&scene.enemy);
		Check("guard: an enemy in limbo", quiet());
		scene.enemy.InLimbo = false;
		fx->tank->Insignificant = true;
		scene.self.BaseIsAttacked(&scene.enemy);
		Check("guard: an insignificant base", quiet());
		fx->tank->Insignificant = false;
		FakeAircraft plane;
		plane.Owner = &fx->them;
		plane.IsAlive = true;
		plane.InLimbo = false;
		scene.self.BaseIsAttacked(&plane);
		Check("guard: an aircraft", quiet());
		// An armed base in a campaign does not call; outside one it does.
		scene.self.Armed = true;
		SessionClass::Instance.GameMode = 0;
		MissionControlClass::Array[static_cast<int>(Mission::Guard)].Recruitable = true;
		scene.self.BaseIsAttacked(&scene.enemy);
		Check("guard: an armed base in a campaign", quiet());
		scene.self.Armed = false;
		// Unarmed in a campaign: the guard mission must be recruitable.
		MissionControlClass::Array[static_cast<int>(Mission::Guard)].Recruitable = false;
		scene.self.BaseIsAttacked(&scene.enemy);
		Check("campaign: an unrecruitable mission, not valued", values.Asked.empty() && fx->low.IsSuspended);
		fx->low.IsSuspended = false;
		MissionControlClass::Array[static_cast<int>(Mission::Guard)].Recruitable = true;
		scene.self.BaseIsAttacked(&scene.enemy);
		Check("campaign: a recruitable mission, sent", Asked(values, {&i1})
			&& dispatched == std::vector<TechnoClass *>{&i1});
		MissionControlClass::Array[static_cast<int>(Mission::Guard)].Recruitable = false;
		SessionClass::Instance.GameMode = 1;
	}
}

} // namespace

int main()
{
	static World world;
	static Fixture fixture;
	fx = &fixture;
	TestAnswer();
	TestMultipliers();
	TestFullList();
	TestOverwhelmed();
	TestGuards();
	SessionClass::Instance.GameMode = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
