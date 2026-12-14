// Library Gamma 9 (Ares 0.D): StartInMultiplayer.Types=, .WithConst=,
// [General] StartInMultiplayerUnitCost=, AIRandomSelectionWeight=,
// CanBeDriven= and KillDriver= honouring AffectsAllies= and
// AffectsEnemies=. The hooks (MPGameModeClass's start, SessionClass's
// random computer countries, Gamma 2's Kill_Driver and Reclaim) are
// checked by the code review.

#include "w12n_common.h"
#include "w24l_standinlocomotor.h"
#include "fakes.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma2.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "runtime/vectorclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

HouseTypeClass & Country(char const * id, bool multiplay, bool passive)
{
	HouseTypeClass & country = *new HouseTypeClass; // kept: types outlive the arrays
	std::strcpy(country.ID, id);
	country.Multiplay = multiplay;
	country.MultiplayPassive = passive;
	return country;
}

void TestStart()
{
	HouseTypeClass & listed = Country("G9CLIST", true, false);
	HouseTypeClass & empty = Country("G9CNONE", true, false);
	HouseTypeClass & plain = Country("G9CPLAIN", true, false);
	HouseTypeClass * countries[3] = {&listed, &empty, &plain};
	LentArray<HouseTypeClass *> lentCountries(HouseTypeClass::Array, countries, 3);
	UnitTypeClass & tank = *new UnitTypeClass("G9CTANK"); // kept
	InfantryTypeClass & soldier = *new InfantryTypeClass("G9CGI"); // kept
	UnitTypeClass * unitItems[1] = {&tank};
	InfantryTypeClass * infantryItems[1] = {&soldier};
	LentArray<UnitTypeClass *> lentUnits(UnitTypeClass::Array, unitItems, 1);
	LentArray<InfantryTypeClass *> lentInfantry(InfantryTypeClass::Array, infantryItems, 1);
	CCINIClass rules;
	rules.WriteString("G9CLIST", "StartInMultiplayer.Types", "g9cgi, G9CTANK, NOSUCH");
	rules.WriteString("G9CLIST", "StartInMultiplayer.WithConst", "yes");
	rules.WriteString("G9CNONE", "StartInMultiplayer.Types", "<none>");
	HouseClass & house = *new HouseClass; // kept
	house.Type = &listed;

	DynamicVectorClass<UnitTypeClass *> units;
	DynamicVectorClass<InfantryTypeClass *> infantry;
	units.AddItem(nullptr);
	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	Library::Read_General(&rules);
	Check("gamma8: gamemd's types", !Library::Gamma9::Start_Types(&house, units, infantry) && units.Count == 1);
	Check("gamma8: gamemd's budget", Library::Gamma9::Start_Budget(300, 5, 1500) == 1500);
	Check("gamma8: gamemd's base unit", !Library::Gamma9::Starts_With_Yard(&listed));

	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Library::Read_General(&rules);
	Check("gamma9: the listed types", Library::Gamma9::Start_Types(&house, units, infantry) && units.Count == 1
		&& units.Items[0] == &tank && infantry.Count == 1 && infantry.Items[0] == &soldier);
	house.Type = &empty;
	Check("gamma9: <none>, no types", Library::Gamma9::Start_Types(&house, units, infantry) && units.Count == 0
		&& infantry.Count == 0);
	house.Type = &plain;
	units.AddItem(&tank);
	Check("gamma9: no key, gamemd's types", !Library::Gamma9::Start_Types(&house, units, infantry) && units.Count == 1);
	Check("gamma9: no cost, gamemd's budget", Library::Gamma9::Start_Budget(300, 5, 1500) == 1500);
	Check("gamma9: a yard", Library::Gamma9::Starts_With_Yard(&listed) && !Library::Gamma9::Starts_With_Yard(&plain));
	rules.WriteString("General", "StartInMultiplayerUnitCost", "500");
	Library::Read_General(&rules);
	Check("gamma9: the fixed cost", Library::Gamma9::Start_Budget(300, 5, 1500) == 2500);
	Library::Clear();
}

void TestAiCountry()
{
	HouseTypeClass & heavy = Country("G9CHEAVY", true, false);
	HouseTypeClass & light = Country("G9CLIGHT", true, false);
	HouseTypeClass & solo = Country("G9CSOLO", false, false);
	HouseTypeClass * countries[3] = {&heavy, &light, &solo};
	LentArray<HouseTypeClass *> lentCountries(HouseTypeClass::Array, countries, 3);
	CCINIClass rules;
	rules.WriteString("G9CHEAVY", "RandomSelectionWeight", "1");
	rules.WriteString("G9CHEAVY", "AIRandomSelectionWeight", "3");
	rules.WriteString("G9CSOLO", "AIRandomSelectionWeight", "50");

	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	Library::Read_General(&rules);
	Check("gamma8: gamemd's draw", Library::Gamma9::Random_AI_Country(nullptr) == -1);
	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Library::Read_General(&rules);
	int drawn[3] = {};
	bool inRange = true;
	for (int i = 0; i < 4000; ++i) {
		int const country = Library::Gamma9::Random_AI_Country(nullptr);
		if (country < 0 || country > 2) {
			inRange = false;
			break;
		}
		++drawn[country];
	}
	Check("gamma9: Multiplay countries only", inRange && drawn[2] == 0 && drawn[0] + drawn[1] == 4000);
	Check("gamma9: 3 to RandomSelectionWeight's 1", drawn[0] > 2700 && drawn[0] < 3300);

	CCINIClass plainRules;
	plainRules.WriteString("G9CHEAVY", "RandomSelectionWeight", "4");
	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Library::Read_General(&plainRules);
	Check("gamma9: no AI weight anywhere, Gamma 1's draw", Library::Gamma9::Random_AI_Country(nullptr) == -1);
	Library::Clear();
}

void TestDriving()
{
	HouseTypeClass & home = Country("G9CHOME", true, false);
	HouseTypeClass & foe = Country("G9CFOE", true, false);
	HouseTypeClass & neutral = Country("G9CNEUT", false, true);
	HouseTypeClass & guarded = Country("G9CGUARD", false, true);
	HouseTypeClass * countries[4] = {&home, &foe, &neutral, &guarded};
	LentArray<HouseTypeClass *> lentCountries(HouseTypeClass::Array, countries, 4);
	HouseClass * houses[4];
	for (int i = 0; i < 4; ++i) {
		countries[i]->ArrayIndex = i;
		houses[i] = new HouseClass; // kept
		houses[i]->Type = countries[i];
		houses[i]->ArrayIndex = i;
		houses[i]->Allies = 0;
	}
	houses[0]->Allies = 1u << 3;
	houses[3]->Allies = 1u << 0;
	UnitTypeClass & tank = *new UnitTypeClass("G9CCAR"); // kept
	InfantryTypeClass & driverType = *new InfantryTypeClass("G9CDRIVE"); // kept
	InfantryTypeClass & thiefType = *new InfantryTypeClass("G9CTHIEF"); // kept
	thiefType.VehicleThief = true;
	WarheadTypeClass & kill = *new WarheadTypeClass("G9CKILL"); // kept
	kill.AffectsAllies = false;
	CCINIClass rules;
	rules.WriteString("G9CDRIVE", "CanDrive", "yes");
	rules.WriteString("G9CKILL", "KillDriver", "yes");
	rules.WriteString("G9CGUARD", "CanBeDriven", "no");
	rules.WriteString("G9CFOE", "CanBeDriven", "yes");

	FakeUnit car;
	car.Type = &tank;
	car.Owner = houses[2];
	FakeInfantry driver;
	driver.Type = &driverType;
	driver.Owner = houses[0];
	FakeInfantry thief;
	thief.Type = &thiefType;
	thief.Owner = houses[0];

	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	Library::Read_Techno_Type(&driverType, &rules);
	Library::Read_Techno_Type(&thiefType, &rules);
	Library::Read_Warhead_Type(&kill, &rules);
	Library::Read_General(&rules);
	Check("gamma8: a neutral's vehicle, not driven", !Library::Gamma2::Hijackable(&driver, &car));
	Check("gamma8: the driver killed whoever's", !Library::Gamma9::Driver_Spared(&kill, houses[0], houses[3]));

	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Library::Read_Techno_Type(&driverType, &rules);
	Library::Read_Techno_Type(&thiefType, &rules);
	Library::Read_Warhead_Type(&kill, &rules);
	Library::Read_General(&rules);
	Check("gamma9: a MultiplayPassive= country's, driven", Library::Gamma9::Drivable(&car)
		&& Library::Gamma2::Hijackable(&driver, &car));
	car.Owner = houses[3];
	Check("gamma9: CanBeDriven=no, not driven", !Library::Gamma9::Drivable(&car)
		&& !Library::Gamma2::Hijackable(&driver, &car));
	car.Owner = houses[1];
	Check("gamma9: CanBeDriven=yes, driven", Library::Gamma2::Hijackable(&driver, &car));
	Check("gamma9: a thief steals as before", Library::Gamma2::Hijackable(&thief, &car));
	car.Owner = houses[0];
	Check("gamma9: one's own country's, not driven", !Library::Gamma2::Hijackable(&driver, &car));
	Check("gamma9: AffectsAllies=no spares an ally's driver", Library::Gamma9::Driver_Spared(&kill, houses[0], houses[3]));
	Check("gamma9: an enemy's killed", !Library::Gamma9::Driver_Spared(&kill, houses[0], houses[1]));
	kill.AffectsAllies = true;
	Check("gamma9: AffectsAllies=yes, the ally's killed", !Library::Gamma9::Driver_Spared(&kill, houses[0], houses[3]));
	rules.WriteString("G9CKILL", "AffectsEnemies", "no");
	Library::Read_Warhead_Type(&kill, &rules);
	Check("gamma9: AffectsEnemies=no spares an enemy's", Library::Gamma9::Driver_Spared(&kill, houses[0], houses[1]));
	Library::Clear();
	Check("cleared", !Library::Gamma9::Drivable(&car) && !Library::Gamma9::Driver_Spared(&kill, houses[0], houses[1]));
}

} // namespace

int main()
{
	static World world;
	TestStart();
	TestAiCountry();
	TestDriving();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
