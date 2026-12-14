// Library Gamma 2 (Ares 0.2): killing drivers ([Warhead] KillDriver=,
// [TechnoType] ProtectedDriver=, CanDrive=).

#include "w12n_common.h"
#include "w24l_standinlocomotor.h"
#include "fakes.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <initializer_list>

using namespace W12n;

namespace {

InfantryTypeClass & Soldier(char const * id)
{
	InfantryTypeClass & type = *new InfantryTypeClass(id); // kept: types outlive the arrays
	type.Strength = 100;
	Platform_RegisterComClass(type.Locomotor, MakeStandInLocomotor);
	return type;
}

UnitTypeClass & Vehicle(char const * id)
{
	UnitTypeClass & type = *new UnitTypeClass(id); // kept
	type.DeactivateSound = -1;
	type.ActivateSound = -1;
	return type;
}

void Read(CCINIClass & ini, std::initializer_list<TechnoTypeClass *> types, std::initializer_list<WarheadTypeClass *> warheads)
{
	for (TechnoTypeClass * type : types) {
		Library::Read_Techno_Type(type, &ini);
	}
	for (WarheadTypeClass * warhead : warheads) {
		Library::Read_Warhead_Type(warhead, &ini);
	}
}

void TestDrivers()
{
	UnitTypeClass & tank = Vehicle("G2DTANK");
	UnitTypeClass & armored = Vehicle("G2DARMOR");
	UnitTypeClass & beast = Vehicle("G2DBEAST");
	beast.Organic = true;
	InfantryTypeClass & driverType = Soldier("G2DDRIVE");
	InfantryTypeClass & thiefType = Soldier("G2DTHIEF");
	thiefType.VehicleThief = true;
	WarheadTypeClass & kill = *new WarheadTypeClass("G2DKILL"); // kept
	WarheadTypeClass & plain = *new WarheadTypeClass("G2DPLAIN");
	CCINIClass ini;
	ini.WriteString("G2DKILL", "KillDriver", "yes");
	ini.WriteString("G2DARMOR", "ProtectedDriver", "yes");
	ini.WriteString("G2DDRIVE", "CanDrive", "yes");

	HouseTypeClass * countries[3] = {new HouseTypeClass("G2DHOME"), new HouseTypeClass("G2DFOE"),
		new HouseTypeClass("Special")}; // kept
	HouseClass * houses[3];
	for (int i = 0; i < 3; ++i) {
		countries[i]->ArrayIndex = i;
		houses[i] = new HouseClass; // kept
		houses[i]->Type = countries[i];
		houses[i]->ArrayIndex = i;
	}
	LentArray<HouseTypeClass *> lentCountries(HouseTypeClass::Array, countries, 3);
	HouseClass ** const items = HouseClass::ArrayItems;
	int const count = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 3;

	FakeUnit car;
	car.Type = &tank;
	car.Owner = houses[1];
	Place(car, Centre(5, 5));
	FakeInfantry driver;
	driver.Type = &driverType;
	driver.Owner = houses[0];
	FakeInfantry thief;
	thief.Type = &thiefType;
	thief.Owner = houses[0];

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Read(ini, {&tank, &armored, &beast, &driverType, &thiefType}, {&kill, &plain});
	Check("gamma1: damage as before", !Library::Gamma2::Kill_Driver(&car, 50, &kill, nullptr, false));

	Library::Select(Library::Id::Gamma2);
	Read(ini, {&tank, &armored, &beast, &driverType, &thiefType}, {&kill, &plain});
	Check("a plain warhead: damage", !Library::Gamma2::Kill_Driver(&car, 50, &plain, nullptr, false));
	Check("healing: damage", !Library::Gamma2::Kill_Driver(&car, -50, &kill, nullptr, false));
	car.Type = &armored;
	Check("ProtectedDriver=: damage", !Library::Gamma2::Kill_Driver(&car, 50, &kill, nullptr, false));
	car.Type = &beast;
	Check("Organic=: damage", !Library::Gamma2::Kill_Driver(&car, 50, &kill, nullptr, false));
	car.Type = &tank;
	Check("a CanDrive= soldier: no enemy's vehicle", !Library::Gamma2::Hijackable(&driver, &car));
	Check("both steal", Library::Gamma2::Steals(&driver) && Library::Gamma2::Steals(&thief));
	Check("a thief: the enemy's vehicle", Library::Gamma2::Hijackable(&thief, &car));

	car.HijackerInfantryType = 3;
	Check("the driver killed", Library::Gamma2::Kill_Driver(&car, 50, &kill, nullptr, false));
	Check("the Special house's", car.LastOwningHouseSet == houses[2] && !car.LastOwningHouseAnnounce);
	car.Owner = houses[2];
	Check("switched off", car.Deactivated);
	Check("neutralised", Library::Gamma2::Neutralised(&car));
	Check("a thief inside died", car.HijackerInfantryType == -1);
	Check("once", !Library::Gamma2::Kill_Driver(&car, 50, &kill, nullptr, false));
	Check("a thief: not a neutralised one", !Library::Gamma2::Hijackable(&thief, &car));
	Check("a CanDrive= soldier: a neutralised one", Library::Gamma2::Hijackable(&driver, &car));
	Library::Gamma1::Operate(&car);
	Library::Gamma2::Power_By(&car);
	Check("stays off", car.Deactivated);
	Check("a thief reclaims nothing", !Library::Gamma2::Reclaim(&thief, &car));
	Check("reclaimed", Library::Gamma2::Reclaim(&driver, &car));
	Check("the driver's house's", car.LastOwningHouseSet == houses[0] && car.LastOwningHouseAnnounce);
	Check("switched on", !car.Deactivated);
	Check("no longer neutralised", !Library::Gamma2::Neutralised(&car));
	Check("the driver swallowed", driver.UnInits == 1);

	Library::Gamma2::Kill_Driver(&car, 50, &kill, nullptr, false);
	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Check("cleared: none", !Library::Gamma2::Neutralised(&car));
	Library::Clear();
	HouseClass::ArrayItems = items;
	HouseClass::ArrayCount = count;
}

} // namespace

int main()
{
	static World world;
	TestDrivers();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
