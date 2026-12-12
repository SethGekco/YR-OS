// VERIFIES 0x6E70C0 (TargetClass::As_Foot), VERIFIES 0x6E7260 (As_House),
// VERIFIES 0x6E7670 (As_Bullet), VERIFIES 0x6E7740 (As_Anim),
// VERIFIES 0x6E78E0 (As_Infantry), VERIFIES 0x6E79B0 (As_Unit),
// VERIFIES 0x6E7A80 (As_Building), VERIFIES 0x6E7B50 (As_Aircraft) and
// VERIFIES 0x40DD70 (AbstractClass::AsTechno) over the object hierarchy; the
// kinds the concrete classes answer are the values read from their vtables
// (0x746E20, 0x523340, 0x41C180, 0x459EC0, 0x46B550, 0x426580, 0x71D300,
// 0x50E360), and the vtable-only slot bodies (GetType, GetUIName,
// GetArrayIndex, GetOwningHouse, GetTechnoType) are checked against their
// disassembly.
#include "fakes.h"
#include "target/targetclass.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "map/mapclass.h"
#include "target/targetindex.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include "w12a_typerules.h"

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

TargetClass Target(int id)
{
	TargetClass t(nullptr);
	t.m_ID = id;
	t.m_RTTI = 52; // AbstractType::Abstract
	return t;
}

} // namespace

int main()
{
	RulesToTheEnd(); // unit types die announcing themselves to the rules (0x748190)
	static CellClass * cellTable[0x40000] = {};
	MapClass::Instance.Cells.Items = cellTable;
	MapClass::Instance.Cells.Capacity = 0x40000;

	FakeUnit unit;
	FakeInfantry infantry;
	FakeAircraft aircraft;
	FakeBuilding building;
	// Typed: its type (bulletType below) goes first and is forgotten; the
	// bullet announcing itself then reads a type.
	TypedFakeBullet bullet;
	FakeAnim anim;
	FakeTerrain terrain;
	HouseClass house;
	FakeTechno techno(AbstractType::Unit); // a bare TechnoClass: no FootClass

	// The kinds, as the vtables answer them.
	Check("Unit is 1", unit.WhatAmI() == AbstractType::Unit && static_cast<int>(unit.WhatAmI()) == 1);
	Check("Infantry is 15", static_cast<int>(infantry.WhatAmI()) == 15);
	Check("Aircraft is 2", static_cast<int>(aircraft.WhatAmI()) == 2);
	Check("Building is 6", static_cast<int>(building.WhatAmI()) == 6);
	Check("Bullet is 8", static_cast<int>(bullet.WhatAmI()) == 8);
	Check("Anim is 4", static_cast<int>(anim.WhatAmI()) == 4);
	Check("Terrain is 36", static_cast<int>(terrain.WhatAmI()) == 36);
	Check("House is 13", static_cast<int>(house.WhatAmI()) == 13);
	Check("the names match", AbstractClass::GetRTTIName(unit.WhatAmI())[0] == 'U'
		&& AbstractClass::GetRTTIName(house.WhatAmI())[0] == 'H');

	// The base chain: every object is an AbstractClass, the technos are
	// ObjectClass, MissionClass, RadioClass and TechnoClass too.
	AbstractClass * asAbstract = &unit;
	ObjectClass * asObject = &building;
	MissionClass * asMission = &infantry;
	RadioClass * asRadio = &aircraft;
	TechnoClass * asTechno = &building;
	FootClass * asFoot = &unit;
	Check("chain", asAbstract == &unit && asObject == &building && asMission == &infantry && asRadio == &aircraft
		&& asTechno == &building && asFoot == &unit);
	AbstractClass * asHouseBase = &house;
	Check("a house is an AbstractClass", asHouseBase->WhatAmI() == AbstractType::House);

	// The registry and the casts.
	TargetIndex.Add_Index(1, &unit);
	TargetIndex.Add_Index(2, &infantry);
	TargetIndex.Add_Index(3, &aircraft);
	TargetIndex.Add_Index(4, &building);
	TargetIndex.Add_Index(5, &bullet);
	TargetIndex.Add_Index(6, &anim);
	TargetIndex.Add_Index(7, &terrain);
	TargetIndex.Add_Index(8, &house);
	TargetIndex.Add_Index(9, &techno);

	Check("As_Unit", Target(1).As_Unit() == &unit && Target(2).As_Unit() == nullptr && Target(4).As_Unit() == nullptr);
	Check("As_Infantry", Target(2).As_Infantry() == &infantry && Target(1).As_Infantry() == nullptr);
	Check("As_Aircraft", Target(3).As_Aircraft() == &aircraft && Target(2).As_Aircraft() == nullptr);
	Check("As_Building", Target(4).As_Building() == &building && Target(1).As_Building() == nullptr
		&& Target(8).As_Building() == nullptr);
	Check("As_Bullet", Target(5).As_Bullet() == &bullet && Target(6).As_Bullet() == nullptr);
	Check("As_Anim", Target(6).As_Anim() == &anim && Target(5).As_Anim() == nullptr);
	Check("As_House", Target(8).As_House() == &house && Target(1).As_House() == nullptr);
	Check("As_Foot takes the three moving kinds", Target(1).As_Foot() == &unit && Target(2).As_Foot() == &infantry
		&& Target(3).As_Foot() == &aircraft);
	Check("As_Foot refuses the rest", Target(4).As_Foot() == nullptr && Target(5).As_Foot() == nullptr
		&& Target(8).As_Foot() == nullptr && Target(9).As_Foot() == nullptr);
	Check("As_Techno takes the four techno kinds", Target(1).As_Techno() == &unit && Target(2).As_Techno() == &infantry
		&& Target(3).As_Techno() == &aircraft && Target(4).As_Techno() == &building && Target(9).As_Techno() == &techno);
	Check("As_Techno refuses the rest", Target(5).As_Techno() == nullptr && Target(7).As_Techno() == nullptr
		&& Target(8).As_Techno() == nullptr);
	Check("As_Object takes everything but the house", Target(1).As_Object() == &unit && Target(6).As_Object() == &anim
		&& Target(7).As_Object() == &terrain && Target(8).As_Object() == nullptr);
	Check("As_Terrain", Target(7).As_Terrain() == &terrain && Target(1).As_Terrain() == nullptr);
	Check("unknown id", Target(99).As_Unit() == nullptr && Target(99).As_House() == nullptr && Target(99).As_Foot() == nullptr);
	TargetClass cellKind(nullptr);
	cellKind.m_ID = 1;
	cellKind.m_RTTI = 11;
	Check("a cell kind is never an object", cellKind.As_Unit() == nullptr && cellKind.As_Foot() == nullptr
		&& cellKind.As_House() == nullptr && cellKind.As_Anim() == nullptr);

	// AsTechno is typed now.
	TechnoClass * viaKind = AbstractClass::AsTechno(&unit);
	Check("AsTechno", viaKind == &unit && AbstractClass::AsTechno(&house) == nullptr && AbstractClass::AsTechno(&terrain) == nullptr);

	// Vtable-only slot bodies.
	UnitTypeClass unitType;
	InfantryTypeClass infantryType;
	AircraftTypeClass aircraftType;
	BuildingTypeClass buildingType;
	BulletTypeClass bulletType;
	unit.Type = &unitType;
	infantry.Type = &infantryType;
	aircraft.Type = &aircraftType;
	building.Type = &buildingType;
	bullet.Type = &bulletType;
	Check("GetType answers the Type field", unit.GetType() == &unitType && infantry.GetType() == &infantryType
		&& aircraft.GetType() == &aircraftType && building.GetType() == &buildingType && bullet.GetType() == &bulletType);
	Check("GetTechnoType is GetType", unit.GetTechnoType() == &unitType && building.GetTechnoType() == &buildingType);
	Check("ObjectClass::GetType is null", techno.ObjectClass::GetType() == nullptr);
	static WideChar const harrier[] = u"Harrier";
	static WideChar const barracks[] = u"Barracks";
	aircraftType.UIName = harrier;
	buildingType.UIName = barracks;
	// Qualified: the fakes answer the pure Unit/Infantry slot with their own
	// name, which hides the classes' bodies in the vtable.
	Check("GetUIName of an aircraft and a building is the type's", aircraft.AircraftClass::GetUIName() == harrier
		&& building.BuildingClass::GetUIName() == barracks);
	WideChar const * noName = techno.ObjectClass::GetUIName();
	Check("ObjectClass::GetUIName is \"No name\"", noName[0] == u'N' && noName[2] == u' ' && noName[7] == 0);
	house.ArrayIndex = 5;
	Check("GetArrayIndex: a house's index, 0 for the rest", house.GetArrayIndex() == 5 && unit.GetArrayIndex() == 0);
	unit.Owner = &house;
	Check("GetOwningHouse: a techno's owner, null for the rest", unit.GetOwningHouse() == &house
		&& bullet.GetOwningHouse() == nullptr && house.GetOwningHouse() == nullptr);
	anim.Location = CoordStruct{0, 0, 10};
	Check("Anim GetZ alone", anim.GetZ() == 10);
	unit.Location = CoordStruct{0, 0, 100};
	anim.OwnerObject = &unit;
	Check("Anim GetZ with an owner", anim.GetZ() == 110);

	TargetIndex.Clear();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
