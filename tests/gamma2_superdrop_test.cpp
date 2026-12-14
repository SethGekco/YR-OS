// Library Gamma 2 (Ares 0.2): a Type=ParaDrop or Type=AmerParaDrop
// weapon's own planes ([SuperWeapon] ParaDrop.Count=, Paradrop.<ID>.
// PlaneX.Aircraft=, .Types=, .Num=): Drop_Planes and Drop_Plan.

#include "w12n_common.h"
#include "fakes.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "side/sideclass.h"
#include "super/superweapontypeclass.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace W12n;

namespace {

void TestParadrop()
{
	SuperWeaponTypeClass & plain = *new SuperWeaponTypeClass("G2PPLAIN"); // kept, as the other tests' types
	SuperWeaponTypeClass & own = *new SuperWeaponTypeClass("G2POWN");
	SuperWeaponTypeClass & amer = *new SuperWeaponTypeClass("G2PAMER");
	plain.Type = 5;
	own.Type = 5;
	amer.Type = 6;
	AircraftTypeClass * const pdplane = new AircraftTypeClass("G2PDPLANE"); // never deleted
	AircraftTypeClass * const bomber = new AircraftTypeClass("G2PBOMBER");
	AircraftTypeClass * const cargo = new AircraftTypeClass("G2PCARGO");
	InfantryTypeClass * const gi = new InfantryTypeClass("G2PGI"); // kept
	(void)gi;
	SideClass sides[2];
	std::strcpy(sides[0].ID, "G2PSIDEA");
	std::strcpy(sides[1].ID, "G2PSIDEB");
	SideClass * sideItems[2] = {&sides[0], &sides[1]};
	LentArray<SideClass *> lentSides(SideClass::Array, sideItems, 2);
	HouseClass & house = *new HouseClass; // kept
	house.Type = new HouseTypeClass("G2PCOUNTRY"); // kept
	house.SideIndex = 1;
	CCINIClass ini;
	ini.WriteString("G2POWN", "ParaDrop.Count", "3");
	ini.WriteString("G2POWN", "ParaDrop.Aircraft", "G2PBOMBER");
	ini.WriteString("G2POWN", "ParaDrop.Types", "G2PGI,G2PTANK");
	ini.WriteString("G2POWN", "ParaDrop.Num", "4,1");
	ini.WriteString("G2POWN", "Paradrop.Plane2.Types", "G2PGI");
	ini.WriteString("G2POWN", "Paradrop.Plane2.Num", "9");
	ini.WriteString("G2POWN", "Paradrop.G2PSIDEB.Plane3.Aircraft", "G2PCARGO");
	ini.WriteString("G2POWN", "Paradrop.G2PCOUNTRY.Plane3.Types", "G2PGI");
	ini.WriteString("G2POWN", "Paradrop.G2PCOUNTRY.Plane3.Num", "2");
	ini.WriteString("G2POWN", "Paradrop.G2PSIDEA.Count", "7");
	ini.WriteString("G2PAMER", "ParaDrop.Aircraft", "G2PNOSUCHPLANE");
	auto const read = [&]() {
		for (SuperWeaponTypeClass * type : {&plain, &own, &amer}) {
			Library::Read_Super_Weapon_Type(type, &ini);
		}
	};
	int const fallback = pdplane->ArrayIndex;
	int aircraft = -1;
	std::vector<std::string> types;
	std::vector<int> numbers;
	using namespace Library::Gamma1;

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	read();
	Check("gamma1: no planes of its own", Drop_Planes(&own, &house) == -1);

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	read();
	Check("no keys: as before", Drop_Planes(&plain, &house) == -1);
	Check("ParaDrop.Count=3", Drop_Planes(&own, &house) == 3);
	Drop_Plan(&own, &house, 1, fallback, aircraft, types, numbers);
	Check("the first plane: the weapon's default", aircraft == bomber->ArrayIndex && types.size() == 2
		&& types[0] == "G2PGI" && types[1] == "G2PTANK" && numbers.size() == 2 && numbers[0] == 4 && numbers[1] == 1);
	Drop_Plan(&own, &house, 2, fallback, aircraft, types, numbers);
	Check("Paradrop.Plane2.*: its types and numbers, the default aircraft", aircraft == bomber->ArrayIndex
		&& types.size() == 1 && numbers.size() == 1 && numbers[0] == 9);
	Drop_Plan(&own, &house, 3, fallback, aircraft, types, numbers);
	Check("plane 3: the side's aircraft, the country's types", aircraft == cargo->ArrayIndex && types.size() == 1
		&& numbers.size() == 1 && numbers[0] == 2);
	house.SideIndex = 0;
	Check("the other side's ParaDrop.Count=", Drop_Planes(&own, &house) == 7);
	Drop_Plan(&own, &house, 3, fallback, aircraft, types, numbers);
	Check("plane 3 of the other side: the country's types still, the default aircraft", aircraft == bomber->ArrayIndex
		&& numbers.size() == 1 && numbers[0] == 2);
	house.SideIndex = 1;

	RulesClass & rules = *RulesClass::Instance;
	DynamicVectorClass<InfantryTypeClass *> savedInf;
	DynamicVectorClass<int> savedNum;
	for (int i = 0; i < rules.AmerParaDropInf.Count; ++i) {
		savedInf.AddItem(rules.AmerParaDropInf.Items[i]);
	}
	for (int i = 0; i < rules.AmerParaDropNum.Count; ++i) {
		savedNum.AddItem(rules.AmerParaDropNum.Items[i]);
	}
	rules.AmerParaDropInf.Clear();
	rules.AmerParaDropNum.Clear();
	rules.AmerParaDropInf.AddItem(gi);
	rules.AmerParaDropNum.AddItem(8);
	Check("the American paradrop with a key: one plane", Drop_Planes(&amer, &house) == 1);
	Drop_Plan(&amer, &house, 1, fallback, aircraft, types, numbers);
	Check("no such aircraft: passed over; AmerParaDropInf=/Num=", aircraft == fallback && types.size() == 1
		&& types[0] == "G2PGI" && numbers.size() == 1 && numbers[0] == 8);
	rules.AmerParaDropInf.Clear();
	rules.AmerParaDropNum.Clear();
	for (int i = 0; i < savedInf.Count; ++i) {
		rules.AmerParaDropInf.AddItem(savedInf.Items[i]);
	}
	for (int i = 0; i < savedNum.Count; ++i) {
		rules.AmerParaDropNum.AddItem(savedNum.Items[i]);
	}
	Library::Clear();
	Check("cleared", Drop_Planes(&own, &house) == -1);
}

} // namespace

int main()
{
	static World world;
	TestParadrop();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
