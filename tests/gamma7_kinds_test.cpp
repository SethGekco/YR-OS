// Library Gamma 7 (Ares 0.9): the super weapon kinds' changes and the
// Secret Lab's boon. Type=HunterSeeker's SW.MaxCount= (1; negative:
// every launch site), a whole-map Type=PsychicReveal fired from its cameo
// (and aimed again when a later read narrows it), Type=SonarPulse's water
// as SW.RequiresTarget='s default, and a lab's boon drawn only for a
// MultiplayPassive=no owner, the first such once. The launch loop
// (Gamma 6's Launch_Hunter_Seeker) and the reveal's centre (Gamma 2's
// Psychic_Reveal) are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "super/superweapontypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

void TestKinds()
{
	SuperWeaponTypeClass & hunt = *new SuperWeaponTypeClass("G7KHUNT");     // kept
	SuperWeaponTypeClass & many = *new SuperWeaponTypeClass("G7KMANY");     // kept
	SuperWeaponTypeClass & reveal = *new SuperWeaponTypeClass("G7KREVEAL"); // kept
	SuperWeaponTypeClass & sonar = *new SuperWeaponTypeClass("G7KSONAR");   // kept
	SuperWeaponTypeClass & dry = *new SuperWeaponTypeClass("G7KDRY");       // kept
	CCINIClass ini;
	ini.WriteString("G7KHUNT", "Type", "HunterSeeker");
	ini.WriteString("G7KMANY", "Type", "HunterSeeker");
	ini.WriteString("G7KMANY", "SW.MaxCount", "3");
	ini.WriteString("G7KREVEAL", "SW.Range", "-1");
	ini.WriteString("G7KSONAR", "Type", "SonarPulse");
	ini.WriteString("G7KDRY", "Type", "SonarPulse");
	ini.WriteString("G7KDRY", "SW.RequiresTarget", "land");
	auto const read = [&](CCINIClass & from) {
		hunt.Type = -1;
		many.Type = -1;
		reveal.Type = 11;
		reveal.Action = 7;
		sonar.Type = -1;
		dry.Type = -1;
		for (SuperWeaponTypeClass * type : {&hunt, &many, &reveal, &sonar, &dry}) {
			Library::Read_Super_Weapon_Type(type, &from);
		}
	};
	CellStruct const ground{30, 30};

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	read(ini);
	CheckIs("gamma6: one hunter", Library::Gamma7::Hunter_Count(&many), 1);
	CheckIs("gamma6: the reveal aimed", reveal.Action, 7);
	Check("gamma6: no whole-map reveal", !Library::Gamma7::Whole_Map_Reveal(&reveal));
	Check("gamma6: a sonar on water only", Library::Gamma1::Cannot_Aim(&dry, ground));

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	read(ini);
	CheckIs("gamma7: one hunter by default", Library::Gamma7::Hunter_Count(&hunt), 1);
	CheckIs("gamma7: SW.MaxCount= hunters", Library::Gamma7::Hunter_Count(&many), 3);
	Check("gamma7: a whole-map reveal", Library::Gamma7::Whole_Map_Reveal(&reveal));
	CheckIs("gamma7: fired from its cameo", reveal.Action, 0);
	Check("gamma7: a sonar on water by default", Library::Gamma1::Cannot_Aim(&sonar, ground));
	Check("gamma7: SW.RequiresTarget= lifts it", !Library::Gamma1::Cannot_Aim(&dry, ground));

	CCINIClass map;
	map.WriteString("G7KREVEAL", "SW.Range", "5");
	map.WriteString("G7KMANY", "SW.MaxCount", "-1");
	read(map);
	CheckIs("gamma7: unlimited", Library::Gamma7::Hunter_Count(&many), -1);
	Check("gamma7: narrowed", !Library::Gamma7::Whole_Map_Reveal(&reveal));
	CheckIs("gamma7: aimed again", reveal.Action, 7);
	Library::Clear();
}

void TestLabs()
{
	HouseTypeClass & country = *new HouseTypeClass("G7KLAND");    // kept
	HouseTypeClass & passive = *new HouseTypeClass("G7KPASSIVE"); // kept
	passive.MultiplayPassive = true;
	HouseClass & player = *new HouseClass; // kept
	HouseClass & neutral = *new HouseClass; // kept
	player.Type = &country;
	neutral.Type = &passive;
	BuildingTypeClass & labType = *new BuildingTypeClass("G7KLAB");   // kept
	BuildingTypeClass & againType = *new BuildingTypeClass("G7KLAB2"); // kept
	labType.SecretLab = true;
	againType.SecretLab = true;
	InfantryTypeClass & boon = *new InfantryTypeClass;
	boon.Unbuildable = true;
	InfantryTypeClass & kept = *new InfantryTypeClass;
	RulesClass & rules = *RulesClass::Instance;
	rules.SecretInfantry.AddItem(&boon);
	CCINIClass ini;
	ini.WriteString("G7KLAB2", "SecretLab.GenerateOnCapture", "yes");

	FakeBuilding lab;
	lab.Type = &labType;
	lab.Owner = &neutral;

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Library::Gamma1::New_Secret_Lab(&lab);
	Check("gamma6: a neutral's lab draws", lab.SecretProduction == &boon);
	lab.SecretProduction = nullptr;
	lab.Owner = &player;
	Library::Gamma1::Captured_Secret_Lab(&lab);
	Check("gamma6: a capture draws nothing", lab.SecretProduction == nullptr);

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Library::Read_Techno_Type(&labType, &ini);
	Library::Read_Techno_Type(&againType, &ini);
	lab.Owner = &neutral;
	Library::Gamma1::New_Secret_Lab(&lab);
	Check("gamma7: a neutral's lab waits", lab.SecretProduction == nullptr);
	BuildingClass::SecretLabs.AddItem(&lab);
	Check("gamma7: the map's neutral lab waits", Library::Gamma1::Assign_Secret_Labs()
		&& lab.SecretProduction == nullptr);
	lab.Owner = &player;
	Check("gamma7: the map's player's lab draws", Library::Gamma1::Assign_Secret_Labs()
		&& lab.SecretProduction == &boon);
	BuildingClass::SecretLabs.RemoveItem(BuildingClass::SecretLabs.FindItemIndex(&lab));
	lab.SecretProduction = nullptr;
	lab.Owner = &neutral;
	Library::Gamma1::Captured_Secret_Lab(&lab);
	Check("gamma7: taken by a neutral, waits", lab.SecretProduction == nullptr);
	lab.Owner = &player;
	++Unsorted::ScenarioInit;
	Library::Gamma1::Captured_Secret_Lab(&lab);
	--Unsorted::ScenarioInit;
	Check("gamma7: the map's loading draws with the others", lab.SecretProduction == nullptr);
	Library::Gamma1::Captured_Secret_Lab(&lab);
	Check("gamma7: the first player's capture draws", lab.SecretProduction == &boon);
	lab.SecretProduction = &kept;
	Library::Gamma1::Captured_Secret_Lab(&lab);
	Check("gamma7: once", lab.SecretProduction == &kept);

	lab.Type = &againType;
	lab.Owner = &neutral;
	Library::Gamma1::Captured_Secret_Lab(&lab);
	Check("gamma7: GenerateOnCapture, not for a neutral", lab.SecretProduction == &kept);
	lab.Owner = &player;
	Library::Gamma1::Captured_Secret_Lab(&lab);
	Check("gamma7: GenerateOnCapture, every player's capture", lab.SecretProduction == &boon);
	Library::Clear();

	rules.SecretInfantry.Count = 0;
	lab.SecretProduction = nullptr;
	Retire(lab);
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestKinds();
	TestLabs();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
