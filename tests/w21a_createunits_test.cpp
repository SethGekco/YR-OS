// MPGameModeClass::CreateUnits (wave 21a, foundation pass): the money for
// each house's starting units and the two slots that spend it. Expected
// values by hand from the disassembly of 0x5D6D80. The types counted are
// those that may start in multiplayer, that a country taking part owns
// and whose TechLevel the game's (10) reaches, BaseUnit's vehicles left
// out: here a 700 tank, a 302 buggy and a 200 soldier, 3 kinds and 1202
// credits; the average rounded to nearest is (3 / 2 + 1202) / 3 = 401, and
// with UnitCount 2 each house gets 802. The countries are taken from the
// houses' TypeIndex modulo 32 (34 is bit 2), a passive country's left out.
// VERIFIES 0x5D6D80
#include "w10a_world.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "rules/rulesclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <vector>

using namespace W10a;

namespace {

void Name(WideChar * out, char const * text)
{
	int i = 0;
	for (; text[i] != '\0'; ++i) {
		out[i] = static_cast<WideChar>(text[i]);
	}
	out[i] = 0;
}

// The two slots recorded: who was asked, with what, and the answers given.
struct Recorder : MPGameModeClass
{
	int FirstValidMapIndex() override { return 0; }
	int RandomHumanCountryIndex() override { return 0; }
	bool SpawnBaseUnits(HouseClass * house, unsigned unused) override
	{
		Based.push_back(house);
		Unused.push_back(unused);
		return house != RefuseBase;
	}
	bool GenerateStartingUnits(HouseClass * house, int & amount) override
	{
		Generated.push_back(house);
		Amounts.push_back(amount);
		amount -= Spend;
		return house != RefuseUnits;
	}
	void Reset()
	{
		Based.clear();
		Unused.clear();
		Generated.clear();
		Amounts.clear();
	}
	std::vector<HouseClass *> Based;
	std::vector<unsigned> Unused;
	std::vector<HouseClass *> Generated;
	std::vector<int> Amounts;
	HouseClass * RefuseBase = nullptr;
	HouseClass * RefuseUnits = nullptr;
	int Spend = 0;
};

UnitTypeClass * Vehicle(bool allowed, unsigned owners, int tech, int cost)
{
	auto * const type = new UnitTypeClass;
	type->AllowedToStartInMultiplayer = allowed;
	type->OwnerFlags = owners;
	type->TechLevel = tech;
	type->Cost = cost;
	return type;
}

InfantryTypeClass * Soldier(bool allowed, unsigned owners, int tech, int cost)
{
	auto * const type = new InfantryTypeClass;
	type->AllowedToStartInMultiplayer = allowed;
	type->OwnerFlags = owners;
	type->TechLevel = tech;
	type->Cost = cost;
	return type;
}

void TestCreate(World & world)
{
	// Countries: 1 (bit 1), 34 (bit 2 by the shift's modulo), 3 passive.
	HouseTypeClass first;
	first.TypeIndex = 1;
	HouseTypeClass second;
	second.TypeIndex = 34;
	HouseTypeClass passive;
	passive.TypeIndex = 3;
	passive.MultiplayPassive = true;
	HouseClass a;
	HouseClass b;
	HouseClass neutral;
	HouseClass watcher;
	a.Type = &first;
	b.Type = &second;
	neutral.Type = &passive;
	watcher.Type = &first;
	watcher.IsHumanPlayer = true;
	Name(watcher.UIName, "Bob");
	HouseClass * houses[4] = {&a, &neutral, &b, &watcher};
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 4;
	static NodeNameType node = {};
	Name(node.Name, "Bob");
	node.SpectatorFlag = 0xFFFFFFFFu;
	NodeNameType::Array.Clear();
	NodeNameType::Array.AddItem(&node);

	UnitTypeClass * vehicles[6] = {
		Vehicle(true, 1u << 1, 1, 700),     // counted
		Vehicle(true, 1u << 3, 1, 1000),    // only the passive country's
		Vehicle(false, 1u << 1, 1, 1000),   // may not start
		Vehicle(true, 1u << 2, 11, 1000),   // above the tech level
		Vehicle(true, 1u << 2, 1, 5000),    // a BaseUnit
		Vehicle(true, 1u << 2, 10, 302),    // counted (the level reached)
	};
	InfantryTypeClass * soldiers[3] = {
		Soldier(true, 1u << 1, 1, 200),     // counted
		Soldier(true, 1u << 3, 1, 1000),    // only the passive country's
		Soldier(false, 1u << 2, 1, 1000),   // may not start
	};
	LentArray<UnitTypeClass *> lentUnits(UnitTypeClass::Array, vehicles, 6);
	LentArray<InfantryTypeClass *> lentInfantry(InfantryTypeClass::Array, soldiers, 3);
	RulesClass::Instance->BaseUnit.Clear();
	RulesClass::Instance->BaseUnit.AddItem(vehicles[4]);
	int const savedTech = Unsorted::TechLevel;
	Unsorted::TechLevel = 10;
	SessionClass::Instance.Config.UnitCount = 2;

	Recorder mode;
	a.FactoryProducedBuildingTypes.Increment(0);
	a.FactoryProducedUnitTypes.Increment(1);
	a.FactoryProducedInfantryTypes.Increment(2);
	a.FactoryProducedAircraftTypes.Increment(3);
	neutral.FactoryProducedUnitTypes.Increment(0);
	a.Balance = 0;
	b.Balance = 0;
	mode.Spend = 300;
	world.Scenario.Random = Randomizer{1234u};
	Check("true", mode.CreateUnits());
	Check("the two houses taking part, in order (passive and observer left out)",
		mode.Based == std::vector<HouseClass *>{&a, &b} && mode.Generated == std::vector<HouseClass *>{&a, &b});
	Check("the base slot given 0 for its unread argument", mode.Unused == std::vector<unsigned>{0u, 0u});
	Check("802 each: (1 + 1202) / 3 * 2", mode.Amounts == std::vector<int>{802, 802});
	Check("what is left given as money", a.Balance == 502 && b.Balance == 502);
	Check("the four counters cleared", a.FactoryProducedBuildingTypes.GetItemCount(0) == 0
		&& a.FactoryProducedUnitTypes.GetItemCount(1) == 0 && a.FactoryProducedInfantryTypes.GetItemCount(2) == 0
		&& a.FactoryProducedAircraftTypes.GetItemCount(3) == 0 && a.FactoryProducedUnitTypes.Total == 0);
	Check("a passive house's left alone", neutral.FactoryProducedUnitTypes.GetItemCount(0) == 1);
	Randomizer drawn{1234u};
	drawn.RandomRanged(0, 0xFFFF);
	Check("one number drawn for the log", world.Scenario.Random.Next1 == drawn.Next1
		&& world.Scenario.Random.Next2 == drawn.Next2);

	// All spent and more: no money given (nor taken).
	mode.Reset();
	mode.Spend = 900;
	a.Balance = 0;
	b.Balance = 0;
	Check("overspent: true", mode.CreateUnits());
	Check("overspent: no money", a.Balance == 0 && b.Balance == 0);

	// No units wanted: 0 for each, the slots still asked.
	mode.Reset();
	mode.Spend = 0;
	SessionClass::Instance.Config.UnitCount = 0;
	Check("no units: true", mode.CreateUnits());
	Check("no units: 0 each, both asked", mode.Amounts == std::vector<int>{0, 0});
	Check("no units: no money", a.Balance == 0 && b.Balance == 0);

	// Nothing to count (every type out of reach): one kind of nothing, 0.
	SessionClass::Instance.Config.UnitCount = 5;
	Unsorted::TechLevel = 0;
	mode.Reset();
	Check("no kinds: true", mode.CreateUnits());
	Check("no kinds: 0 each", mode.Amounts == std::vector<int>{0, 0});
	Unsorted::TechLevel = 10;

	// A slot answering false ends it there, false, nothing logged.
	world.Scenario.Random = Randomizer{1234u};
	mode.Reset();
	mode.RefuseBase = &a;
	Check("base refused: false", !mode.CreateUnits());
	Check("base refused: the units not asked, the next house not reached",
		mode.Based == std::vector<HouseClass *>{&a} && mode.Generated.empty());
	Randomizer untouched{1234u};
	Check("base refused: nothing drawn", world.Scenario.Random.Next1 == untouched.Next1
		&& world.Scenario.Random.Next2 == untouched.Next2);
	mode.Reset();
	mode.RefuseBase = nullptr;
	mode.RefuseUnits = &a;
	mode.Spend = 0;
	a.Balance = 0;
	a.FactoryProducedUnitTypes.Increment(1);
	Check("units refused: false", !mode.CreateUnits());
	Check("units refused: no money, counters kept, the next house not reached", a.Balance == 0
		&& a.FactoryProducedUnitTypes.GetItemCount(1) == 1 && mode.Based == std::vector<HouseClass *>{&a});

	RulesClass::Instance->BaseUnit.Clear();
	NodeNameType::Array.Clear();
	SessionClass::Instance.Config.UnitCount = 0;
	Unsorted::TechLevel = savedTech;
	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	// The types are left made (their destructors would take them out of
	// the lent arrays).
}

} // namespace

int main()
{
	static World world;
	TestCreate(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w21a_createunits: all passed\n");
	return 0;
}
