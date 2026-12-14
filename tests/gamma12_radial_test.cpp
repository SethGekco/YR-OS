// Library Gamma 12 (Ares 3.0), the sixth batch: RadialIndicatorRadius=
// (Radial_Radius through BuildingClass::GetRadialIndicatorRange) and
// units' radial indicators (Unit_Radial_Radius). The ring's drawing
// (TacticalClass::DrawRadialIndicators, Draw_Unit_Radial) is checked by
// the code review.

#include "w12n_common.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma12.h"
#include "library/library.h"
#include "session/sessionclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <initializer_list>

using namespace W12n;

namespace {

World * world = nullptr;

void TestRadial()
{
	world->Reset();
	BuildingTypeClass & gap = *new BuildingTypeClass("G12IGAP");     // kept
	BuildingTypeClass & plain = *new BuildingTypeClass("G12IPLAIN"); // kept
	UnitTypeClass & tank = *new UnitTypeClass("G12ITANK");           // kept
	UnitTypeClass & scout = *new UnitTypeClass("G12ISCOUT");         // kept
	UnitTypeClass & mute = *new UnitTypeClass("G12IMUTE");           // kept
	WeaponTypeClass & gun = *new WeaponTypeClass("G12IGUN");         // kept
	gun.Range = 6 * 256 + 100;
	gap.GapGenerator = true;
	gap.GapRadiusInCells = 10;
	gap.HasRadialIndicator = true;
	for (UnitTypeClass * type : {&tank, &scout, &mute}) {
		type->Weapon[0].WeaponType = &gun;
	}
	tank.HasRadialIndicator = true;
	scout.HasRadialIndicator = true;
	CCINIClass ini;
	ini.WriteString("G12IGAP", "RadialIndicatorRadius", "4");
	ini.WriteString("G12ISCOUT", "RadialIndicatorRadius", "9");

	HouseClass & house = *new HouseClass;  // kept
	HouseClass & other = *new HouseClass;  // kept
	SessionClass::Instance.GameMode = 1;
	HouseClass::CurrentPlayer = &house;
	FakeBuilding & building = *new FakeBuilding; // kept
	building.Type = &gap;
	building.Owner = &house;
	Vehicle & unit = *new Vehicle; // kept
	unit.Owner = &house;

	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&gap, &plain, &tank, &scout, &mute}) {
		Library::Read_Techno_Type(type, &ini);
	}
	Check("gamma11: the gap's radius", building.GetRadialIndicatorRange() == 10);
	unit.Type = &tank;
	Check("gamma11: no unit ring", Library::Gamma12::Unit_Radial_Radius(&unit) == 0);

	Library::Select(Library::Id::Gamma12);
	for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&gap, &plain, &tank, &scout, &mute}) {
		Library::Read_Techno_Type(type, &ini);
	}
	Check("RadialIndicatorRadius over the gap's", building.GetRadialIndicatorRange() == 4);
	Check("no key: the game's", Library::Gamma12::Radial_Radius(&plain) == -1);
	Check("a unit: its primary weapon's whole cells", Library::Gamma12::Unit_Radial_Radius(&unit) == 6);
	unit.Type = &scout;
	Check("a unit's key", Library::Gamma12::Unit_Radial_Radius(&unit) == 9);
	unit.Type = &mute;
	Check("HasRadialIndicator=no: none", Library::Gamma12::Unit_Radial_Radius(&unit) == 0);
	unit.Type = &tank;
	unit.Owner = &other;
	Check("another's unit: none", Library::Gamma12::Unit_Radial_Radius(&unit) == 0);
	unit.Owner = &house;
	Check("a building: not a unit's ring", Library::Gamma12::Unit_Radial_Radius(&building) == 0);
	CCINIClass later;
	later.WriteString("G12IGAP", "RadialIndicatorRadius", "-1");
	Library::Read_Techno_Type(&gap, &later);
	Check("below 0: the game's again", building.GetRadialIndicatorRange() == 10);
	HouseClass::CurrentPlayer = nullptr;
	SessionClass::Instance.GameMode = 0;
	Library::Clear();
}

} // namespace

int main()
{
	world = new World;
	TestRadial();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
