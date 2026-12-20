// Library Delta 6 (Phobos 0.5): delta6force.cpp. ForceWeapon.UnderEMP=,
// ForceWeapon.InRange= and ForceAAWeapon.InRange= with their keys, and
// the weapons forced by the target's kind (the hook in Delta 4's
// Select_Weapon is checked by the code review).

#include "w10a_world.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <initializer_list>

using namespace W10a;

namespace {

template <class Base>
struct Aloft : Base
{
	bool IsInAir() const override { return Air; }
	bool Air = false;
};

void Read(Library::Id id, CCINIClass & ini, std::initializer_list<TechnoTypeClass *> types)
{
	Library::Clear();
	Library::Select(id);
	Library::Read_General(&ini);
	for (TechnoTypeClass * type : types) {
		Library::Read_Techno_Type(type, &ini);
	}
}

CoordStruct At(int cells)
{
	return CoordStruct{128 + cells * 256, 128, 0};
}

void TestForce()
{
	static WeaponTypeClass guns[11];
	UnitTypeClass & tank = *new UnitTypeClass("D6FTANK"); // kept
	for (int i = 0; i < 11; ++i) {
		guns[i].Range = 512;
		tank.Weapon[i].WeaponType = &guns[i];
	}
	UnitTypeClass & car = *new UnitTypeClass("D6FCAR");   // kept
	UnitTypeClass & boat = *new UnitTypeClass("D6FBOAT"); // kept
	boat.Naval = true;
	InfantryTypeClass & man = *new InfantryTypeClass("D6FMAN"); // kept
	BuildingTypeClass & tower = *new BuildingTypeClass("D6FTOWER"); // kept
	tower.BuildCat = 5;
	BuildingTypeClass & shed = *new BuildingTypeClass("D6FSHED"); // kept
	AircraftTypeClass & jet = *new AircraftTypeClass("D6FJET"); // kept

	FakeUnit firer;
	firer.Type = &tank;
	firer.Location = At(0);
	Aloft<FakeUnit> vehicle;
	vehicle.Type = &car;
	FakeUnit ship;
	ship.Type = &boat;
	ship.Location = At(10);
	FakeInfantry soldier;
	soldier.Type = &man;
	soldier.Location = At(10);
	FakeBuilding defense;
	defense.Type = &tower;
	defense.Location = At(10);
	FakeBuilding plain;
	plain.Type = &shed;
	plain.Location = At(10);
	Aloft<FakeAircraft> plane;
	plane.Type = &jet;
	plane.Location = At(10);

	CCINIClass ini;
	ini.WriteString("D6FTANK", "ForceWeapon.UnderEMP", "1");
	ini.WriteString("D6FTANK", "ForceWeapon.InRange", "2,-1");
	ini.WriteString("D6FTANK", "ForceWeapon.InRange.Overrides", "3,6");
	ini.WriteString("D6FTANK", "ForceWeapon.Infantry", "3");
	ini.WriteString("D6FTANK", "ForceWeapon.Units", "4");
	ini.WriteString("D6FTANK", "ForceWeapon.Naval.Units", "5");
	ini.WriteString("D6FTANK", "ForceWeapon.Defenses", "6");
	ini.WriteString("D6FTANK", "ForceWeapon.Buildings", "7");
	ini.WriteString("D6FTANK", "ForceAAWeapon.Aircraft", "8");
	ini.WriteString("D6FTANK", "ForceWeapon.Aircraft", "9");
	ini.WriteString("D6FTANK", "ForceAAWeapon.Units", "10");
	auto const types = {static_cast<TechnoTypeClass *>(&tank)};

	Read(Library::Id::Delta5, ini, types);
	vehicle.Location = At(10);
	CheckIs("Delta5: none", Library::Delta6::Forced_Weapon(&firer, &vehicle), -1);

	Read(Library::Id::Delta6, ini, types);
	vehicle.Location = At(20);
	vehicle.EMPLockRemaining = 50;
	CheckIs("under EMP, far: UnderEMP=", Library::Delta6::Forced_Weapon(&firer, &vehicle), 1);
	vehicle.EMPLockRemaining = 0;
	vehicle.Location = At(2);
	CheckIs("2 cells, within the first's 3: its weapon", Library::Delta6::Forced_Weapon(&firer, &vehicle), 2);
	vehicle.Location = At(5);
	CheckIs("5 cells, within the -1's 6: the normal choice", Library::Delta6::Forced_Weapon(&firer, &vehicle), -1);
	vehicle.Location = At(10);
	CheckIs("past both: Units=", Library::Delta6::Forced_Weapon(&firer, &vehicle), 4);
	CheckIs("a Naval=yes vehicle: Naval.Units=", Library::Delta6::Forced_Weapon(&firer, &ship), 5);
	CheckIs("infantry: Infantry=", Library::Delta6::Forced_Weapon(&firer, &soldier), 3);
	CheckIs("a BuildCat=Combat building: Defenses=", Library::Delta6::Forced_Weapon(&firer, &defense), 6);
	CheckIs("another building: Buildings=", Library::Delta6::Forced_Weapon(&firer, &plain), 7);
	plane.Air = true;
	CheckIs("an aircraft in the air: ForceAAWeapon.Aircraft=", Library::Delta6::Forced_Weapon(&firer, &plane), 8);
	plane.Air = false;
	CheckIs("on the ground: ForceWeapon.Aircraft=", Library::Delta6::Forced_Weapon(&firer, &plane), 9);
	vehicle.Air = true;
	CheckIs("a vehicle in the air: ForceAAWeapon.Units=", Library::Delta6::Forced_Weapon(&firer, &vehicle), 10);
	vehicle.Air = false;
	CellClass * const ground = MapClass::Instance.GetCellAt(CellStruct{2, 0});
	CheckIs("the ground, TechnoOnly= (yes): none", Library::Delta6::Forced_Weapon(&firer, ground), -1);
	ini.WriteString("D6FTANK", "ForceWeapon.InRange.TechnoOnly", "no");
	Read(Library::Id::Delta6, ini, types);
	CheckIs("TechnoOnly=no: the ground in range", Library::Delta6::Forced_Weapon(&firer, ground), 2);

	// The air list in place of the ground one, the weapons' own ranges.
	UnitTypeClass & flak = *new UnitTypeClass("D6FFLAK"); // kept
	static WeaponTypeClass shortGun;
	shortGun.Range = 512;
	static WeaponTypeClass longGun;
	longGun.Range = 1024;
	flak.Weapon[0].WeaponType = &shortGun;
	flak.Weapon[1].WeaponType = &longGun;
	FakeUnit gunner;
	gunner.Type = &flak;
	gunner.Location = At(0);
	CCINIClass aa;
	aa.WriteString("D6FFLAK", "ForceWeapon.InRange", "0");
	aa.WriteString("D6FFLAK", "ForceAAWeapon.InRange", "1");
	Read(Library::Id::Delta6, aa, {&flak});
	plane.Air = true;
	plane.Location = At(3);
	CheckIs("in the air at 3 cells: the AA list's 4-cell weapon", Library::Delta6::Forced_Weapon(&gunner, &plane), 1);
	vehicle.Location = At(3);
	CheckIs("on the ground at 3 cells: past the 2-cell weapon", Library::Delta6::Forced_Weapon(&gunner, &vehicle), -1);
	vehicle.Location = At(1);
	CheckIs("on the ground at 1 cell: the ground list's", Library::Delta6::Forced_Weapon(&gunner, &vehicle), 0);
	plane.Location = At(1);
	CheckIs("in the air at 1 cell: the AA list only", Library::Delta6::Forced_Weapon(&gunner, &plane), 1);
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestForce();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
