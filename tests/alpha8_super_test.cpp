// Library Alpha 8's superweapons (RockPatch 1.10): Type=EMPulse with
// NoAction=, Type=Upgrade and Type=HunterSeeker, as read, and the Upgrade
// clone's effects on the objects about its cell.

#include "w10a_world.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/alpha8.h"
#include "library/library.h"
#include "super/superweapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <memory>

using namespace W10a;

namespace {

World * worldPointer = nullptr;

class Plane : public FakeUnit
{
public:
	AbstractType WhatAmI() const override { return AbstractType::Aircraft; }
};

void Place(FakeUnit & unit, UnitTypeClass * type, HouseClass * house, int x, int y, int health)
{
	unit.Type = type;
	unit.Owner = house;
	unit.Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
	unit.IsOnMap = true;
	unit.InLimbo = false;
	unit.Health = health;
	unit.ArmorMultiplier = 1.0;
	unit.FirepowerMultiplier = 1.0;
	unit.SpeedMultiplier = 1.0;
	unit.Cloakable = true;
}

void TestRead()
{
	SuperWeaponTypeClass & emp = *new SuperWeaponTypeClass; // kept: types outlive the arrays
	std::strcpy(emp.ID, "A8EMP");
	SuperWeaponTypeClass & upgrade = *new SuperWeaponTypeClass;
	std::strcpy(upgrade.ID, "A8UPG");
	SuperWeaponTypeClass & hunter = *new SuperWeaponTypeClass;
	std::strcpy(hunter.ID, "A8HS");
	CCINIClass ini;
	ini.WriteString("A8EMP", "Type", "empulse");
	ini.WriteString("A8EMP", "NoAction", "NoMove");
	ini.WriteString("A8UPG", "Type", "Upgrade");
	ini.WriteString("A8HS", "Type", "HunterSeeker");

	Library::Clear();
	Library::Select(Library::Id::Alpha7);
	Library::Read_Super_Weapon_Type(&emp, &ini);
	Library::Read_Super_Weapon_Type(&upgrade, &ini);
	Library::Read_Super_Weapon_Type(&hunter, &ini);
	Check("alpha7: none of them", !Library::Alpha8::Is_EMPulse_Clone(&emp)
		&& !Library::Alpha8::Is_Upgrade_Clone(&upgrade) && !Library::Alpha8::Is_Hunter_Seeker_Clone(&hunter));

	Library::Clear();
	Library::Select(Library::Id::Alpha8);
	Library::Read_Super_Weapon_Type(&emp, &ini);
	Library::Read_Super_Weapon_Type(&upgrade, &ini);
	Library::Read_Super_Weapon_Type(&hunter, &ini);
	Check("alpha8: each its own (any case)", Library::Alpha8::Is_EMPulse_Clone(&emp)
		&& !Library::Alpha8::Is_Upgrade_Clone(&emp) && Library::Alpha8::Is_Upgrade_Clone(&upgrade)
		&& Library::Alpha8::Is_Hunter_Seeker_Clone(&hunter) && !Library::Alpha8::Is_EMPulse_Clone(&hunter));

	HouseTypeClass country;
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	HouseClass * const oldPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = house.get();
	CellStruct const cell{5, 5};
	Check("NoAction where no cannon reaches", Library::Alpha8::EMPulse_Action(&emp, cell, 99) == 2
		&& Library::Alpha8::EMPulse_Cannon(house.get(), &emp, cell) == nullptr);
	Check("another superweapon keeps its action", Library::Alpha8::EMPulse_Action(&upgrade, cell, 99) == 99);
	CCINIClass none;
	SuperWeaponTypeClass & plain = *new SuperWeaponTypeClass;
	std::strcpy(plain.ID, "A8EMP2");
	none.WriteString("A8EMP2", "Type", "EMPulse");
	Library::Read_Super_Weapon_Type(&plain, &none);
	Check("without NoAction= the action stays", Library::Alpha8::EMPulse_Action(&plain, cell, 99) == 99);
	Check("no HSBuildings: no hunter", Library::Alpha8::Release_Hunter_Seeker(house.get()) == nullptr);
	HouseClass::CurrentPlayer = oldPlayer;
	Library::Clear();
}

void TestUpgrade()
{
	World & world = *worldPointer;
	world.Reset();
	SuperWeaponTypeClass & upgrade = *new SuperWeaponTypeClass;
	std::strcpy(upgrade.ID, "A8UPG");
	SuperWeaponTypeClass & cloak = *new SuperWeaponTypeClass;
	std::strcpy(cloak.ID, "A8CLK");
	CCINIClass ini;
	ini.WriteString("A8UPG", "Type", "Upgrade");
	ini.WriteString("A8UPG", "UpgradeType", "armor, Speed,HEAL ,FIREPOWER,VETERAN,CLOAK,bogus");
	ini.WriteString("A8UPG", "UpgradeRadius", "2");
	ini.WriteString("A8UPG", "UpgradeValue", "2.0");
	ini.WriteString("A8UPG", "UpgradeDuration", "90");
	ini.WriteString("A8CLK", "Type", "Upgrade");
	ini.WriteString("A8CLK", "UpgradeType", "CLOAK");
	ini.WriteString("A8CLK", "UpgradeRadius", "1");

	UnitTypeClass tank;
	tank.Strength = 200;
	tank.Trainable = true;
	HouseTypeClass country;
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	FakeUnit near;
	FakeUnit mid;
	FakeUnit far;
	Plane plane;
	Place(near, &tank, house.get(), 5, 5, 100);
	Place(mid, &tank, house.get(), 6, 6, 150);
	Place(far, &tank, house.get(), 8, 5, 100);
	Place(plane, &tank, house.get(), 4, 5, 200);
	TechnoClass * listed[4] = {&near, &mid, &far, &plane};
	LentArray<TechnoClass *> lent(TechnoClass::Array, listed, 4);

	Library::Clear();
	Library::Select(Library::Id::Alpha7);
	Library::Read_Super_Weapon_Type(&upgrade, &ini);
	Check("alpha7: no upgrade", Library::Alpha8::Upgrade(&upgrade, CellStruct{5, 5}) == 0 && near.ArmorMultiplier == 1.0);

	Library::Clear();
	Library::Select(Library::Id::Alpha8);
	Library::Read_Super_Weapon_Type(&upgrade, &ini);
	Library::Read_Super_Weapon_Type(&cloak, &ini);
	Check("three within two cells", Library::Alpha8::Upgrade(&upgrade, CellStruct{5, 5}) == 3);
	Check("ARMOR, FIREPOWER, SPEED", near.ArmorMultiplier == 2.0 && near.FirepowerMultiplier == 2.0
		&& near.SpeedMultiplier == 2.0 && mid.ArmorMultiplier == 2.0);
	Check("HEAL: twice the lack, at most full", near.Health == 200 && mid.Health == 200 && plane.Health == 200);
	Check("VETERAN: two ranks", near.Veterancy.IsElite() && mid.Veterancy.IsElite());
	Check("CLOAK at 2.0 takes it away", !near.Cloakable && !mid.Cloakable);
	Check("an aircraft's speed stays", plane.SpeedMultiplier == 1.0 && plane.ArmorMultiplier == 2.0);
	Check("three cells away: nothing", far.ArmorMultiplier == 1.0 && far.Health == 100 && far.Cloakable
		&& far.Veterancy.IsRookie());
	Library::Alpha8::Upgrade(&upgrade, CellStruct{5, 5});
	Check("again at each use", near.ArmorMultiplier == 4.0 && near.SpeedMultiplier == 4.0);
	Check("CLOAK at 1.0 gives it", Library::Alpha8::Upgrade(&cloak, CellStruct{5, 5}) == 2 && near.Cloakable
		&& plane.Cloakable && !mid.Cloakable);
	Check("a hunter's update: not one", !Library::Alpha8::Hunter_Seeker_Update(&near));
	Library::Clear();
	Check("alpha8 gone: nothing", Library::Alpha8::Upgrade(&upgrade, CellStruct{5, 5}) == 0);
	for (FakeUnit * unit : {&near, &mid, &far, static_cast<FakeUnit *>(&plane)}) {
		unit->Owner = nullptr;
		unit->Type = nullptr;
	}
}

} // namespace

int main()
{
	static World world;
	worldPointer = &world;
	TestRead();
	TestUpgrade();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
