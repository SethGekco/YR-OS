// Library Delta 4 (Phobos 0.4): type conversion by warheads
// (ConvertN.From=, .To=, .AffectedHouses=, default all), by superweapons on
// launch (default owner), and on a change of hands
// (Convert.HumanToComputer=, Convert.ComputerToHuman=); a techno takes only
// the first pair that has it. Without Ares (no Gamma 11) too. The hooks
// (Delta 2's Detonated, Super_Launched, FootClass::SetOwningHouse) are
// checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "session/sessionclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

UnitTypeClass & Vehicle_Type(char const * id, int strength)
{
	UnitTypeClass & type = *new UnitTypeClass(id); // kept: types outlive the arrays
	type.Strength = strength;
	return type;
}

HouseClass & House(char const * country, int index)
{
	HouseClass & house = *new HouseClass; // kept
	house.Type = new HouseTypeClass(country); // kept
	house.ArrayIndex = index;
	house.Allies = 0;
	return house;
}

void Series(Library::Id id)
{
	Library::Clear();
	Library::Select(id);
}

} // namespace

int main()
{
	UnitTypeClass & tank = Vehicle_Type("D4CTANK", 200);
	UnitTypeClass & heavy = Vehicle_Type("D4CHEAVY", 400);
	UnitTypeClass & truck = Vehicle_Type("D4CTRUCK", 100);
	InfantryTypeClass & soldier = *new InfantryTypeClass("D4CSOLDIER"); // kept
	soldier.Strength = 100;
	HouseClass & home = House("D4CHOME", 0);
	HouseClass & foe = House("D4CFOE", 1);
	FakeUnit unit;
	unit.Type = &tank;
	unit.Owner = &home;
	unit.Health = 100;
	FakeInfantry man;
	man.Type = &soldier;
	man.Owner = &home;
	man.Health = 50;
	auto reset = [&]() {
		unit.Type = &tank;
		unit.Health = 100;
		unit.Owner = &home;
	};

	// A warhead with two chained pairs: one hit converts once.
	WarheadTypeClass & chain = *new WarheadTypeClass("D4CCHAIN"); // kept
	WarheadTypeClass & first = *new WarheadTypeClass("D4CFIRST"); // kept
	WarheadTypeClass & own = *new WarheadTypeClass("D4COWN"); // kept
	WarheadTypeClass & single = *new WarheadTypeClass("D4CSINGLE"); // kept
	WarheadTypeClass & any = *new WarheadTypeClass("D4CANY"); // kept
	WarheadTypeClass & plain = *new WarheadTypeClass("D4CPLAIN"); // kept
	CCINIClass ini;
	ini.WriteString("D4CCHAIN", "Convert0.From", "D4CTANK");
	ini.WriteString("D4CCHAIN", "Convert0.To", "D4CHEAVY");
	ini.WriteString("D4CCHAIN", "Convert1.From", "D4CHEAVY");
	ini.WriteString("D4CCHAIN", "Convert1.To", "D4CTRUCK");
	ini.WriteString("D4CFIRST", "Convert0.From", "D4CTRUCK, D4CTANK");
	ini.WriteString("D4CFIRST", "Convert0.To", "D4CHEAVY");
	ini.WriteString("D4CFIRST", "Convert1.From", "D4CTANK");
	ini.WriteString("D4CFIRST", "Convert1.To", "D4CTRUCK");
	ini.WriteString("D4COWN", "Convert0.From", "D4CTANK");
	ini.WriteString("D4COWN", "Convert0.To", "D4CHEAVY");
	ini.WriteString("D4COWN", "Convert0.AffectedHouses", "owner");
	ini.WriteString("D4CSINGLE", "Convert.From", "D4CTANK");
	ini.WriteString("D4CSINGLE", "Convert.To", "D4CTRUCK");
	ini.WriteString("D4CANY", "Convert.To", "D4CTRUCK");
	auto read = [&](Library::Id id) {
		Series(id);
		for (WarheadTypeClass * warhead : {&chain, &first, &own, &single, &any, &plain}) {
			Library::Read_Warhead_Type(warhead, &ini);
		}
	};
	using Library::Delta4::Warhead_Convert;
	using Library::Delta4::Warhead_Converts;

	read(Library::Id::Delta3);
	Check("delta3: no warhead converts", !Warhead_Converts(&chain) && !Warhead_Convert(&chain, &foe, &unit)
		&& unit.Type == &tank);

	read(Library::Id::Delta4);
	Check("delta4: the warhead converts, a plain one not", Warhead_Converts(&chain) && !Warhead_Converts(&plain));
	Check("delta4: one hit, one conversion (not on to the truck)", Warhead_Convert(&chain, &foe, &unit) && unit.Type == &heavy);
	CheckIs("delta4: health kept as its share (Gamma 11's work, no Ares)", unit.Health, 200);
	Check("delta4: a second hit, the second pair", Warhead_Convert(&chain, &foe, &unit) && unit.Type == &truck);
	reset();
	Check("delta4: the first pair that has it", Warhead_Convert(&first, &foe, &unit) && unit.Type == &heavy);
	reset();
	Check("delta4 owner: not the enemy's", !Warhead_Convert(&own, &foe, &unit) && unit.Type == &tank);
	Check("delta4 owner: its own", Warhead_Convert(&own, &home, &unit) && unit.Type == &heavy);
	reset();
	Check("delta4: Convert.From= and .To= for one pair", Warhead_Convert(&single, nullptr, &unit) && unit.Type == &truck);
	reset();
	Check("delta4: no From=, any vehicle", Warhead_Convert(&any, &foe, &unit) && unit.Type == &truck);
	Check("delta4: not into another kind (a soldier to a vehicle)", !Warhead_Convert(&any, &foe, &man)
		&& man.Type == &soldier);
	reset();

	// A superweapon: every techno on launch, by its owner's houses (owner).
	SuperWeaponTypeClass & swType = *new SuperWeaponTypeClass("D4CSW"); // kept
	ini.WriteString("D4CSW", "Convert.From", "D4CTANK");
	ini.WriteString("D4CSW", "Convert.To", "D4CHEAVY");
	FakeUnit other;
	other.Type = &tank;
	other.Owner = &foe;
	other.Health = 200;
	SuperClass super{};
	super.Type = &swType;
	super.Owner = &home;
	Series(Library::Id::Delta4);
	Library::Read_Super_Weapon_Type(&swType, &ini);
	CheckIs("super: one converted (its owner's)", Library::Delta4::Super_Convert(&super), 1);
	Check("super: its owner's tank, not the enemy's", unit.Type == &heavy && other.Type == &tank);
	unit.InLimbo = true; // in a transport
	reset();
	CheckIs("super: in limbo too", Library::Delta4::Super_Convert(&super), 1);
	Check("super: the passenger converted", unit.Type == &heavy);
	unit.InLimbo = false;
	reset();
	other.Type = nullptr;

	// Owner changes.
	ini.WriteString("D4CTANK", "Convert.HumanToComputer", "D4CHEAVY");
	ini.WriteString("D4CTANK", "Convert.ComputerToHuman", "D4CTRUCK");
	SessionClass::Instance.GameMode = 1;
	HouseClass & human = House("D4CHUMAN", 2);
	human.IsHumanPlayer = true;
	HouseClass & computer = House("D4CAI", 3);
	computer.IsHumanPlayer = false;
	auto change = [&](HouseClass & from, HouseClass & to) {
		unit.Type = &tank;
		unit.Owner = &from;
		Library::Delta4::Owner_Changing(&unit);
		unit.Owner = &to;
		Library::Delta4::Owner_Changed(&unit);
		return unit.Type;
	};
	Series(Library::Id::Delta3);
	Library::Read_Techno_Type(&tank, &ini);
	Check("delta3 owner change: kept", change(human, computer) == &tank);
	Series(Library::Id::Delta4);
	Library::Read_Techno_Type(&tank, &ini);
	Check("delta4 human to computer", change(human, computer) == &heavy);
	Check("delta4 computer to human", change(computer, human) == &truck);
	Check("delta4 computer to computer: kept", change(computer, foe) == &tank);
	Check("delta4: no change noted, nothing", [&] {
		unit.Type = &tank;
		unit.Owner = &computer;
		Library::Delta4::Owner_Changed(&unit);
		return unit.Type == &tank;
	}());
	SessionClass::Instance.GameMode = 0;
	reset();
	Library::Clear();
	unit.Type = nullptr;
	man.Type = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
