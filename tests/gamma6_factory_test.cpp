// Library Gamma 6 (Ares 0.6): FactoryOwners=, FactoryOwners.Forbidden= and
// FactoryOwners.HaveAllPlans=. The hooks (HouseClass::CanBuild,
// BuildingClass::SetOwningHouse) are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "session/sessionclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>

using namespace W12n;

namespace {

void TestFactory(World & world)
{
	world.Reset();
	LentRules lent;
	CCINIClass * const savedIni = CCINIClass::INI_Rules;
	CCINIClass rulesmd;
	CCINIClass::INI_Rules = &rulesmd;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 5; // a skirmish
	HouseTypeClass ** const savedCountries = HouseTypeClass::ArrayItems;
	int const savedCount = HouseTypeClass::ArrayCount;

	static HouseTypeClass redCountry;
	static HouseTypeClass blueCountry;
	std::strcpy(redCountry.ID, "G6RED");
	std::strcpy(blueCountry.ID, "G6BLUE");
	redCountry.ArrayIndex = 0;
	blueCountry.ArrayIndex = 1;
	static HouseTypeClass * countries[] = {&redCountry, &blueCountry};
	HouseTypeClass::ArrayItems = countries;
	HouseTypeClass::ArrayCount = 2;
	HouseClass & red = *new HouseClass; // kept
	red.Type = &redCountry;
	HouseClass & blue = *new HouseClass; // kept
	blue.Type = &blueCountry;
	blue.IsHumanPlayer = true;

	static UnitTypeClass tank;
	static UnitTypeClass jeep;
	static UnitTypeClass boat;
	static BuildingTypeClass dome;
	static BuildingTypeClass warf;
	static BuildingTypeClass yard;
	static BuildingTypeClass lab;
	std::strcpy(tank.ID, "G6TANK");
	std::strcpy(jeep.ID, "G6JEEP");
	std::strcpy(boat.ID, "G6BOAT");
	std::strcpy(dome.ID, "G6DOME");
	std::strcpy(warf.ID, "G6WARF");
	std::strcpy(yard.ID, "G6NAVY");
	std::strcpy(lab.ID, "G6LAB");
	boat.Naval = true;
	warf.Factory = AbstractType::UnitType;
	yard.Factory = AbstractType::UnitType;
	yard.Naval = true;
	rulesmd.WriteString("G6TANK", "FactoryOwners", "G6RED");
	rulesmd.WriteString("G6JEEP", "FactoryOwners.Forbidden", " g6red ");
	rulesmd.WriteString("G6BOAT", "FactoryOwners", "G6RED");
	rulesmd.WriteString("G6DOME", "FactoryOwners", "G6RED");
	rulesmd.WriteString("G6LAB", "FactoryOwners.HaveAllPlans", "yes");
	auto const readAll = [&]() {
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&tank, &jeep, &boat, &dome, &warf, &yard, &lab}) {
			Library::Read_Techno_Type(type, &rulesmd);
		}
	};

	FakeBuilding & own = *new FakeBuilding; // kept
	own.Type = &warf;
	own.Owner = &blue;
	own.InitialOwner = &blue;
	FakeBuilding & taken = *new FakeBuilding; // kept
	taken.Type = &warf;
	taken.Owner = &blue;
	taken.InitialOwner = &red;
	FakeBuilding & navy = *new FakeBuilding; // kept
	navy.Type = &yard;
	navy.Owner = &blue;
	navy.InitialOwner = &red;
	FakeBuilding & study = *new FakeBuilding; // kept
	study.Type = &lab;
	study.Owner = &red;
	study.InitialOwner = &red;
	for (FakeBuilding * building : {&own, &taken, &navy, &study}) {
		building->InLimbo = false; // placed
	}
	blue.Buildings.AddItem(&own);

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	readAll();
	Check("gamma5: no factory owners", Library::Gamma6::Factory_Owners_Met(&blue, &tank));

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	readAll();
	Check("owners: not with blue's factory", !Library::Gamma6::Factory_Owners_Met(&blue, &tank));
	Check("forbidden: blue's factory builds", Library::Gamma6::Factory_Owners_Met(&blue, &jeep));
	Check("none: any factory", Library::Gamma6::Factory_Owners_Met(&blue, &warf));

	blue.Buildings.AddItem(&taken);
	Check("owners: red's captured factory", Library::Gamma6::Factory_Owners_Met(&blue, &tank));
	Check("forbidden: blue's still builds", Library::Gamma6::Factory_Owners_Met(&blue, &jeep));
	blue.Buildings.RemoveItem(blue.Buildings.FindItemIndex(&own));
	Check("forbidden: only red's factory", !Library::Gamma6::Factory_Owners_Met(&blue, &jeep));
	blue.Buildings.RemoveItem(blue.Buildings.FindItemIndex(&taken));

	blue.Buildings.AddItem(&navy);
	Check("kind: a shipyard is no war factory", !Library::Gamma6::Factory_Owners_Met(&blue, &tank));
	Check("kind: a red shipyard for a boat", Library::Gamma6::Factory_Owners_Met(&blue, &boat));
	blue.Buildings.RemoveItem(blue.Buildings.FindItemIndex(&navy));
	blue.Buildings.AddItem(&own);

	Check("ai: buildings ignored", !Library::Gamma6::Factory_Owners_Met(&blue, &dome));
	blue.IsHumanPlayer = false;
	Check("ai: a building it may build", Library::Gamma6::Factory_Owners_Met(&blue, &dome));
	Check("ai: a vehicle still asked", !Library::Gamma6::Factory_Owners_Met(&blue, &tank));
	blue.IsHumanPlayer = true;

	// Plans: taking red's lab.
	Library::Gamma6::Take_Plans(&own, &red);
	Check("plans: not from a plain building", !Library::Gamma6::Factory_Owners_Met(&blue, &tank));
	Library::Gamma6::Take_Plans(&study, &blue);
	Check("plans: red's plans build it", Library::Gamma6::Factory_Owners_Met(&blue, &tank));
	Check("plans: and not only red's for the jeep", Library::Gamma6::Factory_Owners_Met(&blue, &jeep));

	// A map's key over the rules'.
	CCINIClass map;
	map.WriteString("G6TANK", "FactoryOwners", "G6BLUE");
	Library::Read_Techno_Type(&tank, &map);
	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	readAll();
	Library::Read_Techno_Type(&tank, &map);
	Check("map: FactoryOwners= replaced", Library::Gamma6::Factory_Owners_Met(&blue, &tank));

	Library::Clear();
	Check("clear: forgotten", Library::Gamma6::Factory_Owners_Met(&blue, &dome));
	blue.Buildings.Clear();
	HouseTypeClass::ArrayItems = savedCountries;
	HouseTypeClass::ArrayCount = savedCount;
	SessionClass::Instance.GameMode = savedMode;
	CCINIClass::INI_Rules = savedIni;
}

} // namespace

int main()
{
	World & world = *new World; // kept
	TestFactory(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
