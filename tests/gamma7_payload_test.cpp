// Library Gamma 7 (Ares 0.A): InitialPayload.Types= and
// InitialPayload.Nums=, as the library reads them and plans the payload.
// The hooks (FootClass::Unlimbo, BuildingClass::Unlimbo) and the objects
// made are checked by the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

int main()
{
	static World world;
	world.Reset();
	InfantryTypeClass & gi = *new InfantryTypeClass("G7PLGI");     // kept
	UnitTypeClass & buggy = *new UnitTypeClass("G7PLBUGGY");       // kept
	UnitTypeClass & crawler = *new UnitTypeClass("G7PLCRAWL");     // kept
	UnitTypeClass & carrier = *new UnitTypeClass("G7PLCARRY");     // kept
	BuildingTypeClass & bunker = *new BuildingTypeClass("G7PLBUNK"); // kept
	BuildingTypeClass & depot = *new BuildingTypeClass("G7PLDEPOT"); // kept
	InfantryTypeClass & medic = *new InfantryTypeClass("G7PLMEDIC"); // kept
	medic.Passengers = 2;
	crawler.Passengers = 5;
	carrier.Passengers = 3;
	bunker.CanBeOccupied = true;
	bunker.MaxNumberOccupants = 3;
	CCINIClass rules;
	rules.WriteString("G7PLCRAWL", "InitialPayload.Types", "G7PLGI, G7PLBUGGY, G7PLBUNK");
	rules.WriteString("G7PLCRAWL", "InitialPayload.Nums", "2");
	rules.WriteString("G7PLCARRY", "InitialPayload.Types", "G7PLCRAWL,G7PLGI");
	rules.WriteString("G7PLBUNK", "InitialPayload.Types", "G7PLBUGGY,G7PLGI");
	rules.WriteString("G7PLBUNK", "InitialPayload.Nums", "1,5");
	rules.WriteString("G7PLDEPOT", "InitialPayload.Types", "G7PLGI");
	rules.WriteString("G7PLMEDIC", "InitialPayload.Types", "G7PLGI");
	rules.WriteString("G7PLMEDIC", "InitialPayload.Nums", "3");
	auto const read = [&]() {
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&gi, &buggy, &crawler, &carrier, &bunker, &depot, &medic}) {
			Library::Read_Techno_Type(type, &rules);
		}
	};
	FakeUnit a;
	a.Type = &crawler;
	FakeUnit b;
	b.Type = &carrier;
	FakeBuilding c;
	c.Type = &bunker;
	FakeBuilding d;
	d.Type = &depot;
	FakeInfantry e;
	e.Type = &medic;

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	read();
	Check("gamma6: none", Library::Gamma7::Payload_Plan(&a).empty());

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	read();
	std::vector<TechnoTypeClass *> const crawl = Library::Gamma7::Payload_Plan(&a);
	CheckIs("gamma7: the last number repeats, no building", static_cast<int>(crawl.size()), 4);
	Check("gamma7: in order", crawl.size() == 4 && crawl[0] == &gi && crawl[1] == &gi && crawl[2] == &buggy && crawl[3] == &buggy);
	std::vector<TechnoTypeClass *> const carry = Library::Gamma7::Payload_Plan(&b);
	Check("gamma7: no type with a payload of its own", carry.size() == 1 && carry[0] == &gi);
	std::vector<TechnoTypeClass *> const occupy = Library::Gamma7::Payload_Plan(&c);
	CheckIs("gamma7: infantry only, up to MaxNumberOccupants", static_cast<int>(occupy.size()), 3);
	Check("gamma7: the soldiers", !occupy.empty() && occupy[0] == &gi);
	Check("gamma7: not a plain building", Library::Gamma7::Payload_Plan(&d).empty());
	a.Passengers.NumPassengers = 3;
	CheckIs("gamma7: the room left", static_cast<int>(Library::Gamma7::Payload_Plan(&a).size()), 2);
	Check("gamma7: no infantry transport", Library::Gamma7::Payload_Plan(&e).empty());

	// LIBRARY Delta6 (Phobos 0.5): an infantry transport takes its payload.
	Library::Select(Library::Id::Delta6);
	read();
	std::vector<TechnoTypeClass *> const walk = Library::Gamma7::Payload_Plan(&e);
	Check("gamma7 with delta6: the infantry's three, two by its room", walk.size() == 2 && walk[0] == &gi && walk[1] == &gi);

	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
