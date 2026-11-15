// The campaign carry-over record made afresh and taken from the mission
// that ends (wave 18, lower range), on the wave 10a world's scenario.
// Expected values by hand from the disassembly.
// VERIFIES 0x4C6140
// VERIFIES 0x4C6180
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "evade/evadeclass.h"
#include "housetype/housetypeclass.h"

#include <cstring>

using namespace W10a;

namespace {

void TestReset()
{
	EvadeClass record;
	std::memset(record.CarryOverGlobals, 1, sizeof record.CarryOverGlobals);
	record.CarryOverMoney = 5;
	record.CarryOverTimer = 6;
	record.CarryOverDifficulty = 7;
	record.CarryOverStage = 8;
	Check("reset: answers the record", record.Reset() == &record);
	bool zero = true;
	for (char global : record.CarryOverGlobals) {
		zero = zero && global == 0;
	}
	Check("reset: the globals", zero);
	Check("reset: the fields", record.CarryOverMoney == 0 && record.CarryOverTimer == 0 && record.CarryOverDifficulty == 1
		&& record.CarryOverStage == 0);
}

void TestCapture(World & world)
{
	ScenarioClass & scenario = world.Scenario;
	HouseTypeClass country;
	country.IncomeMult = 1.0f;
	HouseClass house;
	house.Type = &country;
	house.Balance = 777; // no ore: the money is the balance
	house.AIDifficulty = 2;
	HouseClass::CurrentPlayer = &house;
	scenario.GlobalVariables[0].Value = true;
	scenario.GlobalVariables[17].Value = true;
	scenario.GlobalVariables[49].Value = true;
	scenario.Stage = 5;
	// The timer started at frame 100 with 300 frames; now frame 250: 150 left.
	scenario.MissionTimer = CDTimerClass{100, 0, 300};
	Unsorted::CurrentFrame = 250;

	EvadeClass record;
	record.CarryOverGlobals[1] = 1; // overwritten with the variable's value
	record.Capture();
	Check("capture: the globals", record.CarryOverGlobals[0] == 1 && record.CarryOverGlobals[1] == 0
		&& record.CarryOverGlobals[17] == 1 && record.CarryOverGlobals[48] == 0 && record.CarryOverGlobals[49] == 1);
	CheckIs("capture: the money", record.CarryOverMoney, 777);
	CheckIs("capture: the frames left", record.CarryOverTimer, 150);
	CheckIs("capture: the difficulty", record.CarryOverDifficulty, 2);
	CheckIs("capture: the stage", record.CarryOverStage, 5);

	// The frames passed reach the time: 0. Passed equal to the time: 0 too.
	Unsorted::CurrentFrame = 400;
	record.Capture();
	CheckIs("capture: the time up", record.CarryOverTimer, 0);
	Unsorted::CurrentFrame = 900;
	record.Capture();
	CheckIs("capture: long past", record.CarryOverTimer, 0);
	// Not started: TimeLeft as it is.
	scenario.MissionTimer = CDTimerClass{-1, 0, 321};
	record.Capture();
	CheckIs("capture: not started", record.CarryOverTimer, 321);
	// A frame before the start (passed negative): TimeLeft plus the gap.
	scenario.MissionTimer = CDTimerClass{1000, 0, 50};
	Unsorted::CurrentFrame = 990;
	record.Capture();
	CheckIs("capture: before the start", record.CarryOverTimer, 60);

	scenario.Stage = 0;
	scenario.MissionTimer = CDTimerClass{};
	for (ScenarioVariable & variable : scenario.GlobalVariables) {
		variable.Value = false;
	}
	HouseClass::CurrentPlayer = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd();
	static World world;
	TestReset();
	TestCapture(world);
	if (failures == 0) {
		std::printf("w18l_evade: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
