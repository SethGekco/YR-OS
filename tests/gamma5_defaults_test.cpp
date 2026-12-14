// Library Gamma 5 (Ares 0.5), part B: the nine keys whose default became
// their global's last read value. In series 1 to 4 a side or weapon without
// the key takes rulesmd.ini's (the values the rules INI's read leaves); in
// series 5 the live global (after the game mode and the map).

#include "w12n_common.h"
#include "fakes.h"

#include "bomb/bombclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma5.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "side/sideclass.h"
#include "types/warheadtypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

InfantryTypeClass & Soldier(char const * id)
{
	InfantryTypeClass & type = *new InfantryTypeClass; // kept: types outlive the arrays they are lent to
	std::strcpy(type.ID, id);
	return type;
}

void TestDefaults()
{
	RulesClass * const savedRules = RulesClass::Instance;
	CCINIClass * const savedIni = CCINIClass::INI_Rules;
	static RulesClass rules;
	RulesClass::Instance = &rules;
	CCINIClass rulesmd;
	CCINIClass map;
	CCINIClass::INI_Rules = &rulesmd;

	InfantryTypeClass & spy = Soldier("G5SPY");
	InfantryTypeClass & later = Soldier("G5LATER");
	InfantryTypeClass & crew = Soldier("G5CREW");
	InfantryTypeClass & tech = Soldier("G5TECH");
	InfantryTypeClass & own = Soldier("G5OWN");
	InfantryTypeClass * infantry[5] = {&spy, &later, &crew, &tech, &own};
	LentArray<InfantryTypeClass *> lentInfantry(InfantryTypeClass::Array, infantry, 5);
	BuildingTypeClass & wall = *new BuildingTypeClass; // kept
	std::strcpy(wall.ID, "G5WALL");
	WarheadTypeClass & first = *new WarheadTypeClass("G5IVANWH"); // kept
	WarheadTypeClass & mapped = *new WarheadTypeClass("G5MAPWH"); // kept

	SideClass sides[2];
	std::strcpy(sides[0].ID, "G5Allied");
	std::strcpy(sides[1].ID, "G5Soviet");
	SideClass * items[2] = {&sides[0], &sides[1]};
	LentArray<SideClass *> lentSides(SideClass::Array, items, 2);
	CCINIClass sideIni;
	sideIni.WriteString("G5Soviet", "DefaultDisguise", "G5OWN");

	auto const rulesmdValues = [&]() {
		rules.AlliedDisguise = &spy;
		rules.SovietDisguise = &spy;
		rules.ThirdDisguise = &spy;
		rules.AlliedCrew = &crew;
		rules.SovietCrew = &crew;
		rules.ThirdCrew = &crew;
		rules.Technician = &tech;
		rules.AlliedSurvivorDivisor = 300;
		rules.SovietSurvivorDivisor = 300;
		rules.ThirdSurvivorDivisor = 300;
		rules.AlliedBaseDefenses.Clear();
		rules.AlliedBaseDefenses.AddItem(&wall);
		rules.ThirdBaseDefenses.Clear();
		rules.ThirdBaseDefenses.AddItem(&wall);
		rules.ThirdBaseDefenseCounts.Clear();
		rules.ThirdBaseDefenseCounts.AddItem(1);
		rules.ThirdBaseDefenseCounts.AddItem(2);
		rules.ThirdBaseDefenseCounts.AddItem(3);
		rules.IvanWarhead = &first;
		rules.IvanDamage = 100;
		rules.IvanTimedDelay = 450;
		rules.IvanIconFlickerRate = 8;
	};
	auto const mapValues = [&]() { // the game mode's or the map's
		rules.AlliedDisguise = &later;
		rules.AlliedCrew = &later;
		rules.Technician = &later;
		rules.SovietSurvivorDivisor = 50;
		rules.AlliedBaseDefenses.Clear();
		rules.ThirdBaseDefenseCounts.Clear();
		rules.IvanWarhead = &mapped;
		rules.IvanDamage = 77;
		rules.IvanTimedDelay = 90;
		rules.IvanIconFlickerRate = 3;
	};

	// Series 4: rulesmd.ini's.
	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	rulesmdValues();
	Check("gamma4: before a read, none (the live global)", Library::Gamma1::Default_Disguise(0) == nullptr
		&& Library::Gamma1::Bomb_Damage(nullptr, 77) == 77);
	Library::Gamma5::Rules_Read(&rules, &rulesmd);
	mapValues();
	Library::Gamma5::Rules_Read(&rules, &map); // not the rules INI: not kept
	Library::Gamma1::Read_Sides(&sideIni);
	Check("gamma4: rulesmd.ini's disguise", Library::Gamma1::Default_Disguise(0) == &spy
		&& Library::Gamma1::Default_Disguise(5) == &spy);
	Check("gamma4: a side's own key first", Library::Gamma1::Default_Disguise(1) == &own);
	Check("gamma4: rulesmd.ini's crew, the Technician past the third", Library::Gamma1::Crew(0) == &crew
		&& Library::Gamma1::Crew(3) == &tech);
	int divisor = 0;
	Check("gamma4: rulesmd.ini's divisor; none past the third", Library::Gamma5::First_Divisor(1, &divisor)
		&& divisor == 300 && !Library::Gamma5::First_Divisor(3, &divisor));
	Check("gamma4: rulesmd.ini's defences", Library::Gamma1::Base_Defenses(0) == 1
		&& Library::Gamma1::Base_Defense(0, 0) == &wall && Library::Gamma1::Base_Defenses(4) == 1
		&& Library::Gamma1::Base_Defenses(1) == 0);
	Check("gamma4: rulesmd.ini's counts; none past the third", Library::Gamma1::Counts_Answer(2)
		&& Library::Gamma1::Base_Defense_Count(2, 1) == 2 && Library::Gamma1::Base_Defense_Count(2, 3) == 0
		&& !Library::Gamma1::Counts_Answer(3));
	Check("gamma4: rulesmd.ini's bomb warhead and damage", Library::Gamma1::Bomb_Warhead(nullptr, &mapped) == &first
		&& Library::Gamma1::Bomb_Damage(nullptr, 77) == 100);
	BombClass * const bomb = new BombClass; // kept
	bomb->PlantingFrame = 1000;
	bomb->DetonationFrame = 1090; // gamemd's Plant: the live delay
	Library::Gamma1::Note_Bomb_Weapon(nullptr);
	Library::Gamma1::Arm_Bomb(bomb);
	Check("gamma4: rulesmd.ini's bomb delay", bomb->DetonationFrame == 1450);

	// Series 5: the live global (none here: the callers read it).
	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	rulesmdValues();
	Library::Gamma5::Rules_Read(&rules, &rulesmd);
	mapValues();
	Library::Gamma1::Read_Sides(&sideIni);
	Check("gamma5: no disguise, crew, defences or counts of its own", Library::Gamma1::Default_Disguise(0) == nullptr
		&& Library::Gamma1::Crew(0) == nullptr && Library::Gamma1::Base_Defenses(0) == -1
		&& !Library::Gamma1::Counts_Answer(2) && !Library::Gamma5::First_Divisor(1, &divisor));
	Check("gamma5: a side's own key still", Library::Gamma1::Default_Disguise(1) == &own);
	Check("gamma5: the live bomb warhead and damage", Library::Gamma1::Bomb_Warhead(nullptr, &mapped) == &mapped
		&& Library::Gamma1::Bomb_Damage(nullptr, 77) == 77);
	bomb->DetonationFrame = 1090;
	Library::Gamma1::Arm_Bomb(bomb);
	Check("gamma5: the live bomb delay", bomb->DetonationFrame == 1090);

	// No Gamma series: nothing.
	Library::Clear();
	rulesmdValues();
	Library::Gamma5::Rules_Read(&rules, &rulesmd);
	Check("not chosen: none", Library::Gamma5::First_Crew(0) == nullptr && Library::Gamma5::Ivan_Damage(77) == 77);
	Library::Clear();
	rules.AlliedBaseDefenses.Clear();
	rules.ThirdBaseDefenses.Clear();
	rules.ThirdBaseDefenseCounts.Clear();
	RulesClass::Instance = savedRules;
	CCINIClass::INI_Rules = savedIni;
}

} // namespace

int main()
{
	World & world = *new World; // kept
	(void)world;
	TestDefaults();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
