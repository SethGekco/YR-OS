// EvadeClass made afresh and taken from the mission that ends (wave 18,
// lower range).

#include "evade/evadeclass.h"

#include "game/globals.h"
#include "house/houseclass.h"
#include "scenario/scenarioclass.h"

#include <cstring>

// gamemd 0x4C6140 EvadeClass::Reset() (?)
EvadeClass * EvadeClass::Reset()
{
	CarryOverMoney = 0;      // +0x34
	CarryOverTimer = 0;      // +0x38
	CarryOverDifficulty = 1; // +0x3C
	CarryOverStage = 0;      // +0x40
	// rep stos: 12 words and a half word, the 50 globals.
	std::memset(CarryOverGlobals, 0, sizeof CarryOverGlobals);
	return this;
}

// gamemd 0x4C6180 EvadeClass::Capture() (?)
void EvadeClass::Capture()
{
	for (int i = 0; i < 50; ++i) {
		// The variables are 0x29 bytes apart, the value at +0x28 (0x1CB0
		// from the scenario); ScenarioClass::Instance is read anew each time.
		CarryOverGlobals[i] = static_cast<char>(ScenarioClass::Instance->GlobalVariables[i].Value); // 0xA8B230
	}
	CarryOverMoney = HouseClass::CurrentPlayer->Available_Money(); // 0xA83D4C; IHouse slot 6
	CDTimerClass const & timer = ScenarioClass::Instance->MissionTimer; // +0x11E8
	int left = timer.TimeLeft; // +0x11F0
	if (timer.StartTime != -1) {
		int const passed = Unsorted::CurrentFrame - timer.StartTime; // 0xA8ED84
		left = passed < left ? left - passed : 0;
	}
	CarryOverTimer = left;
	CarryOverDifficulty = HouseClass::CurrentPlayer->AIDifficulty; // +0x184
	CarryOverStage = ScenarioClass::Instance->Stage; // +0x35A0
}
