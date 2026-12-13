// Library Beta 2 (NPatch SE): CrewType= and Crewed= aircraft
// (Pilot_from_destroyed_aircraft.htm), as read and answered.

#include "w10a_world.h"

#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/beta2.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

void TestCrewType()
{
	InfantryTypeClass & pilot = *new InfantryTypeClass; // kept: types outlive the arrays they are lent to
	std::strcpy(pilot.ID, "B2PILOT");
	InfantryTypeClass * infantry[1] = {&pilot};
	LentArray<InfantryTypeClass *> lent(InfantryTypeClass::Array, infantry, 1);
	UnitTypeClass tank;
	std::strcpy(tank.ID, "B2TANK");
	UnitTypeClass other;
	std::strcpy(other.ID, "B2OTHER");

	CCINIClass ini;
	ini.WriteString("B2TANK", "CrewType", "B2PILOT");
	ini.WriteString("B2OTHER", "CrewType", "NOSUCH");

	Library::Clear();
	Library::Select(Library::Id::Beta1);
	Library::Read_Techno_Type(&tank, &ini);
	Check("beta1: CrewType= not read", Library::Beta2::Crew_Type(&tank) == nullptr);

	Library::Clear();
	Library::Select(Library::Id::Beta2);
	Library::Read_Techno_Type(&tank, &ini);
	Library::Read_Techno_Type(&other, &ini);
	Check("beta2: the type's crew", Library::Beta2::Crew_Type(&tank) == &pilot);
	Check("beta2: a name not listed: none", Library::Beta2::Crew_Type(&other) == nullptr);
	CCINIClass none;
	Library::Read_Techno_Type(&tank, &none);
	Check("a later read without it keeps it", Library::Beta2::Crew_Type(&tank) == &pilot);
	Check("no aircraft: no crew", Library::Beta2::Aircraft_Crew(nullptr, false) == nullptr);

	Library::Clear();
	Check("cleared: none", Library::Beta2::Crew_Type(&tank) == nullptr);
	Library::Select(Library::Id::Beta2);
	Check("chosen again: forgotten", Library::Beta2::Crew_Type(&tank) == nullptr);
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestCrewType();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
