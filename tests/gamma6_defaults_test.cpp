// Library Gamma 6 (Ares 0.6): the 25 defaults that became their source's
// last read value. From the series a key came in to series 5 the default
// is rulesmd.ini's (the value the rules INI's read leaves); in series 6 the
// live global (after the game mode and the map). The fallbacks' hooks
// (Gamma 1's paradrop lists and parachute, Alpha 5's storm, Alpha 2's
// dominator and nuke, Gamma 2's kinds, gamemd's launches) are checked by
// the code review; Ai_Power_Plant and Chrono_Anim are run here.

#include "w12n_common.h"
#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "rules/rulesclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

void TestDefaults()
{
	RulesClass * const savedRules = RulesClass::Instance;
	CCINIClass * const savedIni = CCINIClass::INI_Rules;
	static RulesClass rules;
	RulesClass::Instance = &rules;
	CCINIClass rulesmd;
	CCINIClass map;
	CCINIClass::INI_Rules = &rulesmd;

	AnimTypeClass & chute = *new AnimTypeClass("G6CHUTE"); // kept: registered
	AnimTypeClass & mapChute = *new AnimTypeClass("G6MAPCHUTE"); // kept
	AnimTypeClass & placement = *new AnimTypeClass("G6PLACE"); // kept
	AnimTypeClass & mapPlacement = *new AnimTypeClass("G6MAPPLACE"); // kept
	BuildingTypeClass & plant = *new BuildingTypeClass; // kept
	BuildingTypeClass & mapPlant = *new BuildingTypeClass; // kept
	InfantryTypeClass & para = *new InfantryTypeClass; // kept
	InfantryTypeClass & mapPara = *new InfantryTypeClass; // kept
	std::strcpy(para.ID, "G6PARA");
	std::strcpy(mapPara.ID, "G6MAPPARA");

	auto const rulesmdValues = [&]() {
		rules.LightningDamage = 250;
		rules.DigSound = 7;
		rules.LightningPrintText = true;
		rules.Parachute = &chute;
		rules.ChronoPlacement = &placement;
		rules.GDIPowerPlant = &plant;
		rules.AllyParaDropInf.Clear();
		rules.AllyParaDropInf.AddItem(&para);
		rules.AllyParaDropNum.Clear();
		rules.AllyParaDropNum.AddItem(3);
	};
	auto const mapValues = [&]() { // the game mode's or the map's
		rules.LightningDamage = 90;
		rules.DigSound = 11;
		rules.LightningPrintText = false;
		rules.Parachute = &mapChute;
		rules.ChronoPlacement = &mapPlacement;
		rules.GDIPowerPlant = &mapPlant;
		rules.AllyParaDropInf.Clear();
		rules.AllyParaDropInf.AddItem(&mapPara);
		rules.AllyParaDropNum.Clear();
		rules.AllyParaDropNum.AddItem(5);
	};
	using namespace Library::Gamma6;
	static HouseTypeClass country;
	HouseClass & house = *new HouseClass; // kept
	house.Type = &country;

	// Series 5: rulesmd.ini's.
	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	rulesmdValues();
	Check("gamma5: before a read, the live value", First_Int(FirstLightningDamage, 250) == 250
		&& First_Para_Types(0) == nullptr);
	Rules_Read(&rules, &rulesmd);
	mapValues();
	Rules_Read(&rules, &map); // not the rules INI: not kept
	Check("gamma5: rulesmd.ini's storm damage", First_Int(FirstLightningDamage, rules.LightningDamage) == 250);
	Check("gamma5: rulesmd.ini's DigSound", First_Int(FirstDigSound, rules.DigSound) == 7);
	Check("gamma5: rulesmd.ini's print text", First_Bool(FirstLightningPrintText, rules.LightningPrintText));
	Check("gamma5: rulesmd.ini's parachute", First_Anim(FirstParachute, rules.Parachute) == &chute);
	Check("gamma5: rulesmd.ini's paradrop lists", First_Para_Types(0) != nullptr && First_Para_Types(0)->size() == 1
		&& (*First_Para_Types(0))[0] == &para && First_Para_Nums(0) != nullptr && (*First_Para_Nums(0))[0] == 3);
	Check("gamma5: an empty list is a list", First_Para_Types(1) != nullptr && First_Para_Types(1)->empty());
	Check("gamma5: rulesmd.ini's power plant", First_Power_Plant(rules.GDIPowerPlant) == &plant
		&& Library::Gamma1::Ai_Power_Plant(&house, rules.GDIPowerPlant) == &plant);
	BuildingTypeClass & other = *new BuildingTypeClass; // kept
	Check("gamma5: another plant stays", First_Power_Plant(&other) == &other);
	Check("gamma5: rulesmd.ini's placement", Library::Gamma2::Chrono_Anim(nullptr, rules.ChronoPlacement) == &placement);
	Check("gamma5: out of range, the live value", First_Int(FirstIntCount, 4) == 4 && First_Int(-1, 4) == 4);

	// Series 1: only the keys of series 1.
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	rulesmdValues();
	Rules_Read(&rules, &rulesmd);
	mapValues();
	Check("gamma1: rulesmd.ini's DigSound (series 1)", First_Int(FirstDigSound, rules.DigSound) == 7);
	Check("gamma1: the live storm damage (series 2)", First_Int(FirstLightningDamage, rules.LightningDamage) == 90);
	Check("gamma1: the live parachute (series 2)", First_Anim(FirstParachute, rules.Parachute) == &mapChute);
	Check("gamma1: rulesmd.ini's paradrop lists", First_Para_Types(0) != nullptr && (*First_Para_Types(0))[0] == &para);

	// Series 6: the live value.
	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	rulesmdValues();
	Rules_Read(&rules, &rulesmd);
	mapValues();
	Check("gamma6: the live storm damage", First_Int(FirstLightningDamage, rules.LightningDamage) == 90);
	Check("gamma6: the live parachute", First_Anim(FirstParachute, rules.Parachute) == &mapChute);
	Check("gamma6: the live paradrop lists", First_Para_Types(0) == nullptr && First_Para_Nums(0) == nullptr);
	Check("gamma6: the live power plant", Library::Gamma1::Ai_Power_Plant(&house, rules.GDIPowerPlant) == &mapPlant);
	Check("gamma6: the live placement", Library::Gamma2::Chrono_Anim(nullptr, rules.ChronoPlacement) == &mapPlacement);

	// Not a Gamma series: the live value.
	Library::Clear();
	rulesmdValues();
	Rules_Read(&rules, &rulesmd);
	mapValues();
	Check("none: the live value", First_Int(FirstDigSound, rules.DigSound) == 11);

	Library::Clear();
	RulesClass::Instance = savedRules;
	CCINIClass::INI_Rules = savedIni;
}

} // namespace

int main()
{
	World & world = *new World; // kept
	world.Reset();
	TestDefaults();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
