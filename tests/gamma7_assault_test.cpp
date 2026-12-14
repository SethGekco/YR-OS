// Library Gamma 7 (Ares 0.A): [TechnoType] Assaulter.Level=, as the
// library reads and answers it. The hook (BuildingClass::CanBeOccupiedBy's
// assaulter test) is checked by the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma7.h"
#include "library/library.h"

#include <cstdio>

using namespace W10a;

int main()
{
	static World world;
	world.Reset();
	InfantryTypeClass & guardian = *new InfantryTypeClass("G7ASGUARD"); // kept
	InfantryTypeClass & elite = *new InfantryTypeClass("G7ASELITE");    // kept
	BuildingTypeClass & house = *new BuildingTypeClass("G7ASHOUSE");     // kept
	BuildingTypeClass & keep = *new BuildingTypeClass("G7ASKEEP");       // kept
	BuildingTypeClass & shrine = *new BuildingTypeClass("G7ASSHRINE");   // kept
	CCINIClass rules;
	rules.WriteString("G7ASELITE", "Assaulter.Level", "2");
	rules.WriteString("G7ASKEEP", "Assaulter.Level", "1");
	rules.WriteString("G7ASSHRINE", "Assaulter.Level", "-1");
	auto const read = [&]() {
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&guardian, &elite, &house, &keep, &shrine}) {
			Library::Read_Techno_Type(type, &rules);
		}
	};

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	read();
	Check("gamma6: any building", Library::Gamma7::May_Assault(&shrine, &guardian));

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	read();
	Check("gamma7: level 0 at level 0", Library::Gamma7::May_Assault(&house, &guardian));
	Check("gamma7: not level 1 at level 0", !Library::Gamma7::May_Assault(&keep, &guardian));
	Check("gamma7: level 1 at level 2", Library::Gamma7::May_Assault(&keep, &elite));
	Check("gamma7: never a negative level", !Library::Gamma7::May_Assault(&shrine, &elite));

	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
