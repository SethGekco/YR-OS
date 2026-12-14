// Library Gamma 10 (Ares 0.E): RelativeDamage= (Relative_Damage). The
// hook at the top of TechnoClass::ReceiveDamage is checked by the code
// review.

#include "w10a_world.h"
#include "fakes.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma10.h"
#include "library/library.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

void TestRelative()
{
	UnitTypeClass & tankType = *new UnitTypeClass("G10DTANK"); // kept
	tankType.Strength = 400;
	UnitTypeClass & beastType = *new UnitTypeClass("G10DBEAST"); // kept
	beastType.Strength = 200;
	beastType.Organic = true;
	AircraftTypeClass & planeType = *new AircraftTypeClass("G10DPLANE"); // kept
	planeType.Strength = 300;
	WarheadTypeClass & mad = *new WarheadTypeClass("G10DMAD"); // kept
	WarheadTypeClass & plain = *new WarheadTypeClass("G10DPLAIN"); // kept
	CCINIClass rules;
	rules.WriteString("G10DMAD", "RelativeDamage", "yes");
	rules.WriteString("G10DMAD", "RelativeDamage.Vehicles", "50");
	rules.WriteString("G10DMAD", "RelativeDamage.Infantry", "-25");
	rules.WriteString("G10DMAD", "RelativeDamage.Aircraft", "250");
	FakeUnit tank;
	tank.Type = &tankType;
	tank.Health = 100;
	FakeUnit beast;
	beast.Type = &beastType;
	beast.Health = 120;
	FakeAircraft plane;
	plane.Type = &planeType;
	plane.Health = 300;

	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Library::Read_Warhead_Type(&mad, &rules);
	int damage = 10;
	Check("gamma9: the damage as it was", !Library::Gamma10::Relative_Damage(&tank, &mad, &damage) && damage == 10);

	Library::Clear();
	Library::Select(Library::Id::Gamma10);
	Library::Read_Warhead_Type(&mad, &rules);
	damage = 10;
	Check("gamma10: a vehicle, half its strength", !Library::Gamma10::Relative_Damage(&tank, &mad, &damage) && damage == 200);
	damage = 10;
	Check("gamma10: an organic vehicle as infantry, a quarter of its health",
		!Library::Gamma10::Relative_Damage(&beast, &mad, &damage) && damage == 30);
	damage = 10;
	Check("gamma10: an aircraft, the share taken to 100", !Library::Gamma10::Relative_Damage(&plane, &mad, &damage)
		&& damage == 300);
	damage = -5;
	Check("gamma10: a heal stays one", !Library::Gamma10::Relative_Damage(&tank, &mad, &damage) && damage == -200);
	damage = 10;
	Check("gamma10: another warhead as it was", !Library::Gamma10::Relative_Damage(&tank, &plain, &damage) && damage == 10);
	beastType.Organic = false;
	damage = 10;
	Check("gamma10: a plain vehicle's share", !Library::Gamma10::Relative_Damage(&beast, &mad, &damage) && damage == 100);
	rules.WriteString("G10DMAD", "RelativeDamage.Vehicles", "0");
	Library::Read_Warhead_Type(&mad, &rules);
	damage = 10;
	Check("gamma10: a share of 0, no damage", Library::Gamma10::Relative_Damage(&tank, &mad, &damage) && damage == 0);
	Library::Clear();
	damage = 10;
	Check("cleared", !Library::Gamma10::Relative_Damage(&tank, &mad, &damage) && damage == 10);
	tank.Type = nullptr;
	beast.Type = nullptr;
	plane.Type = nullptr;
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestRelative();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
