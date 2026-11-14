// RulesClass::Read_AircraftTypes (wave 13b, upper range) on the wave 10a
// world. Expected values by hand from the pseudocode of 0x6723D0: every
// value of [AircraftTypes] (at most 31 characters) that is not empty is
// found or made through AircraftTypeClass::FindOrAllocate (case-insensitive;
// "none" makes nothing); true when the list has any key.
// VERIFIES 0x6723D0
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "ini/cciniclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

void TestAircraftTypes()
{
	RulesClass & rules = *RulesClass::Instance;
	CCINIClass empty;
	Check("aircraft types: no list", !rules.Read_AircraftTypes(&empty));
	int const before = AircraftTypeClass::Array.Count;
	CCINIClass ini;
	ini.WriteString("AircraftTypes", "0", "W13UJET");
	ini.WriteString("AircraftTypes", "1", "W13UCOPTER");
	ini.WriteString("AircraftTypes", "2", "w13ujet");
	ini.WriteString("AircraftTypes", "3", "none");
	Check("aircraft types: a list", rules.Read_AircraftTypes(&ini));
	CheckIs("aircraft types: two made", AircraftTypeClass::Array.Count, before + 2);
	Check("aircraft types: in list order", AircraftTypeClass::Array.Count == before + 2
		&& std::strcmp(AircraftTypeClass::Array.Items[before]->ID, "W13UJET") == 0
		&& std::strcmp(AircraftTypeClass::Array.Items[before + 1]->ID, "W13UCOPTER") == 0);
	// Read again: all found, nothing more made.
	Check("aircraft types: again", rules.Read_AircraftTypes(&ini));
	CheckIs("aircraft types: none more", AircraftTypeClass::Array.Count, before + 2);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World world;
	TestAircraftTypes();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
