// Library Gamma 12 (Ares 3.0), the second batch: ClonedAs= (Clone_Type),
// Operator= as a list of InfantryTypes and VehicleTypes (Gamma 1's
// Operated and Is_Operator; Unoperated), the rubble keeping TogglePower=
// and Unsellable= (Gamma 1's Leave_Rubble) and the RepairTrench cursor
// (Gamma 9's Cursor_Of). The hooks (Gamma 2's cloning and prism receiver,
// TechnoClass::UpdateCloak, InfantryClass::Guard_Deployer's IsDesolator=,
// Gamma 9's Action_Cursor) are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma12.h"
#include "library/gamma9.h"
#include "library/gamma9cursor.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <initializer_list>
#include <vector>

using namespace W12n;

namespace {

void TestClones()
{
	InfantryTypeClass & gi = *new InfantryTypeClass("G12KGI"); // kept
	InfantryTypeClass & clone = *new InfantryTypeClass("G12KCLONE"); // kept
	UnitTypeClass & tank = *new UnitTypeClass("G12KTANK"); // kept
	UnitTypeClass & twin = *new UnitTypeClass("G12KTWIN"); // kept
	UnitTypeClass & odd = *new UnitTypeClass("G12KODD"); // kept
	UnitTypeClass & lone = *new UnitTypeClass("G12KLONE"); // kept
	CCINIClass ini;
	ini.WriteString("G12KGI", "ClonedAs", "g12kclone");
	ini.WriteString("G12KTANK", "ClonedAs", "G12KTWIN");
	ini.WriteString("G12KODD", "ClonedAs", "G12KGI");
	ini.WriteString("G12KLONE", "ClonedAs", "G12KNOSUCH");

	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&gi, &tank, &odd, &lone}) {
		Library::Read_Techno_Type(type, &ini);
	}
	Check("gamma11: the same type", Library::Gamma12::Clone_Type(&gi) == &gi && Library::Gamma12::Clone_Type(&tank) == &tank);
	Library::Select(Library::Id::Gamma12);
	for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&gi, &tank, &odd, &lone}) {
		Library::Read_Techno_Type(type, &ini);
	}
	Check("an InfantryType for infantry", Library::Gamma12::Clone_Type(&gi) == &clone);
	Check("a VehicleType for a vehicle", Library::Gamma12::Clone_Type(&tank) == &twin);
	Check("the other kind: the same type", Library::Gamma12::Clone_Type(&odd) == &odd);
	Check("an unknown name: the same type", Library::Gamma12::Clone_Type(&lone) == &lone);
	Check("no key: the same type", Library::Gamma12::Clone_Type(&twin) == &twin);
	ini.WriteString("G12KGI", "ClonedAs", "none");
	Library::Read_Techno_Type(&gi, &ini);
	Check("none: the same type", Library::Gamma12::Clone_Type(&gi) == &gi);
	Library::Clear();
	Check("cleared", Library::Gamma12::Clone_Type(&tank) == &tank);
}

void TestOperators()
{
	InfantryTypeClass & pilot = *new InfantryTypeClass("G12OPILOT"); // kept
	UnitTypeClass & drone = *new UnitTypeClass("G12ODRONE"); // kept
	UnitTypeClass & cart = *new UnitTypeClass("G12OCART"); // kept
	UnitTypeClass & mech = *new UnitTypeClass("G12OMECH"); // kept
	mech.Passengers = 2;
	UnitTypeClass & box = *new UnitTypeClass("G12OBOX"); // kept
	box.Passengers = 1;
	UnitTypeClass & loose = *new UnitTypeClass("G12OLOOSE"); // kept
	CCINIClass ini;
	ini.WriteString("G12OMECH", "Operator", "G12OPILOT, g12odrone");
	ini.WriteString("G12OBOX", "Operator", "_ANY_");
	ini.WriteString("G12OLOOSE", "Operator", "G12ONOSUCH,");

	FakeUnit unit;
	unit.Type = &mech;
	FakeInfantry flyer;
	flyer.Type = &pilot;
	FakeUnit robot;
	robot.Type = &drone;
	FakeUnit wagon;
	wagon.Type = &cart;

	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&mech, &box, &loose}) {
		Library::Read_Techno_Type(type, &ini);
	}
	Check("gamma11: a list names no soldier, none needed", Library::Gamma1::Operated(&unit)
		&& !Library::Gamma12::Unoperated(&unit));
	unit.Type = &box;
	unit.Passengers.FirstPassenger = &robot;
	Check("gamma11: _ANY_ takes soldiers only", !Library::Gamma1::Operated(&unit));

	Library::Select(Library::Id::Gamma12);
	for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&mech, &box, &loose}) {
		Library::Read_Techno_Type(type, &ini);
	}
	Check("_ANY_: a vehicle will do", Library::Gamma1::Operated(&unit));
	unit.Type = &mech;
	unit.Passengers.FirstPassenger = nullptr;
	Check("the list, nobody inside", !Library::Gamma1::Operated(&unit) && Library::Gamma12::Unoperated(&unit));
	unit.Passengers.FirstPassenger = &wagon;
	Check("another vehicle", !Library::Gamma1::Operated(&unit) && !Library::Gamma1::Is_Operator(&unit, &wagon));
	wagon.NextObject = &robot;
	Check("a listed vehicle behind it", Library::Gamma1::Operated(&unit) && Library::Gamma1::Is_Operator(&unit, &robot)
		&& !Library::Gamma12::Unoperated(&unit));
	wagon.NextObject = nullptr;
	unit.Passengers.FirstPassenger = &flyer;
	Check("a listed soldier", Library::Gamma1::Operated(&unit) && Library::Gamma1::Is_Operator(&unit, &flyer));
	unit.Type = &loose;
	unit.Passengers.FirstPassenger = nullptr;
	Check("no name known: none needed", Library::Gamma1::Operated(&unit) && !Library::Gamma1::Needs_Operator(&unit));
	Library::Clear();
	unit.Type = &mech;
	Check("cleared", Library::Gamma1::Operated(&unit) && !Library::Gamma12::Unoperated(&unit));
	unit.Type = nullptr;
	flyer.Type = nullptr;
	robot.Type = nullptr;
	wagon.Type = nullptr;
}

// Rubble, as Gamma 1's trench test makes it.
std::vector<FakeBuilding *> Made;

class Rubble_Type : public BuildingTypeClass
{
public:
	using BuildingTypeClass::BuildingTypeClass;
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		FakeBuilding * const building = new FakeBuilding; // kept
		building->Type = this;
		building->Owner = owner;
		building->UnlimboResult = true;
		Made.push_back(building);
		return building;
	}
};

void TestRubble()
{
	Rubble_Type & wall = *new Rubble_Type("G12RWALL"); // kept
	Rubble_Type & ruin = *new Rubble_Type("G12RRUIN"); // kept
	wall.Strength = 300;
	ruin.Strength = 200;
	CCINIClass ini;
	ini.WriteString("G12RWALL", "Rubble.Destroyed", "G12RRUIN");
	ini.WriteString("G12RRUIN", "Rubble.Intact", "G12RWALL");
	HouseClass & house = *new HouseClass; // kept
	house.Type = new HouseTypeClass("G12RHOME"); // kept
	FakeBuilding & standing = *new FakeBuilding; // kept
	standing.Type = &wall;
	standing.Owner = &house;
	standing.Location = Centre(5, 5);

	for (Library::Id const id : {Library::Id::Gamma11, Library::Id::Gamma12}) {
		ruin.Capturable = true;
		ruin.TogglePower = true;
		ruin.Unsellable = false;
		ruin.CanBeOccupied = true;
		Library::Clear();
		Library::Select(id);
		Library::Read_Techno_Type(&wall, &ini);
		Library::Read_Techno_Type(&ruin, &ini);
		Made.clear();
		Library::Gamma1::Leave_Rubble(&standing);
		bool const made = Made.size() == 1 && Made[0]->Type == &ruin;
		if (id == Library::Id::Gamma11) {
			Check("gamma11: all forced", made && !ruin.Capturable && !ruin.TogglePower && ruin.Unsellable
				&& !ruin.CanBeOccupied);
		} else {
			Check("gamma12: TogglePower= and Unsellable= its own", made && ruin.TogglePower && !ruin.Unsellable);
			Check("gamma12: no capture, no occupants", !ruin.Capturable && !ruin.CanBeOccupied);
		}
		for (FakeBuilding * const building : Made) {
			Retire(*building);
		}
	}
	Library::Clear();
	Retire(standing);
	Made.clear();
}

void TestCursor()
{
	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	Check("gamma11: no RepairTrench", Library::Gamma9::Cursor_Of("RepairTrench") == -1);
	Library::Clear();
	Library::Select(Library::Id::Gamma12);
	int const trench = Library::Gamma9::Cursor_Of("repairtrench");
	Check("gamma12: RepairTrench after Ares' own", trench == Library::Gamma9::FirstNamedCursor + 7);
	DisplayClass::MouseCursor const * const data = Library::Gamma9::Cursor_Data(trench);
	Check("Repair's frames", data != nullptr && data->Frame == 150 && data->Count == 20 && data->Interval == 4
		&& data->MiniFrame == -1 && data->HotX == 0x3039 && data->HotY == 0x3039);
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestClones();
	TestOperators();
	TestRubble();
	TestCursor();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
