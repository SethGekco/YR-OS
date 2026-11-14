// TechnoClass::BaseIsAttacked: an AI house answering an attack (wave 12b,
// upper range).
// VERIFIES 0x708080
//
// Expected values by hand from the disassembly. The candidates are fakes
// whose IsArmed, fire error (slot 239), GetDestination (their Location),
// IsOnBridge (false), QueueMission, SetTarget, threat (slot 176) and weapon
// range (slot 90, far enough to reach the enemy) the test answers or
// records. The foot's value (FootClass::ValueAgainst 0x4D97A0, converted in
// wave 13a) is then its threat times 1,024, or minus its threat for a foot
// that targets the enemy already, so a candidate's threat stands for its
// value. A candidate the base must not take has a threat (50) that would
// send it first. The rescue-or-guard rolls are expected from a copy of the
// scenario's randomizer. The world is the 16 x 16 one of wave 10a, one zone
// inside the rim.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "mission/missioncontrolclass.h"
#include "session/sessionclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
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
	int GetWeaponRange(int) const override { return 0x10000; }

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

// A candidate already after `enemy`: its value is minus its threat.
template<class T>
void Engaged(T & foot, TechnoClass & enemy, int threat)
{
	foot.Target = &enemy;
	foot.Threat = threat;
}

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

// Mission a foot is sent on for a roll of the copied randomizer.
Mission Sent(Randomizer & copy, bool baseDefense)
{
	int const roll = copy.RandomRanged(0, 99);
	return roll < 66 && !baseDefense ? Mission::Rescue : Mission::Area_Guard;
}

void TestAnswer()
{
	Scene scene;
	SessionClass::Instance.GameMode = 1;
	RulesClass & rules = *RulesClass::Instance;
	scene.enemy.Threat = 11;
	rules.ComputerBaseDefenseResponse = 2; // 11 x 2 = 22 wanted
	rules.BaseDefenseDelay = 0.5;          // 450 frames
	rules.SuspendPriority = 4;
	Unsorted::CurrentFrame = 200;

	Soldier i1, i2, i3, iOther, iDead, iTeam, iBase, iProud, iUnarmed, iIllegal;
	Ready(i1, &fx->me, 6, 5, 5);
	Ready(i2, &fx->me, 6, 6, 9);
	Ready(i3, &fx->me, 5, 6, 0);
	Ready(iOther, &fx->them, 6, 7, 50);
	Ready(iDead, &fx->me, 7, 6, 50);
	iDead.IsAlive = false;
	Ready(iTeam, &fx->me, 7, 7, 50);
	iTeam.Team = &fx->plain;
	Ready(iBase, &fx->me, 7, 5, 6);
	iBase.Team = &fx->based;
	Ready(iProud, &fx->me, 8, 7, 50);
	iProud.RecruitableB = false;
	Ready(iUnarmed, &fx->me, 7, 8, 50);
	iUnarmed.Armed = false;
	Ready(iIllegal, &fx->me, 8, 8, 50);
	iIllegal.FireError = 5;
	Tank u1, uHarvester, uBunkered, uNegative;
	Ready(u1, &fx->me, 8, 6, 7);
	Ready(uHarvester, &fx->me, 6, 8, 50);
	uHarvester.Type = fx->harvester;
	Ready(uBunkered, &fx->me, 9, 7, 50);
	uBunkered.BunkerLinkedItem = &scene.self;
	Ready(uNegative, &fx->me, 9, 8, 10);
	Engaged(uNegative, scene.enemy, 4);

	InfantryClass * soldiers[] = {&i1, nullptr, &i2, &i3, &iOther, &iDead, &iTeam, &iBase, &iProud, &iUnarmed, &iIllegal};
	UnitClass * tanks[] = {&u1, &uHarvester, &uBunkered, &uNegative};
	TeamClass * teams[] = {&fx->low};
	LentArray<InfantryClass *> lentSoldiers(InfantryClass::Array, soldiers, 11);
	LentArray<UnitClass *> lentTanks(UnitClass::Array, tanks, 4);
	LentArray<TeamClass *> lentTeams(TeamClass::Array, teams, 1);

	Randomizer copy = ScenarioClass::Instance->Random;
	scene.self.BaseIsAttacked(&scene.enemy);

	Check("answer: the teams below SuspendPriority suspended", fx->low.IsSuspended);
	Check("answer: the fire error asked of weapon 0", i1.LastWeapon == 0 && iIllegal.LastWeapon == 0);
	// Wanted 22 - 4 = 18 (without the engaged vehicle's 4, i1 would be
	// sent too); the best first: i2 (9 x 1,024), u1 (7), iBase (6), their
	// threats answering 9, 16, then 22 > 18: i1 (5) is not sent; i3 (no
	// threat) is worth nothing, the others are not taken.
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
	dispatched.clear();
	fx->low.IsSuspended = false;
	scene.self.BaseIsAttacked(&scene.enemy);
	Check("answer: a running timer, nothing", dispatched.empty() && !fx->low.IsSuspended);
	// Run out (10 frames of 10): answered again.
	scene.enemy.unknown_timer_650.StartTime = 190;
	scene.enemy.unknown_timer_650.TimeLeft = 10;
	scene.self.BaseIsAttacked(&scene.enemy);
	Check("answer: a run-out timer, answered", !dispatched.empty() && fx->low.IsSuspended);
	rules.ComputerBaseDefenseResponse = 3;
}

void TestMultipliers()
{
	Scene scene;
	SessionClass::Instance.GameMode = 1;
	RulesClass::Instance->ComputerBaseDefenseResponse = 30; // 300 wanted
	Soldier i1, i2;
	Ready(i1, &fx->me, 6, 5, 5);
	Ready(i2, &fx->me, 6, 6, 2);
	Tank u1, u2;
	Ready(u1, &fx->me, 8, 6, 7);
	Ready(u2, &fx->me, 7, 7, 10);
	Engaged(u2, scene.enemy, 4);
	// The base remembering itself: infantry values x 100, a vehicle's
	// positive one x 10, its negative one as it is.
	scene.self.ArchiveTarget = &scene.self;
	InfantryClass * soldiers[] = {&i1, &i2};
	UnitClass * tanks[] = {&u1, &u2};
	LentArray<InfantryClass *> lentSoldiers(InfantryClass::Array, soldiers, 2);
	LentArray<UnitClass *> lentTanks(UnitClass::Array, tanks, 2);
	LentArray<TeamClass *> lentTeams(TeamClass::Array, nullptr, 0);
	// (FootClass's constructor starts the timer with nothing left.)
	int const started = scene.enemy.unknown_timer_650.StartTime;
	Unsorted::CurrentFrame = started + 50;
	scene.self.BaseIsAttacked(&scene.enemy);
	// i1 5 x 1,024 x 100, i2 2 x 1,024 x 100, u1 7 x 1,024 x 10: all sent
	// (their threats answer 14 of 296), no timer. (Without the factors u1
	// would go before i1.)
	Check("multiplied: i1, i2, u1", dispatched == std::vector<TechnoClass *>{&i1, &i2, &u1});
	Check("multiplied: wanted not passed, no timer", scene.enemy.unknown_timer_650.StartTime == started
		&& scene.enemy.unknown_timer_650.TimeLeft == 0);

	// With a SlaveOwner the base takes no vehicle, which is still valued.
	dispatched.clear();
	FakeUnit master;
	scene.self.SlaveOwner = &master;
	scene.self.BaseIsAttacked(&scene.enemy);
	Check("slave owner: vehicles not taken", dispatched == std::vector<TechnoClass *>{&i1, &i2});
	scene.self.SlaveOwner = nullptr;
	scene.self.ArchiveTarget = nullptr;
	RulesClass::Instance->ComputerBaseDefenseResponse = 3;
}

void TestFullList()
{
	Scene scene;
	SessionClass::Instance.GameMode = 1;
	RulesClass::Instance->ComputerBaseDefenseResponse = 30;
	Soldier feet[8];
	InfantryClass * soldiers[8];
	int const cells[8][2] = {{5, 6}, {6, 5}, {6, 6}, {6, 7}, {7, 6}, {7, 7}, {7, 8}, {8, 7}};
	for (int i = 0; i < 8; ++i) {
		Ready(feet[i], &fx->me, cells[i][0], cells[i][1], i + 1);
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
	SessionClass::Instance.GameMode = 1;
	Unsorted::CurrentFrame = 300;
	Soldier i1, i2;
	Ready(i1, &fx->me, 6, 5, 10);
	Engaged(i1, scene.enemy, 40);
	Ready(i2, &fx->me, 6, 6, 9);
	Tank u1;
	Ready(u1, &fx->me, 8, 6, 7);
	InfantryClass * soldiers[] = {&i1, &i2};
	UnitClass * tanks[] = {&u1};
	LentArray<InfantryClass *> lentSoldiers(InfantryClass::Array, soldiers, 2);
	LentArray<UnitClass *> lentTanks(UnitClass::Array, tanks, 1);
	LentArray<TeamClass *> lentTeams(TeamClass::Array, nullptr, 0);
	scene.self.BaseIsAttacked(&scene.enemy);
	// 30 - 40: nothing more is valued and nobody sent, but 0 answered
	// passes -10 wanted, so the timer starts (quirk kept).
	Check("overwhelmed: nobody sent", dispatched.empty());
	Check("overwhelmed: the timer starts all the same", scene.enemy.unknown_timer_650.StartTime == 300
		&& scene.enemy.unknown_timer_650.TimeLeft == 450);
}

void TestGuards()
{
	Soldier i1;
	InfantryClass * soldiers[] = {&i1};
	TeamClass * teams[] = {&fx->low};
	LentArray<InfantryClass *> lentSoldiers(InfantryClass::Array, soldiers, 1);
	LentArray<UnitClass *> lentTanks(UnitClass::Array, nullptr, 0);
	LentArray<TeamClass *> lentTeams(TeamClass::Array, teams, 1);
	auto const quiet = []() { return !fx->low.IsSuspended && dispatched.empty(); };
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
		Check("campaign: an unrecruitable mission, not sent", dispatched.empty() && fx->low.IsSuspended);
		fx->low.IsSuspended = false;
		MissionControlClass::Array[static_cast<int>(Mission::Guard)].Recruitable = true;
		scene.self.BaseIsAttacked(&scene.enemy);
		Check("campaign: a recruitable mission, sent", dispatched == std::vector<TechnoClass *>{&i1});
		MissionControlClass::Array[static_cast<int>(Mission::Guard)].Recruitable = false;
		SessionClass::Instance.GameMode = 1;
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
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
