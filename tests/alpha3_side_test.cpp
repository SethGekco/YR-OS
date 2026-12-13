// Library Alpha 3's fourth side (RockPatch 1.06): the keys of
// src/library/alpha3.cpp, read and answered. The game functions that ask
// them have their fourth-side cases in their own tests (w7u_techno for the
// crew, w13a_destory for the survivors, w18m_housebase for the defences,
// w12m_basenodes for the defence counts).
//
// Expected values from the RockPatch 1.06 help (4thside.htm,
// tags_general.htm, tags_ai.htm) and the modelled choices in
// docs/LIBRARIES.md.
#include "alpha3_side.h"
#include "w10a_world.h"

#include "buildingtype/buildingtypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/alpha2.h"
#include "super/superweapontypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

bool Nothing_Answers()
{
	return !Library::Alpha3::Fourth_Counts_Answer(3) && Library::Alpha3::Fourth_Crew(3) == nullptr
		&& Library::Alpha3::Fourth_Survivors(3) == -1 && Library::Alpha3::Fourth_Base_Defenses(3) == -1;
}

void TestRead()
{
	// Kept: types outlive the arrays they are lent to (and a type freed
	// at exit would tell the rules, gone by then).
	InfantryTypeClass & crew = *new InfantryTypeClass;
	BuildingTypeClass & wall = *new BuildingTypeClass;
	BuildingTypeClass & tower = *new BuildingTypeClass;
	std::strcpy(crew.ID, "FCREW");
	std::strcpy(wall.ID, "FWALL");
	std::strcpy(tower.ID, "FTOWER");
	InfantryTypeClass * infantry[1] = {&crew};
	BuildingTypeClass * buildings[2] = {&wall, &tower};
	LentArray<InfantryTypeClass *> lentInfantry(InfantryTypeClass::Array, infantry, 1);
	LentArray<BuildingTypeClass *> lentBuildings(BuildingTypeClass::Array, buildings, 2);

	// Not chosen, or Alpha 2: the keys are not read.
	Library::Clear();
	CCINIClass ini;
	ini.WriteString("General", "FourthCrew", "FCREW");
	ini.WriteString("General", "FourthSurvivorDivisor", "100");
	ini.WriteString("General", "FourthBaseDefenseCounts", "25,22,6");
	ini.WriteString("AI", "FourthBaseDefenses", "FTOWER,NOSUCH,FWALL");
	Library::Read_General(&ini);
	Check("not chosen: nothing answers", Nothing_Answers());
	Library::Select(Library::Id::Alpha2);
	Library::Read_General(&ini);
	Check("alpha2: the 1.06 keys not read", Nothing_Answers());

	Library::Clear();
	Library::Select(Library::Id::Alpha3);
	Check("alpha3, nothing read: nothing answers", Nothing_Answers() && Library::Alpha_Series() == 3);
	Library::Read_General(&ini);
	Check("counts: side 3 only", Library::Alpha3::Fourth_Counts_Answer(3) && !Library::Alpha3::Fourth_Counts_Answer(2)
		&& !Library::Alpha3::Fourth_Counts_Answer(4) && !Library::Alpha3::Fourth_Counts_Answer(-1));
	Check("counts: per difficulty, 0 past the list", Library::Alpha3::Fourth_Base_Defense_Count(3, 0) == 25
		&& Library::Alpha3::Fourth_Base_Defense_Count(3, 1) == 22 && Library::Alpha3::Fourth_Base_Defense_Count(3, 2) == 6
		&& Library::Alpha3::Fourth_Base_Defense_Count(3, 3) == 0 && Library::Alpha3::Fourth_Base_Defense_Count(3, -1) == 0);
	Check("crew: side 3's type", Library::Alpha3::Fourth_Crew(3) == &crew && Library::Alpha3::Fourth_Crew(2) == nullptr
		&& Library::Alpha3::Fourth_Crew(0) == nullptr);
	Check("survivors: one for side 3", Library::Alpha3::Fourth_Survivors(3) == 1
		&& Library::Alpha3::Fourth_Survivors(2) == -1);
	Check("defences: three names, one no type", Library::Alpha3::Fourth_Base_Defenses(3) == 3
		&& Library::Alpha3::Fourth_Base_Defenses(1) == -1 && Library::Alpha3::Fourth_Base_Defense(3, 0) == &tower
		&& Library::Alpha3::Fourth_Base_Defense(3, 1) == nullptr && Library::Alpha3::Fourth_Base_Defense(3, 2) == &wall
		&& Library::Alpha3::Fourth_Base_Defense(3, 3) == nullptr && Library::Alpha3::Fourth_Base_Defense(3, -1) == nullptr);

	// A later rules file without the keys keeps them; one with them
	// replaces them.
	CCINIClass none;
	none.WriteString("General", "Other", "1");
	Library::Read_General(&none);
	Check("a later read without the keys keeps them", Library::Alpha3::Fourth_Crew(3) == &crew
		&& Library::Alpha3::Fourth_Survivors(3) == 1 && Library::Alpha3::Fourth_Base_Defense_Count(3, 0) == 25
		&& Library::Alpha3::Fourth_Base_Defenses(3) == 3);
	CCINIClass later;
	later.WriteString("General", "FourthCrew", "fcrew");
	later.WriteString("General", "FourthSurvivorDivisor", "0");
	later.WriteString("General", "FourthBaseDefenseCounts", "4");
	later.WriteString("AI", "FourthBaseDefenses", "fwall");
	Library::Read_General(&later);
	Check("crew: the name in any case", Library::Alpha3::Fourth_Crew(3) == &crew);
	Check("survivors: divisor 0 gives none", Library::Alpha3::Fourth_Survivors(3) == 0);
	Check("counts: one number, the others 0", Library::Alpha3::Fourth_Base_Defense_Count(3, 0) == 4
		&& Library::Alpha3::Fourth_Base_Defense_Count(3, 1) == 0);
	Check("defences: the new list", Library::Alpha3::Fourth_Base_Defenses(3) == 1
		&& Library::Alpha3::Fourth_Base_Defense(3, 0) == &wall);
	CCINIClass unknown;
	unknown.WriteString("General", "FourthCrew", "NOSUCH");
	Library::Read_General(&unknown);
	Check("crew: a name that is no type answers none", Library::Alpha3::Fourth_Crew(3) == nullptr);

	// Alpha 2 chosen in its place: the keys are kept but nothing answers.
	Library::Select(Library::Id::Alpha2);
	Check("alpha2 in its place: nothing answers", Nothing_Answers());
	Library::Select(Library::Id::Alpha3);
	Check("alpha3 again: the keys answer", Library::Alpha3::Fourth_Survivors(3) == 0);
	Library::Clear();
	Library::Select(Library::Id::Alpha3);
	Check("cleared: nothing answers", Nothing_Answers());
	Library::Clear();
}

void TestInherited()
{
	// Series 3 keeps the 1.05 fourth-side key (FourthPowerPlant).
	BuildingTypeClass & plant = *new BuildingTypeClass; // kept
	std::strcpy(plant.ID, "FPOWER");
	BuildingTypeClass * buildings[1] = {&plant};
	LentArray<BuildingTypeClass *> lent(BuildingTypeClass::Array, buildings, 1);
	Library::Clear();
	Library::Select(Library::Id::Alpha3);
	CCINIClass ini;
	ini.WriteString("General", "FourthPowerPlant", "FPOWER");
	Library::Read_General(&ini);
	Check("alpha3 keeps FourthPowerPlant", Library::Alpha2::Fourth_Power_Plant(3) == &plant);
	Library::Clear();
}

} // namespace

// The superweapons' 1.06 keys (airstrike.htm, firesw.htm, animsw.htm,
// aitargeting.htm): kept by the type's ID; a later read without a key
// keeps it; a later Type= of another kind ends the clone.
void TestSupers()
{
	SuperWeaponTypeClass & type = *new SuperWeaponTypeClass;
	std::strcpy(type.ID, "A3SPY");
	CCINIClass ini;
	ini.WriteString("A3SPY", "Type", "newspyplane");
	ini.WriteString("A3SPY", "SpyPlanesNum", "4");
	ini.WriteString("A3SPY", "IsAirstrike", "yes");
	ini.WriteString("A3SPY", "EvaReady", "EVA_A3Ready");
	ini.WriteString("A3SPY", "AITargetingType", "6");
	Library::Clear();
	Library::Select(Library::Id::Alpha2);
	Library::Read_Super_Weapon_Type(&type, &ini);
	Check("supers, alpha2: no 1.06 clone", !Library::Alpha3::Is_Clone(&type)
		&& Library::Alpha3::AI_Kind(&type) == -1
		&& std::strcmp(Library::Alpha2::Eva_Ready(&type, "x"), "x") == 0);
	Library::Clear();
	Library::Select(Library::Id::Alpha3);
	Library::Read_Super_Weapon_Type(&type, &ini);
	Check("supers: a spy plane clone (any case)", Library::Alpha3::Is_Spy_Plane_Clone(&type)
		&& !Library::Alpha3::Is_Fire_Clone(&type) && !Library::Alpha3::Is_Animation_Clone(&type));
	Check("supers: its number, an airstrike, the AI's paradrop way", Library::Alpha3::Spy_Planes_Num(&type, 3) == 4
		&& Library::Alpha3::Is_Airstrike(&type) && Library::Alpha3::AI_Kind(&type) == 5);
	Check("supers: Alpha 2's EvaReady applies to the clone",
		std::strcmp(Library::Alpha2::Eva_Ready(&type, "x"), "EVA_A3Ready") == 0);
	CCINIClass later;
	later.WriteString("A3SPY", "Name", "Later");
	Library::Read_Super_Weapon_Type(&type, &later);
	Check("supers: a later read without the keys keeps them", Library::Alpha3::Is_Spy_Plane_Clone(&type)
		&& Library::Alpha3::Spy_Planes_Num(&type, 3) == 4 && Library::Alpha3::Is_Airstrike(&type));
	later.WriteString("A3SPY", "Type", "Fire");
	Library::Read_Super_Weapon_Type(&type, &later);
	Check("supers: Type=Fire turns it to a fire clone", Library::Alpha3::Is_Fire_Clone(&type)
		&& !Library::Alpha3::Is_Spy_Plane_Clone(&type) && Library::Alpha3::Spy_Planes_Num(&type, 3) == 3
		&& !Library::Alpha3::Is_Airstrike(&type));
	later.WriteString("A3SPY", "Type", "MultiMissile");
	Library::Read_Super_Weapon_Type(&type, &later);
	Check("supers: a stock Type= ends the clone", !Library::Alpha3::Is_Clone(&type)
		&& Library::Alpha3::AI_Kind(&type) == -1);
	Library::Clear();
	Check("supers: cleared", !Library::Alpha3::Is_Clone(&type));
}

int main()
{
	TestRead();
	TestInherited();
	TestSupers();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
