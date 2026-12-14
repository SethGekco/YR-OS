// Library Gamma 7 (Ares 0.9, 0.A): KillDriver.Owner=, Message.SilosNeeded=,
// LostEvaEvent=, Message.Capture=, Message.Lost=, Passengers.Allowed=,
// Passengers.Disallowed= and [UISettings] QuickExit=, as the library reads
// and answers them. The hooks (Gamma2::Kill_Driver, Gamma5::Silos_Needed,
// BuildingClass's capture speech, UnitClass's and AircraftClass's loading
// answers, Select_Game's quit question) are checked by the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

int main()
{
	static World world;
	world.Reset();
	WarheadTypeClass & civ = *new WarheadTypeClass("G7TGCIV");    // kept
	WarheadTypeClass & neu = *new WarheadTypeClass("G7TGNEU");    // kept
	WarheadTypeClass & plain = *new WarheadTypeClass("G7TGPLAIN"); // kept
	BuildingTypeClass & derrick = *new BuildingTypeClass("G7TGOIL"); // kept
	BuildingTypeClass & other = *new BuildingTypeClass("G7TGOTHER"); // kept
	UnitTypeClass & ifv = *new UnitTypeClass("G7TGIFV");       // kept
	UnitTypeClass & bus = *new UnitTypeClass("G7TGBUS");       // kept
	AircraftTypeClass & heli = *new AircraftTypeClass("G7TGHELI"); // kept
	InfantryTypeClass & gi = *new InfantryTypeClass("G7TGGI");   // kept
	InfantryTypeClass & dog = *new InfantryTypeClass("G7TGDOG"); // kept
	CCINIClass rules;
	rules.WriteString("G7TGCIV", "KillDriver.Owner", "civilian");
	rules.WriteString("G7TGNEU", "KillDriver.Owner", "Neutral");
	rules.WriteString("G7TGOIL", "LostEvaEvent", "EVA_OilLost");
	rules.WriteString("G7TGOIL", "Message.Capture", "MSG:OilTaken");
	rules.WriteString("G7TGOIL", "Message.Lost", "MSG:OilLost");
	rules.WriteString("G7TGIFV", "Passengers.Allowed", "g7tggi, G7TGNONE");
	rules.WriteString("G7TGBUS", "Passengers.Disallowed", "G7TGDOG");
	rules.WriteString("G7TGHELI", "Passengers.Allowed", "G7TGOIL");
	rules.WriteString("General", "Message.SilosNeeded", "MSG:Silos");
	CCINIClass ui;
	ui.WriteString("UISettings", "QuickExit", "yes");
	auto const read = [&]() {
		for (WarheadTypeClass * warhead : {&civ, &neu, &plain}) {
			Library::Read_Warhead_Type(warhead, &rules);
		}
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&derrick, &other, &ifv, &bus, &heli, &gi, &dog}) {
			Library::Read_Techno_Type(type, &rules);
		}
		Library::Read_General(&rules);
	};
	FakeInfantry soldier;
	soldier.Type = &gi;
	FakeInfantry hound;
	hound.Type = &dog;

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	read();
	CheckIs("gamma6: KillDriver.Owner= not read", Library::Gamma7::Driver_Owner_Kind(&civ), 2);
	Check("gamma6: the speech", std::strcmp(Library::Gamma7::Lost_Eva(&derrick, "EVA_TechBuildingLost"), "EVA_TechBuildingLost") == 0);
	Check("gamma6: anyone rides", Library::Gamma7::Passenger_Allowed(&bus, &hound));
	Library::Gamma7::Read_UI_Settings(&ui);
	Check("gamma6: the quit question", !Library::Gamma7::Quick_Exit());

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	read();
	CheckIs("gamma7: civilian", Library::Gamma7::Driver_Owner_Kind(&civ), 3);
	CheckIs("gamma7: neutral", Library::Gamma7::Driver_Owner_Kind(&neu), 1);
	CheckIs("gamma7: special by default", Library::Gamma7::Driver_Owner_Kind(&plain), 2);
	Check("gamma7: the Special house kept for special",
		Library::Gamma7::Driver_Owner(&plain, reinterpret_cast<HouseClass *>(&world)) == reinterpret_cast<HouseClass *>(&world));
	Check("gamma7: LostEvaEvent=", std::strcmp(Library::Gamma7::Lost_Eva(&derrick, "EVA_TechBuildingLost"), "EVA_OilLost") == 0);
	Check("gamma7: another building's speech", std::strcmp(Library::Gamma7::Lost_Eva(&other, "EVA_TechBuildingLost"), "EVA_TechBuildingLost") == 0);
	Check("gamma7: Message.Capture=", std::strcmp(Library::Gamma7::Tech_Label(&derrick, true), "MSG:OilTaken") == 0);
	Check("gamma7: Message.Lost=", std::strcmp(Library::Gamma7::Tech_Label(&derrick, false), "MSG:OilLost") == 0);
	Check("gamma7: none for another", Library::Gamma7::Tech_Label(&other, true)[0] == 0);
	Check("gamma7: Message.SilosNeeded=", std::strcmp(Library::Gamma7::Silos_Label(), "MSG:Silos") == 0);
	CCINIClass map;
	map.WriteString("General", "Message.SilosNeeded", "");
	Library::Read_General(&map);
	Check("gamma7: a blank value does not unset it", std::strcmp(Library::Gamma7::Silos_Label(), "MSG:Silos") == 0);

	Check("gamma7: Passengers.Allowed= lets the listed in", Library::Gamma7::Passenger_Allowed(&ifv, &soldier));
	Check("gamma7: and no other", !Library::Gamma7::Passenger_Allowed(&ifv, &hound));
	Check("gamma7: Passengers.Disallowed= keeps the listed out", !Library::Gamma7::Passenger_Allowed(&bus, &hound));
	Check("gamma7: the others ride", Library::Gamma7::Passenger_Allowed(&bus, &soldier));
	Check("gamma7: a building listed keeps everyone out", !Library::Gamma7::Passenger_Allowed(&heli, &soldier)
		&& !Library::Gamma7::Passenger_Allowed(&heli, &hound));
	Check("gamma7: an unlisted transport", Library::Gamma7::Passenger_Allowed(&other, &hound));

	Check("gamma7: no QuickExit= read: the question", !(Library::Gamma7::Read_UI_Settings(nullptr), Library::Gamma7::Quick_Exit()));
	Library::Gamma7::Read_UI_Settings(&ui);
	Check("gamma7: QuickExit=yes", Library::Gamma7::Quick_Exit());

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Check("cleared: the keys forgotten", Library::Gamma7::Passenger_Allowed(&bus, &hound)
		&& Library::Gamma7::Driver_Owner_Kind(&civ) == 2 && Library::Gamma7::Silos_Label()[0] == 0);
	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
