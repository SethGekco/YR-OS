// Library Gamma 7 (Ares 0.A): fixes. An aircraft's enter cursor over any
// building of its Dock= list (others: select); no Behind animation for an
// open-topped transport's passenger; map events naming a multiplayer slot
// (4475 to 4482) mean the house playing it, none for an empty slot or a
// defeated house (the event does not fire). The hooks
// (AircraftClass::MouseOverObject, TechnoClass::Update, TEventClass) are
// checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "scenario/scenarioclass.h"

#include <cstdio>

using namespace W12n;

namespace {

void TestDock()
{
	AircraftTypeClass & jet = *new AircraftTypeClass("G7XJET");      // kept
	BuildingTypeClass & field = *new BuildingTypeClass("G7XFIELD");  // kept
	BuildingTypeClass & depot = *new BuildingTypeClass("G7XDEPOT");  // kept
	jet.Dock.AddItem(&field);
	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Check("gamma6: gamemd's repair pads", Library::Gamma7::Dock_Cursor(&jet, &depot, true)
		&& !Library::Gamma7::Dock_Cursor(&jet, &field, false));
	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Check("gamma7: its Dock= building", Library::Gamma7::Dock_Cursor(&jet, &field, false));
	Check("gamma7: not another repair pad", !Library::Gamma7::Dock_Cursor(&jet, &depot, true));
	Library::Clear();
	jet.Dock.Count = 0;
}

void TestBehind()
{
	FakeUnit rider;
	rider.InOpenToppedTransport = true;
	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Check("gamma6: marked", !Library::Gamma7::No_Behind_Mark(&rider));
	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Check("gamma7: a passenger unmarked", Library::Gamma7::No_Behind_Mark(&rider));
	rider.InOpenToppedTransport = false;
	Check("gamma7: others marked", !Library::Gamma7::No_Behind_Mark(&rider));
	Library::Clear();
}

void TestPlayerAt()
{
	HouseTypeClass first;
	HouseTypeClass second;
	first.ArrayIndex = 0;
	second.ArrayIndex = 1;
	HouseClass & one = *new HouseClass; // kept
	HouseClass & two = *new HouseClass; // kept
	one.Type = &first;
	two.Type = &second;
	one.ArrayIndex = 0;
	two.ArrayIndex = 1;
	HouseClass * houses[2] = {&one, &two};
	LentArray<HouseClass *> lent(HouseClass::Array, houses, 2);
	int const slotA = ScenarioClass::Instance->HouseIndices[0];
	int const slotB = ScenarioClass::Instance->HouseIndices[1];
	ScenarioClass::Instance->HouseIndices[0] = 1;
	ScenarioClass::Instance->HouseIndices[1] = 7; // no such house

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Check("gamma6: a slot is no country", Library::Gamma7::Event_House(4475) == nullptr);
	CheckIs("gamma6: the number as it is", Library::Gamma7::Event_House_Index(4475), 4475);
	Check("gamma6: no house, fired", Library::Gamma7::Event_Without_House(4475));

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Check("gamma7: Player @ A", Library::Gamma7::Event_House(4475) == &two);
	CheckIs("gamma7: its index", Library::Gamma7::Event_House_Index(4475), 1);
	Check("gamma7: a country as before", Library::Gamma7::Event_House(0) == &one);
	CheckIs("gamma7: an index as before", Library::Gamma7::Event_House_Index(0), 0);
	Check("gamma7: an empty slot", Library::Gamma7::Event_House(4476) == nullptr
		&& Library::Gamma7::Event_House_Index(4476) == -2);
	Check("gamma7: a slot's event not fired", !Library::Gamma7::Event_Without_House(4476));
	Check("gamma7: a country's still fired", Library::Gamma7::Event_Without_House(9));
	two.Defeated = true;
	Check("gamma7: a defeated player", Library::Gamma7::Event_House(4475) == nullptr);
	two.Defeated = false;
	Library::Clear();

	ScenarioClass::Instance->HouseIndices[0] = slotA;
	ScenarioClass::Instance->HouseIndices[1] = slotB;
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestDock();
	TestBehind();
	TestPlayerAt();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
