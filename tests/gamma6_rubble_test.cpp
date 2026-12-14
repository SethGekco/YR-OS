// Library Gamma 6 (Ares 0.8): Advanced Rubble's Rubble.Destroyed.Remove=,
// .Owner=, .Strength=, .Anim= and Rubble.Intact.Remove=, .Owner=,
// .Strength=, .Anim=: the strength rule (Rubble_Health), the owner kinds
// and an engineer's repair of rubble that only goes away. The placing
// (BuildingClass::AfterDestruction, the engineer in InfantryClass's
// update) is checked by the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/library.h"

#include <cstdio>

using namespace W10a;

int main()
{
	static World world;
	world.Reset();
	BuildingTypeClass & trench = *new BuildingTypeClass("G6RBTRENCH"); // kept
	BuildingTypeClass & hole = *new BuildingTypeClass("G6RBHOLE"); // kept
	BuildingTypeClass & crater = *new BuildingTypeClass("G6RBCRATER"); // kept
	CCINIClass rules;
	rules.WriteString("G6RBTRENCH", "Rubble.Destroyed", "G6RBHOLE");
	rules.WriteString("G6RBTRENCH", "Rubble.Destroyed.Owner", "neutral");
	rules.WriteString("G6RBTRENCH", "Rubble.Destroyed.Strength", "-50");
	rules.WriteString("G6RBHOLE", "Rubble.Intact", "G6RBTRENCH");
	rules.WriteString("G6RBHOLE", "Rubble.Intact.Owner", "Civilian");
	rules.WriteString("G6RBCRATER", "Rubble.Intact.Remove", "yes");
	auto const read = [&]() {
		for (BuildingTypeClass * type : {&trench, &hole, &crater}) {
			Library::Read_Techno_Type(type, &rules);
		}
	};
	FakeBuilding pit;
	pit.Type = &crater;

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	read();
	Check("gamma5: no owner keys", Library::Gamma1::Rubble_Owner_Kind(&trench, true) == 0);
	Check("gamma5: no Rubble.Intact.Remove=", !Library::Gamma1::Rubble_Repairable(&pit));

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	read();
	Check("gamma6: Rubble.Destroyed.Owner=neutral", Library::Gamma1::Rubble_Owner_Kind(&trench, true) == 1);
	Check("gamma6: Rubble.Intact.Owner=civilian", Library::Gamma1::Rubble_Owner_Kind(&hole, false) == 3);
	Check("gamma6: the owner by default", Library::Gamma1::Rubble_Owner_Kind(&hole, true) == 0);
	Check("gamma6: an engineer may remove it", Library::Gamma1::Rubble_Repairable(&pit));
	Check("gamma6: strength as given", Library::Gamma1::Rubble_Health(300, 1000) == 300);
	Check("gamma6: a percentage", Library::Gamma1::Rubble_Health(-50, 1000) == 500
		&& Library::Gamma1::Rubble_Health(-1, 1000) == 10 && Library::Gamma1::Rubble_Health(-1, 50) == 1);
	Check("gamma6: anything else full", Library::Gamma1::Rubble_Health(0, 1000) == 1000
		&& Library::Gamma1::Rubble_Health(2000, 1000) == 1000 && Library::Gamma1::Rubble_Health(-100, 1000) == 1000);
	pit.InLimbo = false;
	Library::Gamma1::Finish_Rubble(&pit);
	Check("gamma6: rubble not marked for removal stays", !pit.InLimbo);
	pit.InLimbo = true; // never on the map

	Library::Clear();
	Check("cleared: none", !Library::Gamma1::Rubble_Repairable(&pit));
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
