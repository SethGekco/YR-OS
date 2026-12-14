// Library Gamma 7 (Ares 0.B): [General] Prerequisite<X>Alternate= for
// every generic group, as the library reads it and Gamma 1's check asks
// it (Prerequisite_Lists).

#include "w10a_world.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

int main()
{
	static World world;
	world.Reset();
	UnitTypeClass & harvester = *new UnitTypeClass("G7PRHARV");     // kept
	UnitTypeClass & sub = *new UnitTypeClass("G7PRSUB");            // kept
	InfantryTypeClass & diver = *new InfantryTypeClass("G7PRDIVER"); // kept
	BuildingTypeClass & yard = *new BuildingTypeClass("G7PRYARD");  // kept
	UnitTypeClass & cruiser = *new UnitTypeClass("G7PRCRUISE");     // kept
	CCINIClass rules;
	rules.WriteString("General", "PrerequisiteNavalyardAlternate", "G7PRSUB, G7PRDIVER");
	rules.WriteString("General", "PrerequisiteProcAlternate", "G7PRHARV,G7PRSUB");
	rules.WriteString("GenericPrerequisites", "NAVALYARD", "G7PRYARD");
	rules.WriteString("G7PRCRUISE", "Prerequisite", "NAVALYARD");
	HouseClass & house = *new HouseClass; // kept
	house.ActiveUnitTypes.Increment(sub.ArrayIndex);
	auto const read = [&]() {
		Library::Read_General(&rules);
		Library::Read_Techno_Type(&cruiser, &rules);
	};

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	read();
	Check("gamma6: no alternates", !Library::Gamma7::Alternate_Met(&house, "NAVALYARD"));
	CheckIs("gamma6: the group unmet", Library::Gamma1::Prerequisite_Lists(&house, &cruiser), 0);

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	read();
	Check("gamma7: a sub stands in for a naval yard", Library::Gamma7::Alternate_Met(&house, "Navalyard"));
	Check("gamma7: and for a refinery (a list)", Library::Gamma7::Alternate_Met(&house, "PROC"));
	Check("gamma7: no other group", !Library::Gamma7::Alternate_Met(&house, "RADAR"));
	CheckIs("gamma7: the group met", Library::Gamma1::Prerequisite_Lists(&house, &cruiser), 1);
	house.ActiveUnitTypes.Decrement(sub.ArrayIndex);
	house.ActiveInfantryTypes.Increment(diver.ArrayIndex);
	Check("gamma7: a diver as well", Library::Gamma7::Alternate_Met(&house, "NAVALYARD"));
	house.ActiveInfantryTypes.Decrement(diver.ArrayIndex);
	CheckIs("gamma7: none of them", Library::Gamma1::Prerequisite_Lists(&house, &cruiser), 0);
	(void)harvester;
	(void)yard;

	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
