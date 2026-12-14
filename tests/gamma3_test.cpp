// Library Gamma 3 (Ares 0.3): the series and its Type 2 fixes
// (src/library/gamma3.cpp): the chrono-transport deploy, the last
// passenger of TurretCount transports, the engineer crew draw, the
// survivor print and the snow theater's radiation colour; and its tags
// Gattling.Cycle, Type=UnitDelivery's SW.Deferment and Cursor.MiniFrame=-1.
//
// Expected values from the pages (bugfixes/type2 chronotransportdeploy,
// ejectlastpassenger, engineertechniciancrew, radiationcolorsandsnow;
// new/gattlingcycle, new/superweapons) and the modelled rules in
// docs/LIBRARIES.md.
#include "w12n_common.h"
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/gamma3.h"
#include "library/library.h"
#include "super/superweapontypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <vector>

using namespace W12n;

namespace {

// A building whose crew draws are scripted: the list in turn, then the
// last again.
struct Crewed : BuildingClass
{
	InfantryTypeClass * GetCrew() const override
	{
		InfantryTypeClass * const type = Draws < Sequence.size() ? Sequence[Draws] : Sequence.back();
		++Draws;
		return type;
	}
	std::vector<InfantryTypeClass *> Sequence;
	mutable std::size_t Draws = 0;
};

void TestSeries()
{
	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Check("gamma2: not series 3", !Library::Gamma3::In_Series() && Library::Gamma_Series() == 2);
	Library::Clear();
	Library::Select(Library::Id::Gamma3);
	Check("gamma3: series 3, carrying 2 and 1", Library::Gamma3::In_Series() && Library::Gamma_Series() == 3
		&& Library::Gamma2::In_Series() && Library::Gamma1::In_Series());
	Check("gamma3: by name", Library::Find("gamma3") == Library::Id::Gamma3
		&& std::strcmp(Library::Name(Library::Id::Gamma3), "Gamma3") == 0);
	Check("gamma3: no other family's series", Library::Alpha_Series() == 0 && Library::Beta_Series() == 0);
	Library::Clear();
}

void TestUnits()
{
	UnitTypeClass & ifv = *new UnitTypeClass("G3IFV"); // kept
	ifv.TurretCount = 4;
	ifv.Gunner = true;
	UnitTypeClass & gattling = *new UnitTypeClass("G3GATT"); // kept
	gattling.TurretCount = 3;
	UnitTypeClass & plain = *new UnitTypeClass("G3PLAIN"); // kept
	FakeUnit unit;
	unit.Type = &gattling;

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	unit.WarpingOut = true;
	Check("gamma2: phasing in, deploy as gamemd", !Library::Gamma3::Deploy_Refused(&unit));
	Check("gamma2: TurretCount keeps the last", Library::Gamma3::Keeps_Last_Passenger(&unit, true));

	Library::Select(Library::Id::Gamma3);
	Check("gamma3: phasing in, no deploy", Library::Gamma3::Deploy_Refused(&unit));
	unit.WarpingOut = false;
	Check("gamma3: not phasing in, deploy", !Library::Gamma3::Deploy_Refused(&unit) && !Library::Gamma3::Deploy_Refused(nullptr));
	Check("gamma3: a gattling puts every passenger out", !Library::Gamma3::Keeps_Last_Passenger(&unit, true));
	unit.Type = &ifv;
	Check("gamma3: a Gunner keeps the last", Library::Gamma3::Keeps_Last_Passenger(&unit, true));
	unit.Type = &plain;
	Check("gamma3: no turrets, nothing kept", !Library::Gamma3::Keeps_Last_Passenger(&unit, false));
	Library::Clear();
}

void TestCrew()
{
	InfantryTypeClass & engineer = *new InfantryTypeClass("G3ENGI"); // kept
	engineer.Engineer = true;
	InfantryTypeClass & crew = *new InfantryTypeClass("G3CREW"); // kept
	Crewed & building = *new Crewed; // kept: the destructor reads the type
	building.Type = new BuildingTypeClass("G3CREWED"); // kept: the pointer notices read it
	InfantryTypeClass * type = &engineer;

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Check("gamma2: gamemd's draw", !Library::Gamma3::Draw_Crew(&building, &type) && type == &engineer
		&& building.Draws == 0);

	Library::Select(Library::Id::Gamma3);
	building.Sequence = {&engineer, &engineer, &crew};
	Check("gamma3: drawn until a crew member comes", Library::Gamma3::Draw_Crew(&building, &type) && type == &crew
		&& building.Draws == 3);
	building.Sequence = {&engineer, nullptr};
	building.Draws = 0;
	Check("gamma3: a missing type ends the draw", Library::Gamma3::Draw_Crew(&building, &type) && type == nullptr
		&& building.Draws == 2);
	building.Sequence = {&engineer};
	building.Draws = 0;
	type = &crew;
	Check("gamma3: engineers only: 32 draws, nobody", Library::Gamma3::Draw_Crew(&building, &type) && type == nullptr
		&& building.Draws == static_cast<std::size_t>(Library::Gamma3::Crew_Draws));

	FakeInfantry soldier;
	Check("gamma3: the print skipped for a survivor not made", Library::Gamma3::Survivor_Print_Skipped(nullptr)
		&& !Library::Gamma3::Survivor_Print_Skipped(&soldier));
	Check("gamma3: snow keeps RadColor", Library::Gamma3::Snow_Keeps_Rad_Color());
	Library::Select(Library::Id::Gamma2);
	Check("gamma2: the print and snow as gamemd", !Library::Gamma3::Survivor_Print_Skipped(nullptr)
		&& !Library::Gamma3::Snow_Keeps_Rad_Color());
	Library::Clear();
}

int Super_Index(SuperWeaponTypeClass const * type)
{
	for (int i = 0; i < SuperWeaponTypeClass::ArrayCount; ++i) {
		if (SuperWeaponTypeClass::ArrayItems[i] == type) {
			return i;
		}
	}
	return -1;
}

void TestGattling()
{
	UnitTypeClass & type = *new UnitTypeClass("G3GUN"); // kept
	type.IsGattling = true;
	type.WeaponStages = 2;
	type.WeaponStage[0] = 10;
	type.WeaponStage[1] = 20;
	type.RateUp = 10;
	type.Weapon[0].WeaponType = new WeaponTypeClass("G3FIRST"); // kept; no sounds
	type.Weapon[2].WeaponType = new WeaponTypeClass("G3LAST");
	UnitTypeClass & plain = *new UnitTypeClass("G3GUNHOLD"); // kept
	plain.IsGattling = true;
	plain.WeaponStages = 2;
	plain.WeaponStage[0] = 10;
	plain.WeaponStage[1] = 20;
	plain.RateUp = 10;
	plain.Weapon[0].WeaponType = type.Weapon[0].WeaponType;
	plain.Weapon[2].WeaponType = type.Weapon[2].WeaponType;
	CCINIClass ini;
	ini.WriteString("G3GUN", "Gattling.Cycle", "yes");
	FakeTechno & gun = *new FakeTechno; // kept
	gun.TypePtr = &type;
	auto const fire = [&](UnitTypeClass & which, int stage, int value) {
		gun.TypePtr = &which;
		gun.CurrentGattlingStage = stage;
		gun.GattlingValue = value;
		gun.GattlingRateUp(1);
	};

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Library::Read_Techno_Type(&type, &ini);
	fire(type, 1, 20);
	Check("gamma2: the last stage held", gun.CurrentGattlingStage == 1 && gun.GattlingValue == 20
		&& !Library::Gamma3::Gattling_Cycles(&type));

	Library::Clear();
	Library::Select(Library::Id::Gamma3);
	Library::Read_Techno_Type(&type, &ini);
	Library::Read_Techno_Type(&plain, &ini);
	Check("gamma3: Gattling.Cycle read", Library::Gamma3::Gattling_Cycles(&type) && !Library::Gamma3::Gattling_Cycles(&plain));
	fire(type, 1, 15);
	Check("gamma3: below the last threshold, the value grows", gun.CurrentGattlingStage == 1 && gun.GattlingValue == 25);
	fire(type, 1, 20);
	Check("gamma3: the last stage completed, the first again", gun.CurrentGattlingStage == 0 && gun.GattlingValue == 0);
	fire(type, 0, 10);
	Check("gamma3: the stages climb again", gun.CurrentGattlingStage == 1 && gun.GattlingValue == 20);
	fire(plain, 1, 20);
	Check("gamma3: without the key the last stage held", gun.CurrentGattlingStage == 1 && gun.GattlingValue == 20);
	type.IsGattling = false;
	Check("gamma3: IsGattling=no, no cycle", !Library::Gamma3::Gattling_Cycles(&type));
	type.IsGattling = true;
	Library::Clear();
	Check("gamma3: forgotten by Clear", !Library::Gamma3::Gattling_Cycles(&type));
}

void TestSupers()
{
	SuperWeaponTypeClass & drop = *new SuperWeaponTypeClass("G3DROP"); // kept
	SuperWeaponTypeClass & late = *new SuperWeaponTypeClass("G3LATE");
	SuperWeaponTypeClass & nomini = *new SuperWeaponTypeClass("G3NOMINI");
	CCINIClass ini;
	ini.WriteString("G3LATE", "SW.Deferment", "45");
	ini.WriteString("G3NOMINI", "Cursor.MiniFrame", "-1");
	auto const read = [&]() {
		for (SuperWeaponTypeClass * type : {&drop, &late, &nomini}) {
			Library::Read_Super_Weapon_Type(type, &ini);
		}
	};

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	read();
	Check("gamma2: the delivery after 20 frames", Library::Gamma3::Delivery_Frames(&late, 20) == 20);
	Check("gamma2: the radar aims every weapon", !Library::Gamma3::Radar_Aim_Refused(Super_Index(&nomini)));

	Library::Clear();
	Library::Select(Library::Id::Gamma3);
	read();
	Check("gamma3: SW.Deferment= frames", Library::Gamma3::Delivery_Frames(&late, 20) == 45);
	Check("gamma3: 20 when not given", Library::Gamma3::Delivery_Frames(&drop, 20) == 20);
	Check("gamma3: MiniFrame=-1 not aimed on the radar", Super_Index(&nomini) >= 0
		&& Library::Gamma3::Radar_Aim_Refused(Super_Index(&nomini)));
	Check("gamma3: other weapons aimed there", !Library::Gamma3::Radar_Aim_Refused(Super_Index(&drop))
		&& !Library::Gamma3::Radar_Aim_Refused(-1) && !Library::Gamma3::Radar_Aim_Refused(SuperWeaponTypeClass::ArrayCount));
	Library::Clear();
}

} // namespace

int main()
{
	TestSeries();
	TestUnits();
	TestCrew();
	TestGattling();
	TestSupers();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
