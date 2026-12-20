// Library Gamma 12A (Antares' Ares 3.0p1): the selection (a Gamma 12 series
// of its own family place), and the changelog's fixes the library answers:
// amphibious visitors, the undeploying building's AltCameo, conversion's
// temporal release and barrel, the survivors' ScenarioInit, infantry
// payloads, Warhead.PreventScatter= and SW.AutoFire= no longer needed. The
// hooks (BuildingClass::ReceiveRadio, Gamma 1's cameo and survivors, Gamma
// 7's payload, Gamma 11's Convert) are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma12.h"
#include "library/delta6.h"
#include "library/gamma12a.h"
#include "library/gamma2.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "super/superweapontypeclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

void TestSelection()
{
	Library::Clear();
	Check("found by name", Library::Find("Gamma12A") == Library::Id::Gamma12A);
	Library::Select(Library::Id::Gamma12A);
	CheckIs("series 12", Library::Gamma_Series(), 12);
	Check("Gamma 12's changes", Library::Gamma12::In_Series());
	Check("chosen", Library::Gamma12A::Chosen());
	Library::Select(Library::Id::Gamma12);
	Check("Gamma 12 takes its place", !Library::Gamma12A::Chosen() && Library::Gamma_Series() == 12);
	Check("one of the family", !Library::Active(Library::Id::Gamma12A));
	Library::Clear();
}

void TestFixes()
{
	Library::Clear();
	Library::Select(Library::Id::Gamma12);
	Check("gamma12: crushers stay out", !Library::Gamma12A::Amphibious_Enters(4));
	CheckIs("gamma12: not asked", Library::Gamma12A::Undeploy_Veteran(nullptr, nullptr), -1);
	Check("gamma12: no init held", !Library::Gamma12A::Hold_Init());
	Check("gamma12: AutoFire needed", Library::Gamma12A::Auto_Fire_Needed());

	Library::Clear();
	Library::Select(Library::Id::Gamma12A);
	Check("amphibious destroyer", Library::Gamma12A::Amphibious_Enters(3));
	Check("amphibious crusher", Library::Gamma12A::Amphibious_Enters(4));
	Check("amphibious: gamemd's own", !Library::Gamma12A::Amphibious_Enters(5));
	Check("a crusher: no", !Library::Gamma12A::Amphibious_Enters(1));

	// The undeploying building's AltCameo.
	HouseClass house;
	UnitTypeClass & mcv = *new UnitTypeClass("G12AMCV");            // kept
	BuildingTypeClass & yard = *new BuildingTypeClass("G12AYARD");  // kept
	BuildingTypeClass & plain = *new BuildingTypeClass("G12APLAIN"); // kept
	yard.UndeploysInto = &mcv;
	yard.Trainable = true;
	mcv.Trainable = true;
	CheckIs("no undeploy: not asked", Library::Gamma12A::Undeploy_Veteran(&house, &plain), -1);
	house.WarFactoryInfiltrated = false;
	CheckIs("not spied", Library::Gamma12A::Undeploy_Veteran(&house, &yard), 0);
	house.WarFactoryInfiltrated = true;
	CheckIs("war factory spied", Library::Gamma12A::Undeploy_Veteran(&house, &yard), 1);
	mcv.Naval = true;
	CheckIs("a naval vehicle: the naval yard's", Library::Gamma12A::Undeploy_Veteran(&house, &yard), 0);
	mcv.Naval = false;
	yard.Trainable = false;
	CheckIs("not Trainable", Library::Gamma12A::Undeploy_Veteran(&house, &yard), 0);
	house.WarFactoryInfiltrated = false;

	// Conversion: the barrel at the new type's FireAngle.
	FakeUnit unit;
	UnitTypeClass & tank = *new UnitTypeClass("G12ATANK"); // kept
	tank.FireAngle = 0x20;
	Library::Gamma12A::Converted(&unit, &tank);
	CheckIs("barrel at FireAngle", static_cast<int>(unit.BarrelFacing.Current().Raw), 0x2000);

	// The survivors' ScenarioInit.
	int const before = Unsorted::ScenarioInit;
	bool const held = Library::Gamma12A::Hold_Init();
	Check("held", held && Unsorted::ScenarioInit == before + 1);
	Library::Gamma12A::Release_Init(held);
	CheckIs("released", Unsorted::ScenarioInit, before);
	Check("infantry payloads", Library::Gamma12A::Payload_Infantry());

	// Warhead.PreventScatter=.
	WarheadTypeClass & own = *new WarheadTypeClass("G12AOWN");   // kept
	WarheadTypeClass & none = *new WarheadTypeClass("G12ANONE"); // kept
	CCINIClass ini;
	ini.WriteString("CombatDamage", "Warhead.PreventScatter", "yes");
	ini.WriteString("G12AOWN", "PreventScatter", "no");
	ini.WriteString("G12ANONE", "CellSpread.MaxAffect", "3"); // other keys, not this one
	Library::Read_General(&ini);
	Library::Read_Warhead_Type(&own, &ini);
	Library::Read_Warhead_Type(&none, &ini);
	Check("the global default", Library::Gamma6::Prevent_Scatter(&none));
	Check("its own no", !Library::Gamma6::Prevent_Scatter(&own));

	// SW.ManualFire= and SW.ShowCameo= without SW.AutoFire=.
	SuperWeaponTypeClass & manual = *new SuperWeaponTypeClass("G12AMANUAL"); // kept
	ini.WriteString("G12AMANUAL", "SW.ManualFire", "no");
	ini.WriteString("G12AMANUAL", "SW.ShowCameo", "no");
	Library::Read_Super_Weapon_Type(&manual, &ini);
	Check("AutoFire not needed", !Library::Gamma12A::Auto_Fire_Needed());
	Check("no manual fire without AutoFire", Library::Gamma2::No_Manual_Fire(&manual));

	Library::Clear();
	Library::Select(Library::Id::Gamma12);
	Library::Read_General(&ini);
	Library::Read_Warhead_Type(&none, &ini);
	Library::Read_Super_Weapon_Type(&manual, &ini);
	Check("gamma12: no global default", !Library::Gamma6::Prevent_Scatter(&none));
	Check("gamma12: manual fire kept without AutoFire", !Library::Gamma2::No_Manual_Fire(&manual));
	// LIBRARY Delta6 (Phobos 0.5): Phobos reads the default with Ares.
	Library::Select(Library::Id::Delta6);
	Library::Read_General(&ini);
	Library::Read_Warhead_Type(&own, &ini);
	Library::Read_Warhead_Type(&none, &ini);
	Check("gamma12 with delta6: the global default", Library::Gamma6::Prevent_Scatter(&none));
	Check("gamma12 with delta6: its own no", !Library::Gamma6::Prevent_Scatter(&own));
	Library::Clear();
	Library::Select(Library::Id::Gamma12);
	Library::Select(Library::Id::Delta6);
	Check("delta6 reset by clearing", !Library::Delta6::Prevent_Scatter_Default()
		&& !Library::Gamma6::Prevent_Scatter(&none));
	Library::Clear();
	Check("cleared", !Library::Gamma12A::Prevent_Scatter_Default());
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestSelection();
	TestFixes();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
