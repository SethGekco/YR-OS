// Library Gamma 2 (Ares 0.2): CanBeOccupiedBy=, PoweredBy= and the
// lightning rods (LightningRod=, LightningRod.Modifier=).

#include "w12n_common.h"
#include "w24l_standinlocomotor.h"
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "map/mapclass.h"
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

void Read(CCINIClass & ini, std::initializer_list<TechnoTypeClass *> types)
{
	for (TechnoTypeClass * type : types) {
		Library::Read_Techno_Type(type, &ini);
	}
}

void TestOccupiers()
{
	BuildingTypeClass & bunker = *new BuildingTypeClass("G2BBUNK");
	BuildingTypeClass & open = *new BuildingTypeClass("G2BOPEN");
	BuildingTypeClass & plain = *new BuildingTypeClass("G2BPLAIN");
	InfantryTypeClass & gi = Soldier("G2BGI");
	InfantryTypeClass & engineer = Soldier("G2BENGI");
	CCINIClass ini;
	ini.WriteString("G2BBUNK", "CanBeOccupiedBy", " g2bgi , G2BNOSUCH");
	ini.WriteString("G2BOPEN", "CanBeOccupiedBy", "G2BNOSUCH");

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Read(ini, {&bunker, &open, &plain});
	Check("gamma1: anybody", Library::Gamma2::May_Occupy(&bunker, &engineer));
	Library::Select(Library::Id::Gamma2);
	Read(ini, {&bunker, &open, &plain});
	Check("listed: may", Library::Gamma2::May_Occupy(&bunker, &gi));
	Check("not listed: may not", !Library::Gamma2::May_Occupy(&bunker, &engineer));
	Check("no name a type has: anybody", Library::Gamma2::May_Occupy(&open, &engineer));
	Check("no key: anybody", Library::Gamma2::May_Occupy(&plain, &engineer));
	CCINIClass map;
	map.WriteString("G2BBUNK", "Strength", "200");
	Read(map, {&bunker});
	Check("a later read without the key keeps it", !Library::Gamma2::May_Occupy(&bunker, &engineer));
	map.WriteString("G2BBUNK", "CanBeOccupiedBy", "G2BNOSUCH");
	Read(map, {&bunker});
	Check("given again with no known name: anybody", Library::Gamma2::May_Occupy(&bunker, &engineer));
	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Read(ini, {&bunker});
	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Check("cleared: anybody", Library::Gamma2::May_Occupy(&bunker, &engineer));
	Library::Clear();
}

void TestPoweredBy()
{
	UnitTypeClass & robot = *new UnitTypeClass("G2BROBO");
	robot.DeactivateSound = -1;
	robot.ActivateSound = -1;
	UnitTypeClass & free = *new UnitTypeClass("G2BFREE");
	BuildingTypeClass & plant = *new BuildingTypeClass("G2BPLANT");
	BuildingTypeClass & other = *new BuildingTypeClass("G2BPLANT2");
	BuildingTypeClass & barracks = *new BuildingTypeClass("G2BBARR");
	for (BuildingTypeClass * type : {&plant, &other, &barracks}) {
		type->Powered = false;
		type->PoweredSpecial = false;
	}
	CCINIClass ini;
	ini.WriteString("G2BROBO", "PoweredBy", "G2BPLANT,G2BPLANT2");
	HouseClass & house = *new HouseClass; // kept
	house.Type = new HouseTypeClass("G2BHOME"); // kept: a house always has a country
	FakeBuilding barracksBuilding;
	FakeBuilding source;
	barracksBuilding.Type = &barracks;
	source.Type = &other;
	for (FakeBuilding * building : {&barracksBuilding, &source}) {
		building->Owner = &house;
		Place(*building, Centre(8, 8));
		building->HasPower = true;
	}
	BuildingClass * items[2] = {&barracksBuilding, &source};
	LentArray<BuildingClass *> lent(house.Buildings, items, 2);
	FakeUnit unit;
	unit.Type = &robot;
	unit.Owner = &house;
	Place(unit, Centre(5, 5));

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Read(ini, {&robot, &free});
	source.HasPower = false;
	Check("gamma1: powered", Library::Gamma2::Powered(&unit));
	Library::Gamma2::Power_By(&unit);
	Check("gamma1: on", !unit.Deactivated);
	source.HasPower = true;

	Library::Select(Library::Id::Gamma2);
	Read(ini, {&robot, &free});
	Check("a listed building working: powered", Library::Gamma2::Powered(&unit));
	Library::Gamma2::Power_By(&unit);
	Check("on", !unit.Deactivated);
	source.HasPower = false;
	Check("without power: not", !Library::Gamma2::Powered(&unit));
	Library::Gamma2::Power_By(&unit);
	Check("switched off", unit.Deactivated);
	Library::Gamma1::Operate(&unit);
	Check("Operator= does not switch it on", unit.Deactivated);
	source.HasPower = true;
	Library::Gamma2::Power_By(&unit);
	Check("on again", !unit.Deactivated);
	source.EMPLockRemaining = 10;
	Library::Gamma2::Power_By(&unit);
	Check("under EMP: off", unit.Deactivated);
	source.EMPLockRemaining = 0;
	source.InLimbo = true;
	Library::Gamma2::Power_By(&unit);
	Check("in limbo: still off", unit.Deactivated);
	source.InLimbo = false;
	source.Type = &plant;
	Library::Gamma2::Power_By(&unit);
	Check("the other listed type: on", !unit.Deactivated);
	source.Type = &barracks;
	Check("only unlisted buildings: not powered", !Library::Gamma2::Powered(&unit));
	unit.Type = &free;
	Check("no key: powered", Library::Gamma2::Powered(&unit));
	unit.Type = &robot;
	robot.PoweredUnit = true;
	source.Type = &plant;
	unit.Deactivated = true;
	house.PoweredUnitCenters = 0;
	Library::Gamma2::Power_By(&unit);
	Check("a robot tank without its centre: stays off", unit.Deactivated);
	house.PoweredUnitCenters = 1;
	Library::Gamma2::Power_By(&unit);
	Check("with it: on", !unit.Deactivated);
	robot.PoweredUnit = false;
	house.PoweredUnitCenters = 0;
	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	source.Type = &barracks;
	Check("cleared: powered", Library::Gamma2::Powered(&unit));
	Library::Clear();
}

void TestRods()
{
	BuildingTypeClass & rod = *new BuildingTypeClass("G2BROD");
	BuildingTypeClass & hut = *new BuildingTypeClass("G2BHUT");
	UnitTypeClass & tank = *new UnitTypeClass("G2BTANK");
	CCINIClass ini;
	ini.WriteString("G2BROD", "LightningRod", "yes");
	ini.WriteString("G2BROD", "LightningRod.Modifier", "50%");
	ini.WriteString("G2BHUT", "LightningRod.Modifier", "3.0");
	FakeBuilding tower;
	tower.Type = &rod;
	Place(tower, Centre(6, 5));
	FakeUnit car;
	car.Type = &tank;
	Place(car, Centre(5, 5));
	CellClass * const beside = MapClass::Instance.GetCellAt(CellStruct{6, 5});
	CellClass * const here = MapClass::Instance.GetCellAt(CellStruct{5, 5});
	beside->FirstObject = &tower;
	CoordStruct centre;
	tower.GetCoords(&centre);
	CellStruct const over{static_cast<short>(centre.X / 256), static_cast<short>(centre.Y / 256)};
	CellStruct const cell{5, 5};

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Read(ini, {&rod, &hut});
	CellStruct got = Library::Gamma2::Rod_Cell(cell);
	Check("gamma1: the cell", got.X == 5 && got.Y == 5);
	Library::Select(Library::Id::Gamma2);
	Read(ini, {&rod, &hut});
	got = Library::Gamma2::Rod_Cell(cell);
	Check("a rod nearest: over the rod", got.X == over.X && got.Y == over.Y);
	here->FirstObject = &car;
	got = Library::Gamma2::Rod_Cell(cell);
	Check("a tank nearer: the cell", got.X == 5 && got.Y == 5);
	here->FirstObject = nullptr;
	tower.Type = &hut;
	got = Library::Gamma2::Rod_Cell(cell);
	Check("a modifier without LightningRod: the cell", got.X == 5 && got.Y == 5);
	tower.Type = &rod;
	beside->FirstObject = nullptr;
	MapClass::Instance.GetCellAt(CellStruct{7, 5})->FirstObject = &tower;
	got = Library::Gamma2::Rod_Cell(cell);
	Check("two cells away: the cell", got.X == 5 && got.Y == 5);
	MapClass::Instance.GetCellAt(CellStruct{7, 5})->FirstObject = nullptr;

	int damage = 100;
	Library::Gamma2::Rod_Damage(&tower, &damage);
	Check("no bolt: as it is", damage == 100);
	Library::Gamma2::Lightning_Damage(true);
	Library::Gamma2::Rod_Damage(&tower, &damage);
	Check("a bolt: times the modifier", damage == 50);
	tower.Type = &hut;
	damage = 100;
	Library::Gamma2::Rod_Damage(&tower, &damage);
	Check("not a rod: as it is", damage == 100);
	Library::Gamma2::Lightning_Damage(false);
	tower.Type = &rod;
	Library::Gamma2::Rod_Damage(&tower, &damage);
	Check("the bolt over: as it is", damage == 100);
	Library::Select(Library::Id::Gamma1);
	Library::Gamma2::Lightning_Damage(true);
	Library::Gamma2::Rod_Damage(&tower, &damage);
	Check("gamma1: as it is", damage == 100);
	Library::Gamma2::Lightning_Damage(false);
	Library::Clear();
	// Off the map again: no owner to leave.
	tower.InLimbo = true;
	car.InLimbo = true;
}

} // namespace

int main()
{
	static World world;
	TestOccupiers();
	TestPoweredBy();
	TestRods();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
