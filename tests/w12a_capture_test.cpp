// A computer player's mind-control decisions and the overload of an
// infinite controller (wave 12a).
// VERIFIES 0x4723B0 (CaptureManagerClass::DecideUnitFate)
// VERIFIES 0x471A50 (CaptureManagerClass::HandleOverload)
//
// Expected values by hand from the disassembly. The rolls are drawn from a
// copy of the scenario's generator (the twin), whose state afterwards must
// equal the game's. The callees (LiberateMember, TemporalClass::LetGo,
// SetTargetForPassengers, Available_Money, GetPowerPercentage,
// AddMemberForced, QueueMission) are converted and separately verified;
// slot 91 (ReceiveDamage), 207 and 208 are recorders here. Each overload
// with damage makes five spark systems of DefaultSparkSystem (0x62DC50)
// for nobody, aimed nowhere; the game is not running, so they stay in
// limbo (where they were meant to stand is not pinned); they are deleted
// again.
#include "w10a_world.h"
#include "w27c2_systems.h"

#include "capture/capturemanagerclass.h"
#include "housetype/housetypeclass.h"
#include "mission/missioncontrolclass.h"
#include "runtime/randomizer.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "temporal/temporalclass.h"
#include "unittype/unittypeclass.h"
#include "types/warheadtypeclass.h"

#include <initializer_list>

using namespace W10a;

namespace {

// A captive whose grinder and bio reactor slots record and answer.
struct Captive : FakeTechno
{
	using FakeTechno::FakeTechno;
	bool EnterGrinder() override
	{
		++Grinders;
		return GrinderResult;
	}
	bool EnterBioReactor() override
	{
		++Reactors;
		return ReactorResult;
	}
	int Grinders = 0;
	int Reactors = 0;
	bool GrinderResult = false;
	bool ReactorResult = false;
};

void Fill(DynamicVectorClass<int> & table, std::initializer_list<int> chances)
{
	table.Clear();
	for (int chance : chances) {
		table.AddItem(chance);
	}
}

// The scenario's next three numbers equal the twin's.
bool SameRandom(Randomizer & twin)
{
	Randomizer & game = ScenarioClass::Instance->Random;
	for (int i = 0; i < 3; ++i) {
		if (game.Random() != twin.Random()) {
			return false;
		}
	}
	return true;
}

void TestFate(World & world)
{
	RulesClass & rules = world.Rules;
	static HouseTypeClass country;
	static HouseClass mine;
	static HouseClass theirs;
	mine.Type = &country;
	theirs.Type = &country;
	static UnitTypeClass type;
	type.Strength = 200;
	FakeTechno controller(AbstractType::Infantry);
	controller.Owner = &mine;
	CaptureManagerClass manager;
	manager.Owner = &controller;
	Captive unit(AbstractType::Unit);
	unit.TypePtr = &type;
	unit.Owner = &mine;
	unit.Health = 150;

	// Every case its own choice: low money 3 (bio reactor), low power 2
	// (grinder), wounded 5 (nothing), normal 4 (hunt).
	Fill(rules.AICaptureLowMoney, {0, 0, 100});
	Fill(rules.AICaptureLowPower, {0, 100});
	Fill(rules.AICaptureWounded, {0, 0, 0, 0, 100});
	Fill(rules.AICaptureNormal, {0, 0, 0, 100});
	rules.AICaptureLowMoneyMark = 1000;
	rules.AICaptureWoundedMark = 0.5f;

	manager.DecideUnitFate(nullptr);
	Check("fate: nothing for null", true);

	// Normal: 150 of 200 is above the mark: hunt.
	mine.Balance = 1000;
	unit.QueuedMission = Mission::None;
	Randomizer twin = ScenarioClass::Instance->Random;
	manager.DecideUnitFate(&unit);
	twin.RandomRanged(1, 100);
	Check("fate: nothing special: hunt", unit.QueuedMission == Mission::Hunt && unit.Grinders == 0 && unit.Reactors == 0);
	Check("fate: one roll", SameRandom(twin));

	// Wounded: 99 of 200 is below one half: nothing at all.
	unit.Health = 99;
	unit.QueuedMission = Mission::None;
	manager.DecideUnitFate(&unit);
	Check("fate: wounded: do nothing", unit.QueuedMission == Mission::None && unit.Grinders == 0 && unit.Reactors == 0);
	// Exactly at the mark (100 / 200 = 0.5): not wounded.
	unit.Health = 100;
	manager.DecideUnitFate(&unit);
	Check("fate: at the mark is not wounded", unit.QueuedMission == Mission::Hunt);

	// Low power: the grinder, which refuses: hunt.
	mine.PowerOutput = 50;
	mine.PowerDrain = 100;
	unit.QueuedMission = Mission::None;
	manager.DecideUnitFate(&unit);
	Check("fate: low power: the grinder, refused, then hunt", unit.Grinders == 1 && unit.QueuedMission == Mission::Hunt);
	unit.GrinderResult = true;
	unit.QueuedMission = Mission::None;
	manager.DecideUnitFate(&unit);
	Check("fate: a grinder that takes it: no hunt", unit.Grinders == 2 && unit.QueuedMission == Mission::None);
	mine.PowerOutput = 0;
	mine.PowerDrain = 0;

	// Low money (the controller's house, 999 < 1000): the bio reactor.
	mine.Balance = 999;
	manager.DecideUnitFate(&unit);
	Check("fate: low money: the bio reactor, refused, then hunt", unit.Reactors == 1 && unit.QueuedMission == Mission::Hunt);
	unit.ReactorResult = true;
	unit.QueuedMission = Mission::None;
	manager.DecideUnitFate(&unit);
	Check("fate: a reactor that takes it: no hunt", unit.Reactors == 2 && unit.QueuedMission == Mission::None);
	mine.Balance = 1000;

	// The running sum: {30, 70} picks 1 (add to team) for a roll up to 30,
	// else 2 (grinder). Choice 1 without a team: hunt.
	Fill(rules.AICaptureNormal, {30, 70});
	unit.GrinderResult = false;
	for (int i = 0; i < 6; ++i) {
		twin = ScenarioClass::Instance->Random;
		int const roll = twin.RandomRanged(1, 100);
		int const grinders = unit.Grinders;
		unit.QueuedMission = Mission::None;
		manager.DecideUnitFate(&unit);
		bool const ok = roll <= 30 ? unit.Grinders == grinders && unit.QueuedMission == Mission::Hunt
			: unit.Grinders == grinders + 1 && unit.QueuedMission == Mission::Hunt;
		Check("fate: the roll against the running sum", ok);
	}

	// Running out of entries, or a sixth one: nothing at all.
	Fill(rules.AICaptureNormal, {0});
	unit.QueuedMission = Mission::None;
	manager.DecideUnitFate(&unit);
	Check("fate: the table runs out: nothing", unit.QueuedMission == Mission::None);
	Fill(rules.AICaptureNormal, {0, 0, 0, 0, 0, 0, 100});
	manager.DecideUnitFate(&unit);
	Check("fate: no seventh choice: nothing", unit.QueuedMission == Mission::None);

	// A human's unit: only the first steps.
	Fill(rules.AICaptureNormal, {0, 0, 0, 100});
	static HouseClass human;
	human.IsHumanPlayer = true;
	unit.Owner = &human;
	twin = ScenarioClass::Instance->Random;
	manager.DecideUnitFate(&unit);
	Check("fate: a human's unit: no decision, no roll", unit.QueuedMission == Mission::None && SameRandom(twin));

	// The first steps: a temporal weapon lets go, an open-topped unit's
	// passengers drop their targets.
	static TemporalClass temporal;
	FakeTechno victim(AbstractType::Unit);
	temporal.Target = &victim;
	unit.TemporalImUsing = &temporal;
	type.OpenTopped = true;
	FakeFoot rider(AbstractType::Infantry);
	unit.Passengers.FirstPassenger = &rider;
	manager.DecideUnitFate(&unit);
	Check("fate: the temporal weapon let go", temporal.Target == nullptr);
	Check("fate: the passengers' targets dropped", rider.TargetsSet == 1 && rider.LastTargetSet == nullptr);
	unit.Passengers.FirstPassenger = nullptr;
	unit.TemporalImUsing = nullptr;
	type.OpenTopped = false;
	unit.Owner = &mine;

	// A foot controller's team overrides: choice 3 (bio reactor) instead
	// of the table's hunt.
	FakeFoot leader(AbstractType::Infantry);
	leader.Owner = &mine;
	static TeamTypeClass teamType;
	teamType.MindControlDecision = 3;
	static TeamClass team;
	team.Type = &teamType;
	leader.Team = &team;
	manager.Owner = &leader;
	unit.ReactorResult = false;
	int const reactors = unit.Reactors;
	unit.QueuedMission = Mission::None;
	manager.DecideUnitFate(&unit);
	Check("fate: the controller's team overrides", unit.Reactors == reactors + 1 && unit.QueuedMission == Mission::Hunt);
	// Choice 1 (add to team): a unit that is no foot cannot join; hunt.
	teamType.MindControlDecision = 1;
	unit.QueuedMission = Mission::None;
	manager.DecideUnitFate(&unit);
	Check("fate: no foot joins no team: hunt", unit.QueuedMission == Mission::Hunt);
	// Of another house: straight to hunt.
	unit.Owner = &theirs;
	unit.QueuedMission = Mission::None;
	manager.DecideUnitFate(&unit);
	Check("fate: another house's unit: hunt", unit.QueuedMission == Mission::Hunt);
	leader.Team = nullptr;
	manager.Owner = nullptr;

	rules.AICaptureNormal.Clear();
	rules.AICaptureWounded.Clear();
	rules.AICaptureLowPower.Clear();
	rules.AICaptureLowMoney.Clear();
}

void TestOverload(World & world)
{
	RulesClass & rules = world.Rules;
	static WarheadTypeClass c4;
	rules.C4Warhead = &c4;
	Fill(rules.OverloadCount, {2, 4, 6});
	Fill(rules.OverloadDamage, {0, 25, 50});
	Fill(rules.OverloadFrames, {60, 30, 15});
	rules.MasterMindOverloadDeathSound = -1;
	ParticleSystemTypeClass * const sparks = W27c2::SystemType();
	rules.DefaultSparkSystem = sparks;
	int const systems = ParticleSystemClass::Array.Count;
	auto const fiveSparks = [&]() {
		bool const made = W27c2::MadeSystems(systems, 5, sparks, nullptr, nullptr, nullptr);
		W27c2::DropSystems(systems);
		return made;
	};
	FakeTechno master(AbstractType::Infantry);
	master.Location = CoordStruct{1000, 2000, 300};
	master.IsAlive = true;
	CaptureManagerClass manager;
	manager.Owner = &master;
	ControlNode nodes[7];
	ControlNode * items[7];
	for (int i = 0; i < 7; ++i) {
		items[i] = &nodes[i];
	}
	manager.ControlNodes.SetCapacity(7, items);

	// Not infinite: nothing.
	manager.OverloadPipState = 3;
	manager.OverloadDamageDelay = 2;
	manager.HandleOverload();
	Check("overload: nothing without infinite control", manager.OverloadPipState == 3 && manager.OverloadDamageDelay == 2);

	// The delay runs: both count down.
	manager.InfiniteMindControl = true;
	manager.HandleOverload();
	Check("overload: the pip and the delay count down", manager.OverloadPipState == 2 && manager.OverloadDamageDelay == 1);
	manager.HandleOverload();
	Check("overload: the delay to 0", manager.OverloadPipState == 1 && manager.OverloadDamageDelay == 0);

	// One unit held: step 0, no damage; the sound re-armed.
	manager.ControlNodes.Count = 1;
	manager.OverloadDeathSoundPlayed = true;
	manager.HandleOverload();
	Check("overload: step 0: its frames, no damage", manager.OverloadDamageDelay == 60 && manager.OverloadPipState == 0
		&& !manager.OverloadDeathSoundPlayed && master.DamagesReceived == 0);
	CheckIs("overload: step 0: no sparks", ParticleSystemClass::Array.Count, systems);

	// Three held: 3 > 2, not > 4: step 1.
	manager.OverloadDamageDelay = 0;
	manager.ControlNodes.Count = 3;
	master.RockingSidewaysPerFrame = 0.0f;
	Randomizer twin = ScenarioClass::Instance->Random;
	manager.HandleOverload();
	for (int i = 0; i < 10; ++i) {
		twin.RandomRanged(-200, 200);
	}
	int const sign = twin.RandomRanged(0, 100);
	Check("overload: step 1: its frames, the pip for 10", manager.OverloadDamageDelay == 30 && manager.OverloadPipState == 10);
	Check("overload: the master takes 25 from the C4 warhead, from nobody", master.DamagesReceived == 1 && master.LastDamage == 25
		&& master.LastDamageDistance == 0 && master.LastDamageWarhead == &c4 && master.LastDamageAttacker == nullptr
		&& !master.LastDamageIgnoredDefenses && !master.LastDamagePreventedEscape && master.LastDamageHouse == nullptr);
	Check("overload: the death sound once", manager.OverloadDeathSoundPlayed);
	Check("overload: rocking 0.015, its sign by the roll", master.RockingSidewaysPerFrame == (sign < 50 ? -0.015f : 0.015f));
	Check("overload: ten numbers for the sparks and one for the sign", SameRandom(twin));
	Check("overload: five spark systems of DefaultSparkSystem, for nobody", fiveSparks());

	// Seven held: past the last count: the last step.
	manager.OverloadDamageDelay = 0;
	manager.ControlNodes.Count = 7;
	twin = ScenarioClass::Instance->Random;
	manager.HandleOverload();
	for (int i = 0; i < 10; ++i) {
		twin.RandomRanged(-200, 200);
	}
	int const sign2 = twin.RandomRanged(0, 100);
	Check("overload: the last step", manager.OverloadDamageDelay == 15 && master.LastDamage == 50 && master.DamagesReceived == 2);
	Check("overload: rocking 0.03", master.RockingSidewaysPerFrame == (sign2 < 50 ? -0.03f : 0.03f));
	Check("overload: the same draws", SameRandom(twin));
	Check("overload, the last step: five sparks", fiveSparks());

	// A dead master does not rock; step 0 (exactly 2 held) never does.
	manager.OverloadDamageDelay = 0;
	master.IsAlive = false;
	master.RockingSidewaysPerFrame = 7.0f;
	twin = ScenarioClass::Instance->Random;
	manager.HandleOverload();
	for (int i = 0; i < 10; ++i) {
		twin.RandomRanged(-200, 200);
	}
	Check("overload: a dead master: no rocking, no sign drawn", master.RockingSidewaysPerFrame == 7.0f && SameRandom(twin));
	Check("overload: a dead master: five sparks", fiveSparks());
	Fill(rules.OverloadDamage, {10, 25, 50});
	master.IsAlive = true;
	manager.OverloadDamageDelay = 0;
	manager.ControlNodes.Count = 2;
	manager.HandleOverload();
	Check("overload: step 0 with damage: no rocking", master.LastDamage == 10 && master.RockingSidewaysPerFrame == 7.0f);
	Check("overload: step 0 with damage: five sparks", fiveSparks());

	manager.ControlNodes.Count = 0;
	manager.ControlNodes.SetCapacity(0);
	rules.OverloadCount.Clear();
	rules.OverloadDamage.Clear();
	rules.OverloadFrames.Clear();
	rules.C4Warhead = nullptr;
	rules.DefaultSparkSystem = nullptr;
}

} // namespace

int main()
{
	static World world;
	TestFate(world);
	TestOverload(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
