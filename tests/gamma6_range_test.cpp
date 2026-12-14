// Library Gamma 6 (Ares 0.8): a super weapon fires only where one of the
// firer's buildings granting it satisfies [SuperWeapon] SW.RangeMaximum=
// and SW.RangeMinimum= (cells; below 0: no check), and, when it needs
// designators (SW.Designators=, SW.AnyDesignator=), where one of the
// firer's designators has the cell within [TechnoType] DesignatorRange=
// (default Sight=). The hook (Gamma 1's Super_Action, the player's
// cursor) is checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "super/superweapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

CellStruct Under(TechnoClass const & techno)
{
	CoordStruct where;
	techno.GetCoords(&where);
	return CellStruct{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
}

CellStruct Off(CellStruct const & cell, int dx, int dy)
{
	return CellStruct{static_cast<short>(cell.X + dx), static_cast<short>(cell.Y + dy)};
}

void TestRange()
{
	SuperWeaponTypeClass & ranged = *new SuperWeaponTypeClass("G6RANGED"); // kept
	SuperWeaponTypeClass & spotted = *new SuperWeaponTypeClass("G6SPOTTED"); // kept
	SuperWeaponTypeClass & anyone = *new SuperWeaponTypeClass("G6ANYONE"); // kept
	SuperWeaponTypeClass & free = *new SuperWeaponTypeClass("G6FREE"); // kept
	BuildingTypeClass & silo = *new BuildingTypeClass("G6SILO"); // kept
	BuildingTypeClass & hut = *new BuildingTypeClass("G6RHUT"); // kept
	BuildingTypeClass & addOn = *new BuildingTypeClass("G6ADDON"); // kept
	silo.SuperWeapon = ranged.ArrayIndex;
	addOn.SuperWeapon2 = ranged.ArrayIndex;
	UnitTypeClass & spy = *new UnitTypeClass("G6SPYCAR"); // kept
	UnitTypeClass & tank = *new UnitTypeClass("G6PLAINTANK"); // kept
	spy.Sight = 4;
	tank.Sight = 3;
	HouseClass & mine = *new HouseClass; // kept
	HouseClass & foe = *new HouseClass; // kept
	mine.ArrayIndex = 0;
	foe.ArrayIndex = 1;

	FakeBuilding ours;
	FakeBuilding theirs;
	ours.Type = &silo;
	ours.Owner = &mine;
	theirs.Type = &silo;
	theirs.Owner = &foe;
	ours.IsAlive = theirs.IsAlive = true;
	ours.InLimbo = theirs.InLimbo = false;
	Place(ours, Centre(10, 10));
	Place(theirs, Centre(40, 40));
	FakeUnit scout;
	FakeUnit other;
	FakeUnit enemy;
	scout.Type = &spy;
	scout.Owner = &mine;
	other.Type = &tank;
	other.Owner = &mine;
	enemy.Type = &spy;
	enemy.Owner = &foe;
	for (FakeUnit * unit : {&scout, &other, &enemy}) {
		unit->IsAlive = true;
		unit->InLimbo = false;
	}
	Place(scout, Centre(60, 20));
	Place(other, Centre(80, 20));
	Place(enemy, Centre(100, 20));
	BuildingClass * buildings[2] = {&ours, &theirs};
	LentArray<BuildingClass *> lentBuildings(BuildingClass::Array, buildings, 2);
	TechnoClass * technos[5] = {&ours, &theirs, &scout, &other, &enemy};
	LentArray<TechnoClass *> lentTechnos(TechnoClass::Array, technos, 5);

	CCINIClass ini;
	ini.WriteString("G6RANGED", "SW.RangeMaximum", "5");
	ini.WriteString("G6RANGED", "SW.RangeMinimum", "2");
	ini.WriteString("G6SPOTTED", "SW.Designators", "G6SPYCAR");
	ini.WriteString("G6ANYONE", "SW.AnyDesignator", "yes");
	auto const read = [&]() {
		for (SuperWeaponTypeClass * type : {&ranged, &spotted, &anyone, &free}) {
			Library::Read_Super_Weapon_Type(type, &ini);
		}
		Library::Read_Techno_Type(&spy, &ini);
		Library::Read_Techno_Type(&tank, &ini);
	};
	CellStruct const site = Under(ours);
	CellStruct const scoutAt = Under(scout);
	CellStruct const otherAt = Under(other);

	Library::Clear();
	read();
	Check("gamemd: no range checks", !Library::Gamma6::Out_Of_Range(&ranged, &mine, Off(site, 30, 0))
		&& !Library::Gamma6::Out_Of_Range(&spotted, &mine, Off(site, 30, 0)));
	Library::Select(Library::Id::Gamma6);
	read();
	Check("gamma6: within SW.RangeMaximum=", !Library::Gamma6::Out_Of_Range(&ranged, &mine, Off(site, 3, 4)));
	Check("gamma6: beyond it", Library::Gamma6::Out_Of_Range(&ranged, &mine, Off(site, 4, 4)));
	Check("gamma6: nearer than SW.RangeMinimum=", Library::Gamma6::Out_Of_Range(&ranged, &mine, Off(site, 1, 1)));
	Check("gamma6: an enemy's launch site does not count",
		Library::Gamma6::Out_Of_Range(&ranged, &foe, Off(site, 3, 0)) && !Library::Gamma6::Out_Of_Range(&ranged, &foe,
			Off(Under(theirs), 3, 0)));
	ours.Type = &hut;
	ours.Upgrades[0] = &addOn;
	Check("gamma6: an upgrade granting it", !Library::Gamma6::Out_Of_Range(&ranged, &mine, Off(site, 3, 0)));
	ours.Upgrades[0] = nullptr;
	Check("gamma6: no granting building, nowhere", Library::Gamma6::Out_Of_Range(&ranged, &mine, Off(site, 3, 0)));
	ours.Type = &silo;
	Check("gamma6: no keys, anywhere", !Library::Gamma6::Out_Of_Range(&free, &mine, Off(site, 90, 0)));

	Check("gamma6: a designator's Sight", !Library::Gamma6::Out_Of_Range(&spotted, &mine, Off(scoutAt, 4, 0))
		&& Library::Gamma6::Out_Of_Range(&spotted, &mine, Off(scoutAt, 5, 0)));
	Check("gamma6: not listed, no designator", Library::Gamma6::Out_Of_Range(&spotted, &mine, Off(otherAt, 1, 0)));
	Check("gamma6: SW.AnyDesignator=", !Library::Gamma6::Out_Of_Range(&anyone, &mine, Off(otherAt, 3, 0))
		&& Library::Gamma6::Out_Of_Range(&anyone, &mine, Off(otherAt, 4, 0)));
	Check("gamma6: an enemy's designator does not count",
		Library::Gamma6::Out_Of_Range(&spotted, &mine, Under(enemy)));
	scout.InLimbo = true;
	Check("gamma6: a designator in limbo, none", Library::Gamma6::Out_Of_Range(&spotted, &mine, scoutAt));
	scout.InLimbo = false;
	ini.WriteString("G6SPYCAR", "DesignatorRange", "12");
	Library::Read_Techno_Type(&spy, &ini);
	Check("gamma6: DesignatorRange=", !Library::Gamma6::Out_Of_Range(&spotted, &mine, Off(scoutAt, 12, 0))
		&& Library::Gamma6::Out_Of_Range(&spotted, &mine, Off(scoutAt, 13, 0)));
	// Their destructors ask the owner for the weapons their types grant.
	ours.Type = &hut;
	theirs.Type = &hut;
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestRange();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
