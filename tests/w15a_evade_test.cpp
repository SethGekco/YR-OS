// VERIFIES 0x4C6210 (EvadeClass::Do)
// The carry-over from one campaign mission to the next (wave 15a), on the
// wave 10a world's scenario and rules. Expected values by hand from the
// disassembly. The money is the x87 product chopped to 53 bits: 3 times
// the double nearest 1/3 is 1 - 2^-54 exactly, halfway between 1 - 2^-53
// and 1; chopped it is 1 - 2^-53 and truncates to 0 credits (rounding to
// nearest would give 1).
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "evade/evadeclass.h"
#include "housetype/housetypeclass.h"
#include "session/sessionclass.h"

using namespace W10a;

namespace {

void TestDo(World & world)
{
	ScenarioClass & scenario = world.Scenario;
	world.Rules.TeamDelays.AddItem(100);
	world.Rules.TeamDelays.AddItem(200);
	world.Rules.TeamDelays.AddItem(300);
	HouseTypeClass country;
	HouseClass house;
	house.Type = &country;
	house.ArrayIndex = 2;
	HouseClass::CurrentPlayer = &house;
	SessionClass::Instance.GameMode = 0;
	Unsorted::CurrentFrame = 1234;

	EvadeClass record;
	record.CarryOverGlobals[0] = 1;
	record.CarryOverGlobals[3] = 1;
	record.CarryOverGlobals[49] = 1;
	record.CarryOverMoney = 1000;
	record.CarryOverTimer = 900;
	record.CarryOverDifficulty = 2;
	record.CarryOverStage = 7;
	scenario.GlobalVariables[1].Value = true;
	scenario.GlobalVariables[3].Value = false;
	scenario.CarryOverMoney = 0.5;
	scenario.CarryOverCap = -1;
	scenario.TimerInherit = false;
	scenario.MissionTimer = CDTimerClass{55, 77, 66};
	house.Balance = 100;
	house.StartingCredits = 10;

	record.Do();
	Check("evade: the globals", scenario.GlobalVariables[0].Value && !scenario.GlobalVariables[1].Value
		&& scenario.GlobalVariables[3].Value && scenario.GlobalVariables[49].Value
		&& !scenario.GlobalVariables[48].Value);
	CheckIs("evade: half the money given", house.Balance, 600);
	CheckIs("evade: and counted as starting credits", house.StartingCredits, 510);
	CheckIs("evade: the difficulty", house.AIDifficulty, 2);
	CheckIs("evade: the team delay of that difficulty", house.TeamDelayTimer.TimeLeft, 300 + 2 * 175);
	Check("evade: no timer inherited", scenario.MissionTimer.StartTime == 55 && scenario.MissionTimer.Clock == 77
		&& scenario.MissionTimer.TimeLeft == 66);
	CheckIs("evade: the stage", scenario.Stage, 7);

	// The cap: a share at or above it gives the cap.
	auto give = [&](int carried, double share, int cap) {
		record.CarryOverMoney = carried;
		scenario.CarryOverMoney = share;
		scenario.CarryOverCap = cap;
		house.Balance = 0;
		house.StartingCredits = 0;
		record.Do();
		return house.Balance == house.StartingCredits ? house.Balance : -999;
	};
	CheckIs("evade: above the cap", give(1000, 0.5, 300), 300);
	CheckIs("evade: at the cap", give(1000, 0.5, 500), 500);
	CheckIs("evade: below the cap", give(1000, 0.5, 501), 500);
	CheckIs("evade: chopped, then truncated", give(3, 1.0 / 3.0, -1), 0);
	CheckIs("evade: a fraction truncated", give(5, 0.5, -1), 2);

	// The timer: inherited from one frame up, restarted now.
	scenario.TimerInherit = true;
	record.CarryOverTimer = 0;
	record.CarryOverStage = 8;
	give(1000, 0.5, 300);
	Check("evade: no frames carried, the timer kept", scenario.MissionTimer.StartTime == 55
		&& scenario.MissionTimer.TimeLeft == 66 && scenario.Stage == 8);
	record.CarryOverTimer = 900;
	record.CarryOverStage = 9;
	give(1000, 0.5, 300);
	Check("evade: the timer restarted", scenario.MissionTimer.StartTime == 1234 && scenario.MissionTimer.TimeLeft == 900
		&& scenario.Stage == 9);
	// The +0x04 word: the high half of 300.0 (0x4072C000_00000000).
	CheckIs("evade: the cap's high half in the timer", static_cast<unsigned>(scenario.MissionTimer.Clock), 0x4072C000u);
	scenario.MissionTimer.Clock = 77;
	record.CarryOverTimer = 450;
	Unsorted::CurrentFrame = 2000;
	give(1000, 0.5, -1);
	Check("evade: no cap, the word left alone", scenario.MissionTimer.StartTime == 2000
		&& scenario.MissionTimer.TimeLeft == 450 && scenario.MissionTimer.Clock == 77);

	scenario.TimerInherit = false;
	scenario.Stage = 0;
	scenario.CarryOverMoney = 0.0;
	scenario.CarryOverCap = 0;
	for (ScenarioVariable & variable : scenario.GlobalVariables) {
		variable.Value = false;
	}
	world.Rules.TeamDelays.Clear();
	HouseClass::CurrentPlayer = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd();
	static World world;
	TestDo(world);
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
