// Library Gamma 2 (Ares 0.2): chronoshifted buildings (SW.AffectsTarget=
// buildings, Chronosphere.ReconsiderBuildings=, .AffectsUndeployable=,
// .BlowUnplaceable=, [BuildingType] Chronoshift.IsVehicle=):
// Chrono_Building_Mode, Chrono_Collect, Chrono_Shift_Buildings.

#include "w12n_common.h"
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <vector>

using namespace W12n;

namespace {

// A building type that fits only on the cells the test lists.
struct Spot : BuildingTypeClass
{
	explicit Spot(char const * id) : BuildingTypeClass(id) {}
	bool CanPlaceHere(CellStruct * cell, HouseClass *) const override
	{
		for (CellStruct const & free : Free) {
			if (free.X == cell->X && free.Y == cell->Y) {
				return true;
			}
		}
		return false;
	}
	std::vector<CellStruct> Free;
};

// A building that records where it goes and what hits it.
struct Shifted : BuildingClass
{
	bool Limbo() override
	{
		++Limbos;
		InLimbo = true;
		return true;
	}
	bool Unlimbo(CoordStruct const & coords, DirType) override
	{
		Placed.push_back(coords);
		Location = coords;
		InLimbo = false;
		return true;
	}
	DamageState ReceiveDamage(int * damage, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *) override
	{
		Damage += *damage;
		return DamageState::Unaffected;
	}
	bool IsIronCurtained() const override { return Curtained; }
	Mission GetCurrentMission() const override { return Current; }
	int Limbos = 0;
	int Damage = 0;
	bool Curtained = false;
	Mission Current = Mission::Guard;
	std::vector<CoordStruct> Placed;
};

SuperWeaponTypeClass & Super(char const * id, int kind)
{
	SuperWeaponTypeClass & type = *new SuperWeaponTypeClass(id); // kept, as the other tests' types
	type.Type = kind;
	return type;
}

bool At(Shifted const & building, int x, int y)
{
	CoordStruct const want = Centre(x, y);
	return !building.Placed.empty() && building.Placed.back().X == want.X && building.Placed.back().Y == want.Y;
}

void Setup(Shifted & building, Spot & type, HouseClass & owner, int x, int y)
{
	Place(building, Centre(x, y));
	building.Type = &type;
	building.Owner = &owner;
	building.Placed.clear();
	building.Limbos = 0;
	building.Damage = 0;
}

void TestChronoBuildings()
{
	SuperWeaponTypeClass & plain = Super("G2BPLAIN", 3);
	SuperWeaponTypeClass & keyed = Super("G2BKEYED", 3);
	SuperWeaponTypeClass & soft = Super("G2BSOFT", 3);
	SuperWeaponTypeClass & warp = Super("G2BWARP", 4);
	Spot & hall = *new Spot("G2BHALL"); // kept
	Spot & pack = *new Spot("G2BPACK");
	Spot & yard = *new Spot("G2BYARD");
	hall.Strength = 900;
	pack.Strength = 400;
	yard.Strength = 1000;
	hall.Warpable = true;
	pack.Warpable = true;
	yard.Warpable = true;
	yard.UndeploysInto = new UnitTypeClass("G2BMCV"); // kept
	CCINIClass ini;
	ini.WriteString("G2BKEYED", "SW.AffectsTarget", "buildings,units");
	ini.WriteString("G2BSOFT", "SW.AffectsTarget", "infantry");
	ini.WriteString("G2BSOFT", "Chronosphere.AffectsUndeployable", "yes");
	ini.WriteString("G2BSOFT", "Chronosphere.BlowUnplaceable", "no");
	ini.WriteString("G2BPACK", "Chronoshift.IsVehicle", "yes");
	auto const read = [&]() {
		for (SuperWeaponTypeClass * type : {&plain, &keyed, &soft, &warp}) {
			Library::Read_Super_Weapon_Type(type, &ini);
		}
		for (Spot * type : {&hall, &pack, &yard}) {
			Library::Read_Techno_Type(type, &ini);
		}
	};
	HouseClass & house = *new HouseClass; // kept
	HouseClass & foe = *new HouseClass;
	house.ArrayIndex = 14;
	foe.ArrayIndex = 15;
	std::vector<SuperClass *> supers;
	for (int i = 0; i < SuperWeaponTypeClass::Array.Count; ++i) {
		SuperClass * const super = new SuperClass{}; // kept
		super->Type = SuperWeaponTypeClass::Array.Items[i];
		super->Owner = &house;
		house.Supers.AddItem(super);
		supers.push_back(super);
	}
	SuperClass * const warping = supers[warp.ArrayIndex];
	warping->ChronoMapCoords = CellStruct{5, 5};
	CellStruct const target{8, 5};
	SuperClass * dependent = nullptr;
	auto const aim = [&](SuperWeaponTypeClass & sphere) {
		Library::Gamma2::Post_Dependent(supers[sphere.ArrayIndex], 4);
		Library::Gamma2::Pre_Dependent(&house, dependent);
	};
	// Kept: the 32-bit build's destructor (gamemd's) reads the type unchecked.
	Shifted & building = *new Shifted;
	Shifted & vehicle = *new Shifted;
	Shifted & mcv = *new Shifted;
	using namespace Library::Gamma2;

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	read();
	Setup(building, hall, foe, 5, 5);
	Check("gamma1: buildings stay", Chrono_Building_Mode(warping, &building) == 0);

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	read();
	aim(plain);
	Setup(building, hall, foe, 5, 5);
	Setup(vehicle, pack, foe, 6, 5);
	Setup(mcv, yard, foe, 5, 6);
	Check("default keys: a building stays, Chronoshift.IsVehicle=yes goes as a vehicle",
		Chrono_Building_Mode(warping, &building) == 0 && Chrono_Building_Mode(warping, &vehicle) == 2
		&& Chrono_Building_Mode(warping, &mcv) == 0);

	aim(keyed);
	Check("SW.AffectsTarget=buildings,units", Chrono_Building_Mode(warping, &building) == 1
		&& Chrono_Building_Mode(warping, &vehicle) == 2 && Chrono_Building_Mode(warping, &mcv) == 1);
	hall.Free = {CellStruct{8, 5}};
	pack.Free = {CellStruct{10, 6}};
	yard.Free = {};
	Chrono_Collect(warping, &building);
	Chrono_Collect(warping, &building); // a second cell of it
	Chrono_Collect(warping, &vehicle);
	Chrono_Collect(warping, &mcv);
	Chrono_Shift_Buildings(warping, target);
	Check("a building to its cell moved, once", At(building, 8, 5) && building.Limbos == 1 && building.Damage == 0);
	Check("a vehicle to the nearest place that fits", At(vehicle, 10, 6) && vehicle.Damage == 0);
	Check("no place: back and destroyed (BlowUnplaceable=yes)", At(mcv, 5, 6) && mcv.Damage == yard.Strength);
	Chrono_Shift_Buildings(warping, target);
	Check("the list is used up", building.Limbos == 1);

	Setup(building, hall, foe, 5, 5);
	building.Curtained = true;
	Check("curtained: stays", Chrono_Building_Mode(warping, &building) == 0);
	building.Curtained = false;
	building.Current = Mission::Selling;
	Check("selling: stays", Chrono_Building_Mode(warping, &building) == 0);
	building.Current = Mission::Guard;

	aim(soft);
	Setup(mcv, yard, foe, 5, 6);
	Check("AffectsUndeployable=yes: UndeploysInto= goes as a vehicle whatever SW.AffectsTarget=",
		Chrono_Building_Mode(warping, &mcv) == 2 && Chrono_Building_Mode(warping, &building) == 0
		&& Chrono_Building_Mode(warping, &vehicle) == 0);
	Chrono_Collect(warping, &mcv);
	Chrono_Shift_Buildings(warping, target);
	Check("BlowUnplaceable=no: back, unharmed", At(mcv, 5, 6) && mcv.Damage == 0 && mcv.Limbos == 1);

	Library::Clear();
	for (SuperClass * super : supers) {
		super->Type = nullptr;
		super->Owner = nullptr;
	}
	house.Supers.Count = 0;
	for (Shifted * shifted : {&building, &vehicle, &mcv}) {
		shifted->Owner = nullptr;
	}
}

} // namespace

int main()
{
	static World world;
	TestChronoBuildings();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
