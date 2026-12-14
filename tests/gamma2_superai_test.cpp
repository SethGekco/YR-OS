// Library Gamma 2 (Ares 0.2): the superweapons' targeting keys
// (SW.AutoFire=, SW.ManualFire=, SW.ShowCameo=, SW.RequiresTarget=,
// SW.RequiresHouse=, SW.AITargeting=).

#include "w12n_common.h"
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

SuperWeaponTypeClass & Super(char const * id, int kind)
{
	SuperWeaponTypeClass & type = *new SuperWeaponTypeClass(id); // kept, as the other tests' types
	type.Type = kind;
	return type;
}

CellStruct Cell_Of(ObjectClass const & object)
{
	CoordStruct where;
	object.GetCoords(&where);
	return CellStruct{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
}

void TestKeys()
{
	SuperWeaponTypeClass & nuke = Super("G2ANUKE", 0);
	SuperWeaponTypeClass & storm = Super("G2ASTORM", 2);
	SuperWeaponTypeClass & sphere = Super("G2ASPHERE", 3);
	SuperWeaponTypeClass & shield = Super("G2ASHIELD", 10);
	SuperWeaponTypeClass & reveal = Super("G2AREVEAL", 11);
	SuperWeaponTypeClass & sonar = Super("G2ASONAR", 3);
	SuperWeaponTypeClass & blast = Super("G2ABLAST", 3);
	SuperWeaponTypeClass & deliver = Super("G2ADELIVER", 3);
	SuperWeaponTypeClass & based = Super("G2ABASED", 0);
	SuperWeaponTypeClass & quiet = Super("G2AQUIET", 0);
	SuperWeaponTypeClass & both = Super("G2ABOTH", 0);
	CCINIClass ini;
	ini.WriteString("G2ASONAR", "Type", "SonarPulse");
	ini.WriteString("G2ABLAST", "Type", "GenericWarhead");
	ini.WriteString("G2ADELIVER", "Type", "UnitDelivery");
	ini.WriteString("G2ABASED", "SW.AITargeting", "base");
	ini.WriteString("G2AQUIET", "SW.AutoFire", "yes");
	ini.WriteString("G2AQUIET", "SW.ManualFire", "no");
	ini.WriteString("G2AQUIET", "SW.ShowCameo", "no");
	ini.WriteString("G2ABOTH", "SW.ManualFire", "no");
	ini.WriteString("G2ABOTH", "SW.ShowCameo", "no");
	auto const read = [&]() {
		for (SuperWeaponTypeClass * type : {&nuke, &storm, &sphere, &shield, &reveal, &sonar, &blast, &deliver, &based,
				 &quiet, &both}) {
			Library::Read_Super_Weapon_Type(type, &ini);
		}
	};
	using namespace Library::Gamma2;

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	read();
	Check("gamma1: no targeting, no hiding", AI_Targeting(&nuke) == Targeting_None && !No_Manual_Fire(&quiet)
		&& !Hidden_Cameo(AbstractType::Special, quiet.ArrayIndex));

	Library::Select(Library::Id::Gamma2);
	read();
	Check("defaults by kind", AI_Targeting(&nuke) == Targeting_Nuke && AI_Targeting(&storm) == Targeting_LightningStorm
		&& AI_Targeting(&sphere) == Targeting_None && AI_Targeting(&shield) == Targeting_ForceShield
		&& AI_Targeting(&reveal) == Targeting_ParaDrop);
	Check("Gamma 1's new types", AI_Targeting(&sonar) == Targeting_Stealth && AI_Targeting(&blast) == Targeting_Offensive
		&& AI_Targeting(&deliver) == Targeting_ParaDrop);
	Check("SW.AITargeting=, case blind", AI_Targeting(&based) == Targeting_Base);
	Check("SW.ManualFire=no with SW.AutoFire", No_Manual_Fire(&quiet) && !No_Manual_Fire(&both) && !No_Manual_Fire(&nuke));
	Check("SW.ShowCameo=no with SW.AutoFire", Hidden_Cameo(AbstractType::Special, quiet.ArrayIndex)
		&& !Hidden_Cameo(AbstractType::Special, both.ArrayIndex)
		&& !Hidden_Cameo(AbstractType::BuildingType, quiet.ArrayIndex) && !Hidden_Cameo(AbstractType::Special, -1));
	Library::Clear();
}

void TestRequires(World & world)
{
	SuperWeaponTypeClass & shield = Super("G2RSHIELD", 10);
	SuperWeaponTypeClass & wet = Super("G2RWET", 0);
	SuperWeaponTypeClass & open = Super("G2ROPEN", 10);
	SuperWeaponTypeClass & plain = Super("G2RPLAIN", 0);
	CCINIClass ini;
	ini.WriteString("G2RWET", "SW.RequiresTarget", "water");
	ini.WriteString("G2RWET", "SW.RequiresHouse", "enemies");
	ini.WriteString("G2ROPEN", "SW.RequiresTarget", "land");
	ini.WriteString("G2ROPEN", "SW.RequiresHouse", "none");
	HouseClass & firer = *new HouseClass; // kept
	HouseClass & foe = *new HouseClass;
	firer.ArrayIndex = 6;
	foe.ArrayIndex = 7;
	FakeTechno own(AbstractType::Building);
	FakeTechno enemy(AbstractType::Building);
	own.Owner = &firer;
	enemy.Owner = &foe;
	CellClass & ownCell = world.At(10, 10);
	CellClass & enemyCell = world.At(11, 10);
	CellClass & wetCell = world.At(12, 10);
	ownCell.FirstObject = &own;
	enemyCell.FirstObject = &enemy;
	LandType const land = wetCell.Land;
	wetCell.Land = LandType::Water;
	using Library::Gamma2::Cannot_Fire_At;

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	for (SuperWeaponTypeClass * type : {&shield, &wet, &open, &plain}) {
		Library::Read_Super_Weapon_Type(type, &ini);
	}
	Check("gamma1: anywhere", !Cannot_Fire_At(&shield, &firer, CellStruct{13, 10}));
	Library::Select(Library::Id::Gamma2);
	for (SuperWeaponTypeClass * type : {&shield, &wet, &open, &plain}) {
		Library::Read_Super_Weapon_Type(type, &ini);
	}
	Check("force shield: the team's buildings", !Cannot_Fire_At(&shield, &firer, CellStruct{10, 10})
		&& Cannot_Fire_At(&shield, &firer, CellStruct{11, 10}) && Cannot_Fire_At(&shield, &firer, CellStruct{13, 10}));
	Check("water, an enemy's", Cannot_Fire_At(&wet, &firer, CellStruct{11, 10})
		&& Cannot_Fire_At(&wet, &firer, CellStruct{12, 10}));
	enemyCell.FirstObject = nullptr;
	wetCell.FirstObject = &enemy;
	Check("water with an enemy on it", !Cannot_Fire_At(&wet, &firer, CellStruct{12, 10}));
	Check("RequiresHouse=none: no house asked", !Cannot_Fire_At(&open, &firer, CellStruct{13, 10})
		&& Cannot_Fire_At(&open, &firer, CellStruct{12, 10}));
	Check("no keys: anywhere", !Cannot_Fire_At(&plain, &firer, CellStruct{12, 10})
		&& !Cannot_Fire_At(&plain, &firer, CellStruct{13, 10}));
	ownCell.FirstObject = nullptr;
	wetCell.FirstObject = nullptr;
	wetCell.Land = land;
	Library::Clear();
}

void TestTargets(World & world)
{
	SuperWeaponTypeClass & none = Super("G2TNONE", 0);
	SuperWeaponTypeClass & stealth = Super("G2TSTEALTH", 0);
	SuperWeaponTypeClass & base = Super("G2TBASE", 0);
	SuperWeaponTypeClass & self = Super("G2TSELF", 0);
	SuperWeaponTypeClass & offence = Super("G2TOFFENCE", 0);
	CCINIClass ini;
	ini.WriteString("G2TNONE", "SW.AITargeting", "NoTarget");
	ini.WriteString("G2TSTEALTH", "SW.AITargeting", "Stealth");
	ini.WriteString("G2TBASE", "SW.AITargeting", "Base");
	ini.WriteString("G2TSELF", "SW.AITargeting", "Self");
	ini.WriteString("G2TOFFENCE", "SW.AITargeting", "Offensive");
	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	for (SuperWeaponTypeClass * type : {&none, &stealth, &base, &self, &offence}) {
		Library::Read_Super_Weapon_Type(type, &ini);
	}
	HouseClass & house = *new HouseClass; // kept
	HouseClass & foe = *new HouseClass;
	house.ArrayIndex = 8;
	foe.ArrayIndex = 9;
	SuperClass super{};
	super.Owner = &house;
	CellStruct cell;
	using Library::Gamma2::AI_Target;

	super.Type = &none;
	Check("NoTarget: fired at once", AI_Target(&house, &super, cell) && cell.X == 0 && cell.Y == 0);
	super.Type = &offence;
	house.EnemyHouseIndex = -1;
	Check("Offensive: no enemy, no target", !AI_Target(&house, &super, cell));

	FakeTechno mine(AbstractType::Unit);
	FakeTechno seen(AbstractType::Unit);
	FakeTechno hidden(AbstractType::Unit);
	Place(mine, Centre(3, 4));
	Place(seen, Centre(5, 6));
	Place(hidden, Centre(7, 8));
	mine.Owner = &house;
	seen.Owner = &foe;
	hidden.Owner = &foe;
	mine.CloakState = 2;
	hidden.CloakState = 2;
	super.Type = &stealth;
	Check("Stealth: the enemy's cloaked one", AI_Target(&house, &super, cell) && cell.X == 7 && cell.Y == 8);
	hidden.CloakState = 0;
	Check("none cloaked: no target", !AI_Target(&house, &super, cell));

	super.Type = &base;
	house.BaseCenter = CellStruct{0, 0};
	house.BaseSpawnCell = CellStruct{0, 0};
	Check("Base: none set, no target", !AI_Target(&house, &super, cell));
	house.BaseCenter = CellStruct{14, 15};
	Check("Base: its centre", AI_Target(&house, &super, cell) && cell.X == 14 && cell.Y == 15);

	BuildingTypeClass & lab = *new BuildingTypeClass("G2TLAB"); // kept
	BuildingTypeClass & hut = *new BuildingTypeClass("G2THUT");
	lab.SuperWeapon2 = self.ArrayIndex;
	FakeBuilding theirs;
	FakeBuilding plainHut;
	FakeBuilding ours;
	theirs.Type = &lab;
	theirs.Owner = &foe;
	plainHut.Type = &hut;
	plainHut.Owner = &house;
	ours.Type = &lab;
	ours.Owner = &house;
	Place(theirs, Centre(2, 2));
	Place(plainHut, Centre(4, 2));
	Place(ours, Centre(9, 3));
	BuildingClass * items[3] = {&theirs, &plainHut, &ours};
	LentArray<BuildingClass *> lent(BuildingClass::Array, items, 3);
	super.Type = &self;
	CellStruct const expected = Cell_Of(ours);
	Check("Self: a building granting it, the origin (before Ares 0.8)", AI_Target(&house, &super, cell)
		&& cell.X == 0 && cell.Y == 0);
	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Library::Read_Super_Weapon_Type(&self, &ini);
	Check("gamma6: Self at its own building granting it", AI_Target(&house, &super, cell) && cell.X == expected.X
		&& cell.Y == expected.Y);
	ours.Owner = &foe;
	Check("Self: none of its own, no target", !AI_Target(&house, &super, cell));
	// Their destructors ask the owner for the weapons their types grant.
	theirs.Type = &hut;
	ours.Type = &hut;
	(void)world;
	super.Type = nullptr;
	super.Owner = nullptr;
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestKeys();
	TestRequires(world);
	TestTargets(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
