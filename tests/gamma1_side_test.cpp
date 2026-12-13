// Library Gamma 1 (Ares 0.1), part g: the side sections' DefaultDisguise=,
// Crew=, SurvivorDivisor=, AI.BaseDefenses=, AI.BaseDefenseCounts=,
// ParaDrop.Types= and ParaDrop.Num= for any number of sides, and the
// country sections' RandomSelectionWeight= and AI.PowerPlants=.

#include "w10a_world.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/alpha3.h"
#include "library/beta3.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"
#include "side/sideclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

void TestSides()
{
	SideClass sides[5];
	char const * const names[5] = {"GDI", "Nod", "ThirdSide", "FourthSide", "FifthSide"};
	SideClass * sideItems[5];
	for (int index = 0; index < 5; ++index) {
		std::strcpy(sides[index].ID, names[index]);
		sideItems[index] = &sides[index];
	}
	LentArray<SideClass *> lentSides(SideClass::Array, sideItems, 5);
	InfantryTypeClass & soldier = *new InfantryTypeClass; // kept: types outlive the arrays they are lent to
	std::strcpy(soldier.ID, "FSOLD");
	InfantryTypeClass & engineer = *new InfantryTypeClass;
	std::strcpy(engineer.ID, "E1");
	InfantryTypeClass * infantry[2] = {&soldier, &engineer};
	LentArray<InfantryTypeClass *> lentInfantry(InfantryTypeClass::Array, infantry, 2);
	BuildingTypeClass & cannon = *new BuildingTypeClass;
	std::strcpy(cannon.ID, "FACAN");
	BuildingTypeClass & sam = *new BuildingTypeClass;
	std::strcpy(sam.ID, "FASAM");
	BuildingTypeClass * buildings[2] = {&cannon, &sam};
	LentArray<BuildingTypeClass *> lentBuildings(BuildingTypeClass::Array, buildings, 2);

	CCINIClass ini;
	ini.WriteString("FifthSide", "DefaultDisguise", "FSOLD");
	ini.WriteString("FifthSide", "Crew", "FSOLD");
	ini.WriteString("FifthSide", "AI.BaseDefenseCounts", "30,15,10");
	ini.WriteString("FifthSide", "AI.BaseDefenses", "FACAN, FASAM,NOSUCH");
	ini.WriteString("GDI", "DefaultDisguise", "E1");
	ini.WriteString("GDI", "AI.BaseDefenses", "FASAM");
	// NPatch's keys are not Ares's.
	ini.WriteString("Nod", "Disguise", "FSOLD");
	ini.WriteString("Nod", "Crew", "NOSUCH");
	ini.WriteString("Nod", "BaseDefenses", "FACAN");

	Library::Clear();
	Library::Select(Library::Id::Beta3);
	Library::Read_General(&ini);
	Check("beta3: not read", Library::Gamma1::Crew(4) == nullptr && Library::Gamma1::Default_Disguise(0) == nullptr);

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Library::Read_General(&ini);
	Check("crew: any side's own, the fifth too", Library::Gamma1::Crew(4) == &soldier
		&& Library::Alpha3::Fourth_Crew(4) == &soldier && Library::Gamma1::Crew(0) == nullptr);
	Check("crew: a name that is no type none", Library::Gamma1::Crew(1) == nullptr
		&& Library::Alpha3::Fourth_Crew(1) == nullptr);
	Check("disguise: any side's own; NPatch's Disguise= not read", Library::Gamma1::Default_Disguise(4) == &soldier
		&& Library::Gamma1::Default_Disguise(0) == &engineer && Library::Gamma1::Default_Disguise(1) == nullptr
		&& Library::Beta3::Disguise(1) == nullptr);
	Check("counts: per difficulty, 0 past the list", Library::Alpha3::Fourth_Counts_Answer(4)
		&& Library::Alpha3::Fourth_Base_Defense_Count(4, 0) == 30 && Library::Alpha3::Fourth_Base_Defense_Count(4, 2) == 10
		&& Library::Alpha3::Fourth_Base_Defense_Count(4, 3) == 0 && !Library::Alpha3::Fourth_Counts_Answer(0));
	Check("defences: the side's list, a name that is no type null", Library::Alpha3::Fourth_Base_Defenses(4) == 3
		&& Library::Alpha3::Fourth_Base_Defense(4, 0) == &cannon && Library::Alpha3::Fourth_Base_Defense(4, 1) == &sam
		&& Library::Alpha3::Fourth_Base_Defense(4, 2) == nullptr);
	Check("defences: an existing side's own; NPatch's not read", Library::Alpha3::Fourth_Base_Defenses(0) == 1
		&& Library::Alpha3::Fourth_Base_Defense(0, 0) == &sam && Library::Alpha3::Fourth_Base_Defenses(1) == -1);

	CCINIClass map;
	map.WriteString("FifthSide", "Crew", "E1");
	Library::Read_General(&map);
	Check("a map's key; a later read without a key keeps it", Library::Gamma1::Crew(4) == &engineer
		&& Library::Gamma1::Default_Disguise(4) == &soldier);
	Library::Clear();
	Check("cleared: none", Library::Gamma1::Crew(4) == nullptr && Library::Alpha3::Fourth_Base_Defenses(4) == -1);
}

void TestParaDrop()
{
	SideClass sides[4];
	char const * const names[4] = {"GDI", "Nod", "ThirdSide", "FourthSide"};
	SideClass * sideItems[4];
	for (int index = 0; index < 4; ++index) {
		std::strcpy(sides[index].ID, names[index]);
		sideItems[index] = &sides[index];
	}
	LentArray<SideClass *> lentSides(SideClass::Array, sideItems, 4);
	static HouseClass house;
	CCINIClass ini;
	ini.WriteString("FourthSide", "ParaDrop.Types", "FSOLD,HTNK");
	ini.WriteString("FourthSide", "ParaDrop.Num", "8,2");
	ini.WriteString("Nod", "ParaDrop.Num", "3");
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Library::Read_General(&ini);
	house.SideIndex = 3;
	Check("the side's lists: taken (no plane: none sent)", Library::Gamma1::Para_Drop(&house, -1, nullptr));
	house.SideIndex = 2;
	Check("no section: gamemd's", !Library::Gamma1::Para_Drop(&house, -1, nullptr));
	house.SideIndex = 1;
	RulesClass::Instance->SovParaDropInf.Clear();
	Check("only the numbers: with gamemd's types, of another length, none", Library::Gamma1::Para_Drop(&house, -1, nullptr));
	Check("no vehicles boarding outside a drop", !Library::Gamma1::Board_Units(nullptr, &house, 0, 2));
	Library::Clear();
	house.SideIndex = 3;
	Check("cleared: gamemd's", !Library::Gamma1::Para_Drop(&house, -1, nullptr));
	house.SideIndex = 0;
}

void TestSurvivors()
{
	class Refunding : public BuildingTypeClass
	{
	public:
		int GetRefund(HouseClass *, bool) const override { return Refund; }
		int Refund = 0;
	};
	SideClass sides[5];
	char const * const names[5] = {"GDI", "Nod", "ThirdSide", "FourthSide", "FifthSide"};
	SideClass * sideItems[5];
	for (int index = 0; index < 5; ++index) {
		std::strcpy(sides[index].ID, names[index]);
		sideItems[index] = &sides[index];
	}
	LentArray<SideClass *> lentSides(SideClass::Array, sideItems, 5);
	static Refunding type;
	static HouseClass house;
	FakeBuilding building;
	building.Type = &type;
	building.Owner = &house;
	type.Crewed = true;
	RulesClass::Instance->AlliedSurvivorDivisor = 200;

	CCINIClass ini;
	ini.WriteString("FifthSide", "SurvivorDivisor", "100");
	ini.WriteString("GDI", "SurvivorDivisor", "500");
	ini.WriteString("Nod", "SurvivorDivisor", "0");
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Library::Read_General(&ini);
	house.SideIndex = 4;
	type.Refund = 350;
	Check("the fifth side: 350 / 100", Library::Gamma1::Survivors(&building) == 3
		&& building.BuildingClass::GetCrewCount() == 3);
	building.HasBeenCaptured = true;
	Check("captured: 350 / 200", building.BuildingClass::GetCrewCount() == 1);
	building.HasBeenCaptured = false;
	type.Refund = 9000;
	Check("at most five", building.BuildingClass::GetCrewCount() == 5);
	house.SideIndex = 0;
	type.Refund = 1000;
	Check("an existing side's own divisor: 1000 / 500", building.BuildingClass::GetCrewCount() == 2);
	house.SideIndex = 1;
	Check("a divisor of 0: none", building.BuildingClass::GetCrewCount() == 0);
	house.SideIndex = 2;
	Check("no key: gamemd's", Library::Gamma1::Survivors(&building) == -1);
	Library::Clear();
	house.SideIndex = 0;
	Check("cleared: gamemd's 1000 / 200", building.BuildingClass::GetCrewCount() == 5);
	Retire(building);
}

void TestCountries()
{
	HouseTypeClass & heavy = *new HouseTypeClass; // kept, as the types above
	std::strcpy(heavy.ID, "Heavy");
	heavy.Multiplay = true;
	HouseTypeClass & none = *new HouseTypeClass;
	std::strcpy(none.ID, "Nobody");
	none.Multiplay = true;
	HouseTypeClass & solo = *new HouseTypeClass;
	std::strcpy(solo.ID, "Solo");
	solo.Multiplay = false;
	HouseTypeClass & plain = *new HouseTypeClass;
	std::strcpy(plain.ID, "Plain");
	plain.Multiplay = true;
	HouseTypeClass * countries[4] = {&heavy, &none, &solo, &plain};
	LentArray<HouseTypeClass *> lentCountries(HouseTypeClass::Array, countries, 4);
	BuildingTypeClass & power = *new BuildingTypeClass;
	std::strcpy(power.ID, "GAPOWR");
	power.Unbuildable = true;
	BuildingTypeClass & reactor = *new BuildingTypeClass;
	std::strcpy(reactor.ID, "NAPOWR");
	reactor.Unbuildable = true;
	BuildingTypeClass * buildings[2] = {&power, &reactor};
	LentArray<BuildingTypeClass *> lentBuildings(BuildingTypeClass::Array, buildings, 2);

	CCINIClass ini;
	ini.WriteString("Heavy", "RandomSelectionWeight", "3");
	ini.WriteString("Heavy", "AI.PowerPlants", "GAPOWR,NOSUCH,NAPOWR");
	ini.WriteString("Nobody", "RandomSelectionWeight", "0");
	ini.WriteString("Solo", "RandomSelectionWeight", "50");
	Library::Clear();
	Check("not chosen: gamemd's draw", Library::Gamma1::Random_Country() == -1);
	Library::Select(Library::Id::Gamma1);
	Library::Read_General(&ini);
	int drawn[4] = {};
	bool inRange = true;
	for (int i = 0; i < 4000; ++i) {
		int const country = SessionClass::Random_Side();
		if (country < 0 || country > 3) {
			inRange = false;
			break;
		}
		++drawn[country];
	}
	Check("only the Multiplay countries that weigh", inRange && drawn[1] == 0 && drawn[2] == 0
		&& drawn[0] + drawn[3] == 4000);
	Check("by weight: 3 to 1", drawn[0] > 2700 && drawn[0] < 3300);

	static HouseClass house;
	house.Type = &heavy;
	Check("power: none buildable, the first listed", Library::Gamma1::Ai_Power_Plant(&house, nullptr) == &power);
	reactor.Unbuildable = false;
	Check("power: the last listed the house can build", house.CanBuild(&reactor, false, false) != CanBuildResult::Buildable
		|| Library::Gamma1::Ai_Power_Plant(&house, nullptr) == &reactor);
	house.Type = &plain;
	Check("power: no key, gamemd's", Library::Gamma1::Ai_Power_Plant(&house, &reactor) == &reactor
		&& Library::Gamma1::Ai_Power_Plant(&house, nullptr) == nullptr);

	ini.WriteString("Plain", "RandomSelectionWeight", "0");
	ini.WriteString("Heavy", "RandomSelectionWeight", "0");
	Library::Read_General(&ini);
	Check("no country weighs: gamemd's draw", Library::Gamma1::Random_Country() == -1);
	Library::Clear();
	house.Type = nullptr;
}

} // namespace

int main()
{
	static World world;
	TestSides();
	TestParaDrop();
	TestSurvivors();
	TestCountries();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
