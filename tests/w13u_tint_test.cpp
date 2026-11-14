// TechnoClass's two tint stage machines (wave 13b, upper range). Expected
// values by hand from the disassembly of 0x70E5A0 and 0x70E920 (jump tables
// at 0x70E8F8 and 0x70ECB0 read out of the executable): each stage waits
// for its tint timer to run out, then moves on and restarts the timer; the
// pulse stages repeat until the iron curtain (airstrike) timer runs low.
// The random third stage is checked against a copy of the scenario's
// generator.
// VERIFIES 0x70E5A0
// VERIFIES 0x70E920
#include "fakes.h"
#include "w12a_typerules.h"

#include "airstrike/airstrikeclass.h"
#include "game/globals.h"
#include "infantrytype/infantrytypeclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Started(CDTimerClass const & timer, int frames)
{
	return timer.StartTime == Unsorted::CurrentFrame && timer.TimeLeft == frames;
}

// Runs a timer out without touching it: the frame moves past its end.
void RunOut(CDTimerClass const & timer)
{
	Unsorted::CurrentFrame = timer.StartTime + timer.TimeLeft;
}

void TestIron(ScenarioClass & scenario)
{
	FakeTechno techno(AbstractType::Unit);
	Unsorted::CurrentFrame = 1000;

	// Not curtained: stage 0, whatever it was.
	techno.IronTintStage = 7;
	techno.UpdateIronCurtainTint();
	Check("iron: not curtained -> 0", techno.IronTintStage == 0);

	techno.IronCurtainTimer.Start(500);
	techno.UpdateIronCurtainTint();
	Check("iron: 0 -> 1, 6 frames", techno.IronTintStage == 1 && Started(techno.IronTintTimer, 6));
	// Not run out yet: nothing changes.
	Unsorted::CurrentFrame += 5;
	techno.UpdateIronCurtainTint();
	Check("iron: 1 waits", techno.IronTintStage == 1 && techno.IronTintTimer.TimeLeft == 6);
	RunOut(techno.IronTintTimer);
	techno.UpdateIronCurtainTint();
	Check("iron: 1 -> 2, 4 frames", techno.IronTintStage == 2 && Started(techno.IronTintTimer, 4));
	RunOut(techno.IronTintTimer);
	Randomizer copy = scenario.Random;
	int const expected = copy.RandomRanged(-5, 5) + 20;
	techno.UpdateIronCurtainTint();
	Check("iron: 2 -> 3, 20 +-5 frames", techno.IronTintStage == 3 && Started(techno.IronTintTimer, expected)
		&& expected >= 15 && expected <= 25);
	Check("iron: the scenario generator was used", copy.RandomRanged(0, 1000) == scenario.Random.RandomRanged(0, 1000));
	RunOut(techno.IronTintTimer);
	techno.UpdateIronCurtainTint();
	Check("iron: 3 -> 4, 8 frames", techno.IronTintStage == 4 && Started(techno.IronTintTimer, 8));
	RunOut(techno.IronTintTimer);
	techno.UpdateIronCurtainTint();
	Check("iron: 4 -> 5, 16 frames", techno.IronTintStage == 5 && Started(techno.IronTintTimer, 16));
	// The curtain still has plenty left: back to 4.
	RunOut(techno.IronTintTimer);
	techno.UpdateIronCurtainTint();
	Check("iron: 5 -> 4 while the curtain lasts", techno.IronTintStage == 4 && Started(techno.IronTintTimer, 8));
	RunOut(techno.IronTintTimer);
	techno.UpdateIronCurtainTint();
	// 54 frames left on the curtain: still 4.
	RunOut(techno.IronTintTimer);
	techno.IronCurtainTimer.StartTime = Unsorted::CurrentFrame;
	techno.IronCurtainTimer.TimeLeft = 0x36;
	techno.UpdateIronCurtainTint();
	Check("iron: 5 -> 4 at 54 left", techno.IronTintStage == 4);
	RunOut(techno.IronTintTimer);
	techno.UpdateIronCurtainTint();
	RunOut(techno.IronTintTimer);
	techno.IronCurtainTimer.StartTime = Unsorted::CurrentFrame;
	techno.IronCurtainTimer.TimeLeft = 0x35;
	int const startBefore = techno.IronTintTimer.StartTime;
	techno.UpdateIronCurtainTint();
	Check("iron: 5 -> 6 at 53 left, no restart", techno.IronTintStage == 6
		&& techno.IronTintTimer.StartTime == startBefore);
	// 6 holds until the last 30 frames (the tint timer does not matter).
	techno.IronCurtainTimer.TimeLeft = 31;
	techno.UpdateIronCurtainTint();
	Check("iron: 6 holds at 31", techno.IronTintStage == 6);
	techno.IronCurtainTimer.TimeLeft = 30;
	techno.UpdateIronCurtainTint();
	Check("iron: 6 -> 7 at 30, 6 frames", techno.IronTintStage == 7 && Started(techno.IronTintTimer, 6));
	RunOut(techno.IronTintTimer);
	techno.IronCurtainTimer.StartTime = Unsorted::CurrentFrame;
	techno.UpdateIronCurtainTint();
	Check("iron: 7 -> 8, 4 frames", techno.IronTintStage == 8 && Started(techno.IronTintTimer, 4));
	RunOut(techno.IronTintTimer);
	techno.IronCurtainTimer.StartTime = Unsorted::CurrentFrame;
	techno.UpdateIronCurtainTint();
	Check("iron: 8 -> 9, 20 frames", techno.IronTintStage == 9 && Started(techno.IronTintTimer, 20));
	Unsorted::CurrentFrame += 19;
	techno.IronCurtainTimer.StartTime = Unsorted::CurrentFrame;
	techno.UpdateIronCurtainTint();
	Check("iron: 9 waits", techno.IronTintStage == 9);
	RunOut(techno.IronTintTimer);
	techno.IronCurtainTimer.StartTime = Unsorted::CurrentFrame;
	techno.UpdateIronCurtainTint();
	Check("iron: 9 -> 10", techno.IronTintStage == 10);
	techno.UpdateIronCurtainTint();
	Check("iron: 10 stays", techno.IronTintStage == 10);
	techno.IronTintStage = 42;
	techno.UpdateIronCurtainTint();
	Check("iron: past 9 -> 10", techno.IronTintStage == 10);
	// A timer that never started counts its whole TimeLeft.
	techno.IronTintStage = 1;
	techno.IronTintTimer.StartTime = -1;
	techno.IronTintTimer.TimeLeft = 0;
	techno.UpdateIronCurtainTint();
	Check("iron: unstarted empty timer -> 2", techno.IronTintStage == 2);
}

void TestAirstrike(ScenarioClass & scenario)
{
	InfantryTypeClass callerType;
	FakeTechno caller(AbstractType::Infantry);
	caller.TypePtr = &callerType;
	FakeTechno building(AbstractType::Building);
	FakeTechno unit(AbstractType::Unit);
	Unsorted::CurrentFrame = 5000;
	{
		AirstrikeClass strike(&caller);

		// No airstrike: 0.
		building.AirstrikeTintStage = 3;
		building.UpdateAirstrikeTint();
		Check("air: no airstrike -> 0", building.AirstrikeTintStage == 0);
		// An airstrike at something else: 0.
		building.Airstrike = &strike;
		strike.Target = &unit;
		building.AirstrikeTintStage = 3;
		building.UpdateAirstrikeTint();
		Check("air: aimed elsewhere -> 0", building.AirstrikeTintStage == 0);
		// Not a building, even when aimed at it: 0.
		unit.Airstrike = &strike;
		unit.AirstrikeTintStage = 3;
		unit.UpdateAirstrikeTint();
		Check("air: a unit -> 0", unit.AirstrikeTintStage == 0);

		strike.Target = &building;
		building.AirstrikeTimer.Start(1000);
		building.UpdateAirstrikeTint();
		Check("air: 0 -> 1, 6 frames", building.AirstrikeTintStage == 1 && Started(building.AirstrikeTintTimer, 6));
		Unsorted::CurrentFrame += 5;
		building.UpdateAirstrikeTint();
		Check("air: 1 waits", building.AirstrikeTintStage == 1);
		RunOut(building.AirstrikeTintTimer);
		building.UpdateAirstrikeTint();
		Check("air: 1 -> 2, 4 frames", building.AirstrikeTintStage == 2 && Started(building.AirstrikeTintTimer, 4));
		RunOut(building.AirstrikeTintTimer);
		Randomizer copy = scenario.Random;
		int const expected = copy.RandomRanged(-5, 5) + 20;
		building.UpdateAirstrikeTint();
		Check("air: 2 -> 3, 20 +-5 frames", building.AirstrikeTintStage == 3
			&& Started(building.AirstrikeTintTimer, expected));
		RunOut(building.AirstrikeTintTimer);
		building.UpdateAirstrikeTint();
		Check("air: 3 -> 4, 64 frames", building.AirstrikeTintStage == 4 && Started(building.AirstrikeTintTimer, 0x40));
		RunOut(building.AirstrikeTintTimer);
		building.UpdateAirstrikeTint();
		Check("air: 4 -> 5, 64 frames", building.AirstrikeTintStage == 5 && Started(building.AirstrikeTintTimer, 0x40));
		// 158 frames left on the strike: back to 4.
		RunOut(building.AirstrikeTintTimer);
		building.AirstrikeTimer.StartTime = Unsorted::CurrentFrame;
		building.AirstrikeTimer.TimeLeft = 0x9E;
		building.UpdateAirstrikeTint();
		Check("air: 5 -> 4 at 158 left", building.AirstrikeTintStage == 4 && Started(building.AirstrikeTintTimer, 0x40));
		RunOut(building.AirstrikeTintTimer);
		building.UpdateAirstrikeTint();
		RunOut(building.AirstrikeTintTimer);
		building.AirstrikeTimer.StartTime = Unsorted::CurrentFrame;
		building.AirstrikeTimer.TimeLeft = 0x9D;
		building.UpdateAirstrikeTint();
		Check("air: 5 -> 6 at 157 left", building.AirstrikeTintStage == 6);
		building.AirstrikeTimer.TimeLeft = 31;
		building.UpdateAirstrikeTint();
		Check("air: 6 holds at 31", building.AirstrikeTintStage == 6);
		building.AirstrikeTimer.TimeLeft = 30;
		building.UpdateAirstrikeTint();
		Check("air: 6 -> 7 at 30, 6 frames", building.AirstrikeTintStage == 7 && Started(building.AirstrikeTintTimer, 6));
		RunOut(building.AirstrikeTintTimer);
		building.UpdateAirstrikeTint();
		Check("air: 7 -> 8, 4 frames", building.AirstrikeTintStage == 8 && Started(building.AirstrikeTintTimer, 4));
		RunOut(building.AirstrikeTintTimer);
		building.UpdateAirstrikeTint();
		Check("air: 8 -> 9, 20 frames", building.AirstrikeTintStage == 9 && Started(building.AirstrikeTintTimer, 20));
		RunOut(building.AirstrikeTintTimer);
		building.UpdateAirstrikeTint();
		Check("air: 9 -> 10", building.AirstrikeTintStage == 10);
		building.AirstrikeTintStage = 11;
		building.UpdateAirstrikeTint();
		Check("air: past 9 -> 10", building.AirstrikeTintStage == 10);
		building.Airstrike = nullptr;
		unit.Airstrike = nullptr;
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static ScenarioClass scenario;
	ScenarioClass * const oldScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	TestIron(scenario);
	TestAirstrike(scenario);
	ScenarioClass::Instance = oldScenario;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
