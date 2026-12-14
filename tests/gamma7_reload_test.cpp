// Library Gamma 7 (Ares 0.B): [AircraftType] ReloadRate= and each
// aircraft reloaded on its own timer, as the library reads and answers
// them. The hooks (BuildingClass's UnitReload= mission) are checked by
// the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "game/globals.h"
#include "ini/cciniclass.h"
#include "library/gamma7.h"
#include "library/library.h"

#include <cstdio>

using namespace W10a;

int main()
{
	static World world;
	world.Reset();
	RulesClass::Instance->ReloadRate = 0.1; // 90 frames
	AircraftTypeClass & jet = *new AircraftTypeClass("G7RLJET");     // kept
	AircraftTypeClass & bomber = *new AircraftTypeClass("G7RLBOMB"); // kept
	jet.Ammo = 4;
	bomber.Ammo = 2;
	CCINIClass rules;
	rules.WriteString("G7RLBOMB", "ReloadRate", "0.5");
	auto const read = [&]() {
		Library::Read_Techno_Type(&jet, &rules);
		Library::Read_Techno_Type(&bomber, &rules);
	};
	FakeBuilding field;
	field.UniqueID = 700;
	FakeAircraft a;
	a.Type = &jet;
	a.UniqueID = 701;
	a.Ammo = 0;
	FakeAircraft b;
	b.Type = &bomber;
	b.UniqueID = 702;
	b.Ammo = 0;

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	read();
	Unsorted::CurrentFrame = 1000;
	Check("gamma6: every pass", Library::Gamma7::Craft_Due(&field, &a));
	CheckIs("gamma6: the airfield's delay", Library::Gamma7::Airfield_Delay(&field, 90), 90);

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	read();
	Unsorted::CurrentFrame = 1000;
	Check("gamma7: a whole interval first", !Library::Gamma7::Craft_Due(&field, &a));
	Check("gamma7: the bomber too", !Library::Gamma7::Craft_Due(&field, &b));
	CheckIs("gamma7: the nearest round", Library::Gamma7::Airfield_Delay(&field, 90), 90);
	Unsorted::CurrentFrame = 1090;
	Check("gamma7: [General] ReloadRate", Library::Gamma7::Craft_Due(&field, &a));
	Check("gamma7: ReloadRate=0.5 not yet", !Library::Gamma7::Craft_Due(&field, &b));
	CheckIs("gamma7: next round", Library::Gamma7::Airfield_Delay(&field, 90), 90);
	Unsorted::CurrentFrame = 1450;
	Check("gamma7: ReloadRate=0.5 at 450", Library::Gamma7::Craft_Due(&field, &b));
	Library::Gamma7::Craft_Left(&a);
	Unsorted::CurrentFrame = 1460;
	Check("gamma7: back after leaving waits", !Library::Gamma7::Craft_Due(&field, &a));
	CheckIs("gamma7: its interval", Library::Gamma7::Airfield_Delay(&field, 90), 90);

	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
