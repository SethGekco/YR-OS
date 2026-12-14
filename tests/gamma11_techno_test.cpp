// Library Gamma 11 (Ares 2.0): SelfHealing.CombatDelay=,
// InsigniaFrame.*=, Passengers.BySize=, ReversedAs=, NoManualUnload= and
// Passengers.Allowed= widened, File.Taunt='s ~~. The hooks
// (TechnoClass::ReceiveDamage, Gamma 7's healing step, the insignia
// drawing, UnitClass's and BuildingClass's passenger answers, Gamma 2's
// reverse engineering) are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma7.h"
#include "library/gamma11.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>

using namespace W12n;

namespace {

// A plane whose own click is the deploy (unload) action.
struct Flyer : FakeAircraft
{
	int MouseOverObject(ObjectClass const *, bool) const override { return 4; }
};

void Read(Library::Id id, CCINIClass & ini, std::initializer_list<TechnoTypeClass *> types)
{
	Library::Clear();
	Library::Select(id);
	for (TechnoTypeClass * type : types) {
		Library::Read_Techno_Type(type, &ini);
	}
}

void TestCombatDelay()
{
	UnitTypeClass & tank = *new UnitTypeClass("G11HTANK"); // kept
	tank.Strength = 100;
	CCINIClass ini;
	ini.WriteString("G11HTANK", "SelfHealing.CombatDelay", "100");
	FakeUnit unit;
	unit.Type = &tank;
	unit.Health = 50;
	int const frame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 1000;
	using Library::Gamma11::Damaged;
	using Library::Gamma11::Heal_Paused;

	Read(Library::Id::Gamma10, ini, {&tank});
	Damaged(&unit, 10, true);
	Check("gamma10: never paused", !Heal_Paused(&unit));

	Read(Library::Id::Gamma11, ini, {&tank});
	Check("not hurt: heals", !Heal_Paused(&unit));
	Damaged(&unit, -10, true);
	Check("healing does not count", !Heal_Paused(&unit));
	Damaged(&unit, 10, false);
	Check("unaffected does not count", !Heal_Paused(&unit));
	Damaged(&unit, 10, true);
	Check("hurt: paused", Heal_Paused(&unit));
	Unsorted::CurrentFrame = 1099;
	Check("99 frames on: still", Heal_Paused(&unit));
	Unsorted::CurrentFrame = 1100;
	Check("100 frames on: heals", !Heal_Paused(&unit));
	Check("through Gamma 7's step", Library::Gamma7::Self_Healed(&unit, 51) == 51);
	Unsorted::CurrentFrame = 1101;
	Damaged(&unit, 1, true);
	Check("Gamma 7's step held", Library::Gamma7::Self_Healed(&unit, 51) == 50);
	Library::Gamma11::Forget_Techno(&unit);
	Check("forgotten: heals", !Heal_Paused(&unit));
	Unsorted::CurrentFrame = frame;
	Library::Clear();
}

void TestKeys()
{
	UnitTypeClass & van = *new UnitTypeClass("G11KVAN"); // kept
	van.Passengers = 4;
	UnitTypeClass & bus = *new UnitTypeClass("G11KBUS"); // kept
	bus.Passengers = 4;
	InfantryTypeClass & spy = *new InfantryTypeClass("G11KSPY"); // kept
	UnitTypeClass & copy = *new UnitTypeClass("G11KCOPY"); // kept
	BuildingTypeClass & plant = *new BuildingTypeClass("G11KPLANT"); // kept
	AircraftTypeClass & plane = *new AircraftTypeClass("G11KPLANE"); // kept
	plane.Passengers = 2;
	CCINIClass ini;
	ini.WriteString("G11KVAN", "Passengers.BySize", "no");
	ini.WriteString("G11KVAN", "InsigniaFrame.Veteran", "7");
	ini.WriteString("G11KSPY", "ReversedAs", "G11KPLANT");
	ini.WriteString("G11KCOPY", "ReversedAs", "none");
	ini.WriteString("G11KPLANT", "Passengers.Allowed", "G11KSPY");
	ini.WriteString("G11KPLANE", "NoManualUnload", "yes");
	auto const types = {static_cast<TechnoTypeClass *>(&van), static_cast<TechnoTypeClass *>(&bus),
		static_cast<TechnoTypeClass *>(&spy), static_cast<TechnoTypeClass *>(&copy),
		static_cast<TechnoTypeClass *>(&plant), static_cast<TechnoTypeClass *>(&plane)};
	FakeInfantry rider;
	rider.Type = new InfantryTypeClass("G11KRIDER"); // kept
	FakeInfantry agent;
	agent.Type = &spy;
	Flyer flyer;
	flyer.Type = &plane;

	Read(Library::Id::Gamma10, ini, types);
	CheckIs("gamma10: by size", Library::Gamma11::Passenger_Load(&van, 2, 5), 5);
	Check("gamma10: no frame", Library::Gamma11::Insignia_Frame(&van, 1) == -1);
	Check("gamma10: reversed as itself", Library::Gamma11::Reversed_As(&spy) == &spy);
	Check("gamma10: a building takes anyone", Library::Gamma7::Passenger_Allowed(&plant, &rider));
	CheckIs("gamma10: the plane unloads", Library::Gamma7::Manual_Object_Action(&flyer, &flyer), 4);

	Read(Library::Id::Gamma11, ini, types);
	CheckIs("BySize=no: the count", Library::Gamma11::Passenger_Load(&van, 2, 5), 2);
	Check("BySize=no: one seat each", Library::Gamma11::Passenger_Size(&van, 3.0) == 1.0);
	CheckIs("by size by default", Library::Gamma11::Passenger_Load(&bus, 2, 5), 5);
	Check("by size: the size", Library::Gamma11::Passenger_Size(&bus, 3.0) == 3.0);
	CheckIs("InsigniaFrame.Veteran=7", Library::Gamma11::Insignia_Frame(&van, 1), 7);
	CheckIs("others -1", Library::Gamma11::Insignia_Frame(&van, 2), -1);
	Check("ReversedAs= a building", Library::Gamma11::Reversed_As(&spy) == &plant);
	Check("ReversedAs=none: itself", Library::Gamma11::Reversed_As(&copy) == &copy);
	Check("a building's Passengers.Allowed=", !Library::Gamma7::Passenger_Allowed(&plant, &rider)
		&& Library::Gamma7::Passenger_Allowed(&plant, &agent));
	CheckIs("an aircraft's NoManualUnload=", Library::Gamma7::Manual_Object_Action(&flyer, &flyer), 7);
	Library::Clear();
}

void TestTaunts()
{
	HouseTypeClass * items[3];
	for (int i = 0; i < 3; ++i) {
		items[i] = new HouseTypeClass; // kept
		std::snprintf(items[i]->ID, sizeof(items[i]->ID), "G11Land%d", i);
		items[i]->ArrayIndex = i;
	}
	LentArray<HouseTypeClass *> lent(HouseTypeClass::Array, items, 3);
	CCINIClass ini;
	ini.WriteString("G11Land0", "File.Taunt", "Taunts\\tauam~~.wav");
	ini.WriteString("G11Land1", "File.Taunt", "Taunts\\tauru%02i.wav");
	char name[0x40];

	Library::Clear();
	Library::Select(Library::Id::Gamma10);
	Library::Read_General(&ini);
	Check("gamma10: ~~ is no placeholder", !Library::Gamma1::Taunt_Name(0, 3, name, sizeof name));

	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	Library::Read_General(&ini);
	Check("~~: the number", Library::Gamma1::Taunt_Name(0, 3, name, sizeof name)
		&& std::strcmp(name, "Taunts\\tauam03.wav") == 0);
	Check("%02i still read", Library::Gamma1::Taunt_Name(1, 8, name, sizeof name)
		&& std::strcmp(name, "Taunts\\tauru08.wav") == 0);
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestCombatDelay();
	TestKeys();
	TestTaunts();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
