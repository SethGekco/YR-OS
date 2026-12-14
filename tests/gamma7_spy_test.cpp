// Library Gamma 7 (Ares 0.B): SpyEffect.SuperWeapon=,
// SpyEffect.SuperWeaponPermanent=, SpyEffect.StolenTechIndex= as a list,
// RevealProduction's money and observers, as the library reads and
// answers them. The hooks (Gamma1::Spy_Effects, BuildingClass::
// DrawInfoTipAndSpiedSelection, TechnoClass::DrawExtraInfo) are checked by
// the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "super/superweapontypeclass.h"
#include "text/stringtable.h"

#include <cstdio>

using namespace W10a;

int main()
{
	static World world;
	world.Reset();
	StringTable::IsLoaded = true;
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::LabelCount = 0;
	SuperWeaponTypeClass & sonar = *new SuperWeaponTypeClass("G7SPSONAR"); // kept
	BuildingTypeClass & pen = *new BuildingTypeClass("G7SPPEN");     // kept
	BuildingTypeClass & lab = *new BuildingTypeClass("G7SPLAB");     // kept
	BuildingTypeClass & silo = *new BuildingTypeClass("G7SPSILO");   // kept
	BuildingTypeClass & plant = *new BuildingTypeClass("G7SPPLANT"); // kept
	silo.Storage = 1000;
	plant.Storage = 1000;
	plant.Power = 100;
	CCINIClass rules;
	rules.WriteString("G7SPPEN", "SpyEffect.SuperWeapon", "G7SPSONAR");
	rules.WriteString("G7SPPEN", "SpyEffect.SuperWeaponPermanent", "yes");
	rules.WriteString("G7SPLAB", "SpyEffect.StolenTechIndex", "1, 5,7");
	auto const read = [&]() {
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&pen, &lab, &silo, &plant}) {
			Library::Read_Techno_Type(type, &rules);
		}
	};
	static HouseTypeClass ownerType;
	HouseClass & owner = *new HouseClass; // kept
	owner.Type = &ownerType;
	HouseClass & watcher = *new HouseClass; // kept
	watcher.Type = &ownerType;
	FakeBuilding store;
	store.Type = &silo;
	store.Owner = &owner;
	store.DisplayProductionTo = 4;
	FakeBuilding power;
	power.Type = &plant;
	power.Owner = &owner;

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	read();
	std::vector<int> techs;
	Check("gamma6: no list", !Library::Gamma7::Stolen_Techs(&lab, techs));
	CheckIs("gamma6: no super weapon", Library::Gamma7::Spy_Super_Index(&pen), -1);
	HouseClass::Observer = &watcher;
	CheckIs("gamma6: gamemd's mask", static_cast<int>(Library::Gamma7::Spied_Mask(&store, &watcher)), 4);

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	read();
	Check("gamma7: the list", Library::Gamma7::Stolen_Techs(&lab, techs) && techs == std::vector<int>{1, 5, 7});
	CheckIs("gamma7: the super weapon", Library::Gamma7::Spy_Super_Index(&pen), sonar.ArrayIndex);
	Check("gamma7: an observer sees it all", Library::Gamma7::Spied_Mask(&store, &watcher) == ~0u);
	CheckIs("gamma7: others as before", static_cast<int>(Library::Gamma7::Spied_Mask(&store, &owner)), 4);
	Check("gamma7: a silo's money", Library::Gamma7::Money_Label(&store) != nullptr);
	Check("gamma7: power first", Library::Gamma7::Money_Label(&power) == nullptr);

	HouseClass::Observer = nullptr;
	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
