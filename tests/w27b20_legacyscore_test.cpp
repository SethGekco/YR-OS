// The old score screen's efficiency (LegacyScoreClass::Efficiency,
// 0x68ED80; wave 27, batch 20). Expected values by hand from the
// disassembly: over every house allied with `house` both ways (or `house`
// itself), the totals of its four active type counters are summed
// (remaining) and its killed buildings and units (lost); build is
// remaining / (remaining + lost) as a float (0 when that is not
// positive), money is Available_Money / (StartingCredits +
// HarvestedCredits) as a float (0 when not positive), and the answer is
// (money + build) * 0.5 * 100 truncated (_ftol). The x87 sums below are
// exact in double for these values.
// VERIFIES 0x68ED80
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "rules/rulesclass.h"
#include "score/legacyscore.h"

#include <cstdio>

namespace {

int failures = 0;

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

// (money + build) * 0.5 * 100 with both as floats, truncated.
int Model(float money, float build)
{
	return static_cast<int>((static_cast<double>(money) + static_cast<double>(build)) * 0.5 * 100.0);
}

void TestEfficiency()
{
	if (RulesClass::Instance == nullptr) {
		RulesClass::Instance = new RulesClass; // never deleted
	}
	HouseTypeClass & country = *new HouseTypeClass("W27B20L"); // never deleted
	country.IncomeMult = 1.0f;
	int const saved = HouseClass::Array.Count;
	HouseClass * houses[4];
	for (int i = 0; i < 4; ++i) {
		houses[i] = new HouseClass(); // never deleted
		houses[i]->Type = &country;
		if (HouseClass::Array.FindItemIndex(houses[i]) < 0) {
			HouseClass::Array.AddItem(houses[i]);
		}
		houses[i]->ArrayIndex = HouseClass::Array.FindItemIndex(houses[i]);
	}
	HouseClass & player = *houses[0];
	HouseClass & friendly = *houses[1];
	HouseClass & enemy = *houses[2];
	HouseClass & oneWay = *houses[3];
	// Allied both ways with the friend; the player allies the fourth, which
	// does not ally back.
	player.Allies = (1u << friendly.ArrayIndex) | (1u << oneWay.ArrayIndex);
	friendly.Allies = 1u << player.ArrayIndex;

	player.ActiveBuildingTypes.Total = 2;
	player.ActiveUnitTypes.Total = 1;
	player.TotalKilledBuildings = 1;
	friendly.ActiveAircraftTypes.Total = 1;
	friendly.TotalKilledUnits = 2;
	enemy.ActiveBuildingTypes.Total = 10;
	enemy.TotalKilledBuildings = 10;
	oneWay.ActiveInfantryTypes.Total = 5;
	oneWay.TotalKilledUnits = 5;

	// remaining 4, lost 3: build 4 / 7; money 250 / 1000.
	player.StartingCredits = 1000;
	player.HarvestedCredits = 0;
	player.Balance = 250;
	float const build = 4.0f / 7.0f;
	CheckIs("efficiency: model", Model(0.25f, build), 41);
	CheckIs("efficiency: allies both ways", LegacyScoreClass::Efficiency(&player), 41);

	// The harvest counts with the start, the money is not capped.
	player.StartingCredits = 0;
	player.HarvestedCredits = 500;
	player.Balance = 1000;
	CheckIs("efficiency: harvest, money over 1", LegacyScoreClass::Efficiency(&player), Model(2.0f, build));
	CheckIs("efficiency: 128", Model(2.0f, build), 128);

	// No credits (not positive): money 0.
	player.HarvestedCredits = -10;
	CheckIs("efficiency: no credits", LegacyScoreClass::Efficiency(&player), Model(0.0f, build));
	CheckIs("efficiency: 28", Model(0.0f, build), 28);

	// From the enemy's side: itself only (remaining 10, lost 10).
	enemy.StartingCredits = 100;
	enemy.Balance = 100;
	CheckIs("efficiency: the enemy alone", LegacyScoreClass::Efficiency(&enemy), Model(1.0f, 0.5f));

	// Nothing at all: 0.
	friendly.Allies = 0;
	player.Allies = 0;
	player.ActiveBuildingTypes.Total = 0;
	player.ActiveUnitTypes.Total = 0;
	player.TotalKilledBuildings = 0;
	player.HarvestedCredits = 0;
	CheckIs("efficiency: nothing", LegacyScoreClass::Efficiency(&player), 0);

	HouseClass::Array.Count = saved;
}

} // namespace

int main()
{
	TestEfficiency();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
