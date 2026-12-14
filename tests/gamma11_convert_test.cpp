// Library Gamma 11 (Ares 2.0): type conversion (Promote.VeteranType=,
// Promote.EliteType=, Promote.*Experience=, Convert.Deploy=,
// Convert.Water=, Convert.Land=) and the types' own DeployDir=. The hooks
// (TechnoClass::Update's promotion, UnitClass::Deploy, FootClass::Update,
// the jumpjet's landing turn) are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma11.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>

using namespace W12n;

namespace {

UnitTypeClass & Vehicle(char const * id, int strength)
{
	UnitTypeClass & type = *new UnitTypeClass(id); // kept: types outlive the arrays
	type.Strength = strength;
	return type;
}

void Select(Library::Id id, CCINIClass & ini, std::initializer_list<TechnoTypeClass *> types)
{
	Library::Clear();
	Library::Select(id);
	for (TechnoTypeClass * type : types) {
		Library::Read_Techno_Type(type, &ini);
	}
}

void TestConvert()
{
	UnitTypeClass & tank = Vehicle("G11CTANK", 200);
	tank.Ammo = 6;
	UnitTypeClass & heavy = Vehicle("G11CHEAVY", 400);
	heavy.Ammo = 2;
	heavy.Cloakable = true;
	heavy.ROT = 3;
	UnitTypeClass & truck = Vehicle("G11CTRUCK", 100);
	UnitTypeClass & carrier = Vehicle("G11CCARRY", 100);
	carrier.Passengers = 2;
	UnitTypeClass & psychic = Vehicle("G11CPSY", 100);
	WarheadTypeClass & control = *new WarheadTypeClass("G11CMIND"); // kept
	control.MindControl = true;
	WeaponTypeClass & beam = *new WeaponTypeClass("G11CBEAM"); // kept
	beam.Warhead = &control;
	psychic.Weapon[0].WeaponType = &beam;
	InfantryTypeClass & soldier = *new InfantryTypeClass("G11CSOLDIER"); // kept
	CCINIClass ini;
	HouseClass & home = *new HouseClass; // kept
	home.Type = new HouseTypeClass("G11CHOME"); // kept
	FakeUnit unit;
	unit.Type = &tank;
	unit.Owner = &home;
	unit.Health = 100;
	unit.Ammo = 5;

	Select(Library::Id::Gamma10, ini, {&tank, &heavy});
	Check("gamma10: none", !Library::Gamma11::Convert(&unit, &heavy) && unit.Type == &tank);

	Select(Library::Id::Gamma11, ini, {&tank, &heavy});
	Check("converted", Library::Gamma11::Convert(&unit, &heavy) && unit.Type == &heavy);
	CheckIs("health: the same share", unit.Health, 200);
	CheckIs("ammo cut to the new type's", unit.Ammo, 2);
	Check("cloakable as the new type", unit.Cloakable);
	Check("not into a soldier", !Library::Gamma11::Convert(&unit, &soldier) && unit.Type == &heavy);
	Check("no mind control part it was not made with", !Library::Gamma11::Convert(&unit, &psychic));

	FakeUnit van;
	van.Type = &carrier;
	van.Owner = &home;
	van.Health = 100;
	FakeInfantry rider;
	rider.Type = &soldier;
	static_cast<TechnoTypeClass &>(soldier).Size = 1.0;
	van.Passengers.AddPassenger(&rider);
	Check("its passengers must fit", !Library::Gamma11::Convert(&van, &truck) && van.Type == &carrier);
	van.Passengers.FirstPassenger = nullptr;
	van.Passengers.NumPassengers = 0;
	Check("empty: it may", Library::Gamma11::Convert(&van, &truck));
	Library::Clear();
}

void TestPromote()
{
	UnitTypeClass & cadet = Vehicle("G11PCADET", 100);
	UnitTypeClass & sergeant = Vehicle("G11PSERGE", 100);
	UnitTypeClass & general = Vehicle("G11PGEN", 100);
	CCINIClass ini;
	ini.WriteString("G11PCADET", "Promote.VeteranType", "G11PSERGE");
	ini.WriteString("G11PCADET", "Promote.EliteType", "G11PGEN");
	ini.WriteString("G11PCADET", "Promote.VeteranExperience", "-1.0");
	ini.WriteString("G11PSERGE", "Promote.EliteType", "G11PGEN");
	HouseClass & home = *new HouseClass; // kept
	home.Type = new HouseTypeClass("G11PHOME"); // kept
	FakeUnit unit;
	unit.Type = &cadet;
	unit.Owner = &home;
	unit.Health = 100;
	auto const types = {static_cast<TechnoTypeClass *>(&cadet), static_cast<TechnoTypeClass *>(&sergeant),
		static_cast<TechnoTypeClass *>(&general)};

	Select(Library::Id::Gamma10, ini, types);
	unit.Veterancy.Veterancy = 1.0f;
	Library::Gamma11::Promoted(&unit, 2, 1);
	Check("gamma10: kept", unit.Type == &cadet);

	Select(Library::Id::Gamma11, ini, types);
	Library::Gamma11::Promoted(&unit, -1, 1);
	Check("not before the first count", unit.Type == &cadet);
	Library::Gamma11::Promoted(&unit, 2, 1);
	Check("veteran: the sergeant", unit.Type == &sergeant);
	Check("one rank less: a rookie sergeant", unit.Veterancy.Veterancy == 0.0f);
	Library::Gamma11::Promoted(&unit, 1, 1);
	Check("no change, no conversion", unit.Type == &sergeant);
	unit.Type = &cadet;
	unit.Veterancy.Veterancy = 2.0f;
	Library::Gamma11::Promoted(&unit, 2, 0);
	Check("straight to elite: the general", unit.Type == &general && unit.Veterancy.Veterancy == 2.0f);
	Library::Clear();
}

void TestDeployAndCells()
{
	UnitTypeClass & siege = Vehicle("G11DSIEGE", 100);
	siege.IsSimpleDeployer = true;
	UnitTypeClass & fort = Vehicle("G11DFORT", 100);
	UnitTypeClass & amphibian = Vehicle("G11DAMPH", 100);
	UnitTypeClass & boat = Vehicle("G11DBOAT", 100);
	AnimTypeClass & anim = *new AnimTypeClass; // kept
	std::strcpy(anim.ID, "G11DANIM");
	CCINIClass ini;
	ini.WriteString("G11DSIEGE", "Convert.Deploy", "G11DFORT");
	ini.WriteString("G11DSIEGE", "DeployDir", "2");
	ini.WriteString("G11DAMPH", "Convert.Water", "G11DBOAT");
	ini.WriteString("G11DBOAT", "Convert.Land", "G11DAMPH");
	HouseClass & home = *new HouseClass; // kept
	home.Type = new HouseTypeClass("G11DHOME"); // kept
	auto const types = {static_cast<TechnoTypeClass *>(&siege), static_cast<TechnoTypeClass *>(&fort),
		static_cast<TechnoTypeClass *>(&amphibian), static_cast<TechnoTypeClass *>(&boat)};

	FakeUnit unit;
	unit.Type = &siege;
	unit.Owner = &home;
	unit.Health = 100;
	unit.Deployed = true;

	Select(Library::Id::Gamma10, ini, types);
	Check("gamma10: no deploy conversion", !Library::Gamma11::Deploy_Converted(&unit) && unit.Deployed);
	Check("gamma10: gamemd's turn and direction", Library::Gamma11::Turns_To_Deploy(&unit)
		&& Library::Gamma11::Deploy_Dir(&unit, 96) == 96);

	Select(Library::Id::Gamma11, ini, types);
	Check("no DeployingAnim: no turn", !Library::Gamma11::Turns_To_Deploy(&unit)
		&& !Library::Gamma11::Turning_To_Deploy(&unit, 96));
	Check("its own direction", Library::Gamma11::Deploy_Dir(&unit, 96) == 64);
	siege.DeployingAnim = &anim;
	Check("with a DeployingAnim: turns", Library::Gamma11::Turns_To_Deploy(&unit));
	unit.Deploying = false;
	Check("turning first", Library::Gamma11::Turning_To_Deploy(&unit, 96) && unit.Deploying);
	DirStruct facing = unit.PrimaryFacing.Current();
	facing.Raw = static_cast<unsigned short>(64 << 8);
	unit.PrimaryFacing.SetCurrent(facing);
	Check("facing it: no turn", !Library::Gamma11::Turning_To_Deploy(&unit, 96));
	siege.DeployingAnim = nullptr;
	Check("deployed: converted", Library::Gamma11::Deploy_Converted(&unit) && unit.Type == &fort);
	Check("and movable", !unit.Deployed);
	Check("the fort has no deploy conversion", !Library::Gamma11::Deploy_Converted(&unit));

	FakeUnit swimmer;
	swimmer.Type = &amphibian;
	swimmer.Owner = &home;
	swimmer.Health = 100;
	swimmer.IsAlive = true;
	swimmer.InLimbo = false;
	Place(swimmer, Centre(4, 4));
	CellClass * const cell = MapClass::Instance.GetCellAt(CellStruct{4, 4});
	LandType const land = cell->Land;
	cell->Land = LandType::Clear;
	Library::Gamma11::Convert_On_Cell(&swimmer);
	Check("on land: stays", swimmer.Type == &amphibian);
	cell->Land = LandType::Water;
	Library::Gamma11::Convert_On_Cell(&swimmer);
	Check("on water: the boat", swimmer.Type == &boat);
	cell->Land = LandType::Beach;
	Library::Gamma11::Convert_On_Cell(&swimmer);
	Check("a beach is wet", swimmer.Type == &boat);
	cell->Land = LandType::Clear;
	Library::Gamma11::Convert_On_Cell(&swimmer);
	Check("back on land", swimmer.Type == &amphibian);
	cell->Land = land;
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestConvert();
	TestPromote();
	TestDeployAndCells();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
