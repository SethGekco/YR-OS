// Library Beta 3 (NPatch AE): its choosing, and the side sections that
// replace the fourth side's keys (Adding_a_new_Side.htm): read for any of
// sides 0 to 5, answered for their side, and the Fourth* keys no longer
// asked.

#include "w10a_world.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/alpha3.h"
#include "library/alpha7.h"
#include "library/beta2.h"
#include "library/beta3.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "side/sideclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

void TestChoosing()
{
	Library::Clear();
	Library::Select(Library::Id::Beta3);
	Check("beta3: series 3, with SE's and 1.10's", Library::Beta_Series() == 3 && Library::Alpha_Series() == 8
		&& Library::Beta2::In_Series() && Library::Beta3::In_Series());
	Library::Select(Library::Id::Beta2);
	Check("Beta 2 chosen: replaces it", Library::Beta_Series() == 2 && !Library::Beta3::In_Series());
	Check("named Beta3", Library::Find("Beta3") == Library::Id::Beta3
		&& std::strcmp(Library::Name(Library::Id::Beta3), "Beta3") == 0);
	Library::Clear();
	Check("cleared: none", Library::Beta_Series() == 0 && !Library::Beta3::In_Series());
}

void TestSides()
{
	SideClass sides[7];
	char const * const names[7] = {"GDI", "Nod", "ThirdSide", "FourthSide", "FifthSide", "SixthSide", "Seventh"};
	SideClass * sideItems[7];
	for (int index = 0; index < 7; ++index) {
		std::strcpy(sides[index].ID, names[index]);
		sideItems[index] = &sides[index];
	}
	LentArray<SideClass *> lentSides(SideClass::Array, sideItems, 7);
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
	ini.WriteString("FourthSide", "SurvivorDivisor", "100");
	ini.WriteString("FourthSide", "Disguise", "FSOLD");
	ini.WriteString("FourthSide", "Crew", "FSOLD");
	ini.WriteString("FourthSide", "BaseDefenseCounts", "30,15,10");
	ini.WriteString("FourthSide", "BaseDefenses", "FACAN, FASAM,NOSUCH");
	ini.WriteString("FourthSide", "ParaDropNum", "8");
	ini.WriteString("FourthSide", "ParaDropInf", "FSOLD");
	ini.WriteString("GDI", "Disguise", "E1");
	ini.WriteString("GDI", "BaseDefenses", "FASAM");
	ini.WriteString("SixthSide", "Crew", "E1");
	ini.WriteString("Seventh", "Crew", "E1");
	// The fourth side's old keys.
	ini.WriteString("General", "FourthCrew", "E1");
	ini.WriteString("General", "FourthSurvivorDivisor", "100");
	ini.WriteString("General", "FourthDisguise", "E1");
	ini.WriteString("General", "FthParaDropInf", "E1");
	ini.WriteString("General", "FthParaDropNum", "2");

	Library::Clear();
	Library::Select(Library::Id::Beta2);
	Library::Read_General(&ini);
	Check("beta2: no side sections", Library::Beta3::Crew(3) == nullptr && Library::Beta3::Base_Defenses(3) == -1);
	Check("beta2: the fourth side's keys", Library::Alpha3::Fourth_Crew(3) == &engineer
		&& Library::Alpha7::Fourth_Disguise(3) == &engineer);

	Library::Clear();
	Library::Select(Library::Id::Beta3);
	Library::Read_General(&ini);
	Check("crew: the fourth side's section", Library::Beta3::Crew(3) == &soldier
		&& Library::Alpha3::Fourth_Crew(3) == &soldier);
	Check("crew: the sixth side's; past the sixth none", Library::Beta3::Crew(5) == &engineer
		&& Library::Beta3::Crew(6) == nullptr && Library::Beta3::Crew(0) == nullptr);
	Check("disguise: any side's own; FourthDisguise no longer", Library::Beta3::Disguise(3) == &soldier
		&& Library::Beta3::Disguise(0) == &engineer && Library::Beta3::Disguise(1) == nullptr
		&& Library::Alpha7::Fourth_Disguise(3) == nullptr);
	Check("counts: per difficulty, 0 past the list", Library::Alpha3::Fourth_Counts_Answer(3)
		&& Library::Alpha3::Fourth_Base_Defense_Count(3, 0) == 30 && Library::Alpha3::Fourth_Base_Defense_Count(3, 2) == 10
		&& Library::Alpha3::Fourth_Base_Defense_Count(3, 3) == 0 && !Library::Alpha3::Fourth_Counts_Answer(0));
	Check("defences: the side's list, a name that is no type null", Library::Alpha3::Fourth_Base_Defenses(3) == 3
		&& Library::Alpha3::Fourth_Base_Defense(3, 0) == &cannon && Library::Alpha3::Fourth_Base_Defense(3, 1) == &sam
		&& Library::Alpha3::Fourth_Base_Defense(3, 2) == nullptr);
	Check("defences: an existing side's own", Library::Alpha3::Fourth_Base_Defenses(0) == 1
		&& Library::Alpha3::Fourth_Base_Defense(0, 0) == &sam && Library::Alpha3::Fourth_Base_Defenses(1) == -1);
	DynamicVectorClass<InfantryTypeClass *> kinds;
	DynamicVectorClass<int> numbers;
	Check("paradrop: the side's lists", Library::Beta3::Para_Drop(3, kinds, numbers) && kinds.Count == 1
		&& kinds.Items[0] == &soldier && numbers.Items[0] == 8);
	kinds.Clear();
	numbers.Clear();
	Check("paradrop: FthParaDrop* no longer; no section none", !Library::Alpha7::Fourth_Para_Drop(3, kinds, numbers)
		&& !Library::Beta3::Para_Drop(1, kinds, numbers) && kinds.Count == 0);
	Check("survivors: FourthSurvivorDivisor no longer", Library::Alpha3::Fourth_Survivors(3) == -1);

	CCINIClass uneven;
	uneven.WriteString("Nod", "ParaDropInf", "FSOLD,E1");
	uneven.WriteString("Nod", "ParaDropNum", "3");
	Library::Read_General(&uneven);
	Check("paradrop: lists of other lengths drop none", Library::Beta3::Para_Drop(1, kinds, numbers)
		&& kinds.Count == 0);
	Check("a later read without a key keeps it", Library::Beta3::Crew(3) == &soldier);
	Library::Clear();
	Check("cleared: none", Library::Beta3::Crew(3) == nullptr);
}

void TestSurvivors()
{
	class Refunding : public BuildingTypeClass
	{
	public:
		int GetRefund(HouseClass *, bool) const override { return Refund; }
		int Refund = 0;
	};
	SideClass sides[4];
	char const * const names[4] = {"GDI", "Nod", "ThirdSide", "FourthSide"};
	SideClass * sideItems[4];
	for (int index = 0; index < 4; ++index) {
		std::strcpy(sides[index].ID, names[index]);
		sideItems[index] = &sides[index];
	}
	LentArray<SideClass *> lentSides(SideClass::Array, sideItems, 4);
	static Refunding type;
	static HouseClass house;
	FakeBuilding building;
	building.Type = &type;
	building.Owner = &house;
	type.Crewed = true;
	RulesClass::Instance->AlliedSurvivorDivisor = 200;

	CCINIClass ini;
	ini.WriteString("FourthSide", "SurvivorDivisor", "100");
	ini.WriteString("GDI", "SurvivorDivisor", "500");
	ini.WriteString("Nod", "SurvivorDivisor", "0");
	Library::Clear();
	Library::Select(Library::Id::Beta3);
	Library::Read_General(&ini);
	house.SideIndex = 3;
	type.Refund = 350;
	Check("side 3: 350 / 100", Library::Beta3::Survivors(&building) == 3 && building.BuildingClass::GetCrewCount() == 3);
	building.HasBeenCaptured = true;
	Check("side 3 captured: 350 / 200", building.BuildingClass::GetCrewCount() == 1);
	building.HasBeenCaptured = false;
	type.Refund = 9000;
	Check("side 3: at most five", building.BuildingClass::GetCrewCount() == 5);
	house.SideIndex = 0;
	type.Refund = 1000;
	Check("an existing side's own divisor: 1000 / 500", building.BuildingClass::GetCrewCount() == 2);
	house.SideIndex = 1;
	Check("a divisor of 0: none", building.BuildingClass::GetCrewCount() == 0);
	house.SideIndex = 2;
	Check("no key: gamemd's", Library::Beta3::Survivors(&building) == -1);
	Library::Clear();
	house.SideIndex = 0;
	Check("cleared: gamemd's 1000 / 200", building.BuildingClass::GetCrewCount() == 5);
	Retire(building);
}

} // namespace

int main()
{
	static World world;
	TestChoosing();
	TestSides();
	TestSurvivors();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
