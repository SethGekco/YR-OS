// VERIFIES 0x721140 (ThemeClass::IsAvailable) and VERIFIES 0x7211E0
// (IsNormal). Expected values worked out by hand from the pseudocode.
#include "theme/themeclass.h"

#include "fakes.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	static ThemeControl controls[2];
	std::memset(controls, 0, sizeof(controls));
	controls[0].Side = -1;
	controls[1].Side = -1;
	ThemeControl * items[2] = {&controls[0], &controls[1]};
	ThemeClass theme{};
	theme.Themes_Items = items;
	theme.Themes_Count = 2;
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Skirmish);
	HouseClass::CurrentPlayer = nullptr;

	Check("the two special indices are always available", theme.IsAvailable(-2) && theme.IsAvailable(-3));
	Check("other indices out of range are not", !theme.IsAvailable(-1) && !theme.IsAvailable(2) && !theme.IsAvailable(1000));
	Check("a theme that does not exist", !theme.IsAvailable(0));
	controls[0].Exists = true;
	Check("a theme that is not Normal", !theme.IsAvailable(0));
	controls[0].Normal = true;
	Check("a plain theme", theme.IsAvailable(0));

	// Sides. The country's destructor (0x512760, converted in wave 15b)
	// tells the rules it is gone: rules lent first, so they outlive it.
	LentRules rules;
	HouseTypeClass country;
	country.SideIndex = 1;
	HouseClass player;
	player.Type = &country;
	controls[0].Side = 0;
	Check("no player: any side", theme.IsAvailable(0));
	HouseClass::CurrentPlayer = &player;
	Check("the other side's theme", !theme.IsAvailable(0));
	controls[0].Side = 1;
	Check("the player's side's theme", theme.IsAvailable(0));
	controls[0].Side = -1;
	Check("a theme for every side", theme.IsAvailable(0));

	// The campaign gate.
	controls[0].Scenario = 5;
	scenario.TechLevel = 3;
	Check("outside the campaign the scenario does not matter", theme.IsAvailable(0));
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Campaign);
	Check("in the campaign, not yet introduced", !theme.IsAvailable(0));
	scenario.TechLevel = 5;
	Check("introduced by this scenario", theme.IsAvailable(0));
	scenario.TechLevel = 9;
	Check("and later", theme.IsAvailable(0));

	// IsNormal.
	Check("IsNormal", theme.IsNormal(0) && !theme.IsNormal(1));
	Check("IsNormal out of range", !theme.IsNormal(-1) && !theme.IsNormal(2) && !theme.IsNormal(-2) && !theme.IsNormal(-3));
	theme.Themes_Count = 0;
	Check("IsNormal of an empty list", !theme.IsNormal(0));
	Check("IsAvailable of an empty list", !theme.IsAvailable(0) && theme.IsAvailable(-2));

	HouseClass::CurrentPlayer = nullptr;
	ScenarioClass::Instance = nullptr;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
