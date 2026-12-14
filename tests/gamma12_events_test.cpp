// Library Gamma 12 (Ares 3.0), the twelfth batch: trigger events 62 to 88
// and [TechnoType] KeepAlive=, as the library reads and answers them (the
// attach types, the situational kinds' tests, the incidental kinds only
// for their own raise, KeepAlive's defaults and the house's keepers). The
// raises and hooks (TEventClass, ObjectClass::ReceiveDamage, TechnoClass's
// deaths, SuperClass, BuildingLightClass, the hijacks, Gamma 1's EMP,
// Gamma 2's driver, abduction and reverse engineering, HouseClass::Update)
// are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma12.h"
#include "library/library.h"
#include "trigger/teventclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

void TestEvents()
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
	LentArray<HouseClass *> lentHouses(HouseClass::Array, houses, 2);

	UnitTypeClass & tank = *new UnitTypeClass("G12ETANK");           // kept
	UnitTypeClass & keeper = *new UnitTypeClass("G12EKEEP");         // kept
	BuildingTypeClass & base = *new BuildingTypeClass("G12EBASE");   // kept
	BuildingTypeClass & shed = *new BuildingTypeClass("G12ESHED");   // kept
	BuildingTypeClass & tower = *new BuildingTypeClass("G12ETOWER"); // kept
	shed.DontScore = true;
	tower.Insignificant = true;

	FakeUnit a;
	FakeUnit b;
	FakeUnit c;
	a.Type = &tank;
	b.Type = &tank;
	c.Type = &tank;
	a.Owner = &one;
	b.Owner = &one;
	c.Owner = &two;
	FakeBuilding hall;
	hall.Type = &base;
	hall.Owner = &two;
	hall.IsAlive = true;
	TechnoClass * listed[4] = {&a, &b, &c, &hall};
	LentArray<TechnoClass *> lentTechnos(TechnoClass::Array, listed, 4);

	TEventClass & event = *new TEventClass; // kept
	bool persistent = false;

	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	CheckIs("gamma11: no attach type", static_cast<int>(Library::Gamma12::Event_Attach(75)), 0);
	event.EventKind = 62;
	CheckIs("gamma11: not ours", Library::Gamma12::Event_Occured(&event, 62, &one, &persistent), -1);

	CCINIClass ini;
	ini.WriteString("G12EKEEP", "KeepAlive", "yes");
	ini.WriteString("G12ETOWER", "KeepAlive", "no");
	Library::Clear();
	Library::Select(Library::Id::Gamma12);
	CheckIs("75: the house's", static_cast<int>(Library::Gamma12::Event_Attach(75)), 8);
	CheckIs("81: the house's", static_cast<int>(Library::Gamma12::Event_Attach(81)), 8);
	CheckIs("87: the house's", static_cast<int>(Library::Gamma12::Event_Attach(87)), 8);
	CheckIs("77: the logic's", static_cast<int>(Library::Gamma12::Event_Attach(77)), 0x10);
	CheckIs("86: the logic's", static_cast<int>(Library::Gamma12::Event_Attach(86)), 0x10);
	CheckIs("62: the object's", static_cast<int>(Library::Gamma12::Event_Attach(62)), 2);
	CheckIs("85: the object's", static_cast<int>(Library::Gamma12::Event_Attach(85)), 2);
	CheckIs("89: none", static_cast<int>(Library::Gamma12::Event_Attach(89)), 0);
	CheckIs("61: none", static_cast<int>(Library::Gamma12::Event_Attach(61)), 0);

	// The incidental kinds: their own raise only.
	event.EventKind = 61;
	CheckIs("61 is gamemd's", Library::Gamma12::Event_Occured(&event, 61, &one, &persistent), -1);
	event.EventKind = 62;
	persistent = false;
	CheckIs("62 raised", Library::Gamma12::Event_Occured(&event, 62, &one, &persistent), 1);
	Check("62 not persistent", !persistent);
	CheckIs("62 another raise", Library::Gamma12::Event_Occured(&event, 8, &one, &persistent), 0);
	event.EventKind = 67;
	CheckIs("67 raised, persistent", Library::Gamma12::Event_Occured(&event, 67, &one, &persistent), 1);
	Check("67 persistent", persistent);
	Unsorted::ArmageddonMode = true;
	CheckIs("67 in Armageddon", Library::Gamma12::Event_Occured(&event, 67, &one, &persistent), 0);
	Unsorted::ArmageddonMode = false;
	event.EventKind = 63;
	event.Value = 0;
	CheckIs("63 without the deed's house", Library::Gamma12::Event_Occured(&event, 63, &one, &persistent), 0);
	event.EventKind = 75;
	CheckIs("75 outside a launch", Library::Gamma12::Event_Occured(&event, 75, &one, &persistent), 0);

	// 81 and 82: the trigger's house's count; 86: everybody's.
	std::strcpy(event.String, "G12ETANK");
	event.EventKind = 81;
	event.Value = 2;
	CheckIs("81: two of one's", Library::Gamma12::Event_Occured(&event, 8, &one, &persistent), 1);
	CheckIs("81: one of two's", Library::Gamma12::Event_Occured(&event, 8, &two, &persistent), 0);
	CheckIs("81: no house", Library::Gamma12::Event_Occured(&event, 8, nullptr, &persistent), 0);
	event.EventKind = 82;
	CheckIs("82: one's not fewer", Library::Gamma12::Event_Occured(&event, 8, &one, &persistent), 0);
	CheckIs("82: two's fewer", Library::Gamma12::Event_Occured(&event, 8, &two, &persistent), 1);
	event.EventKind = 86;
	event.Value = 3;
	CheckIs("86: three, no more than 3", Library::Gamma12::Event_Occured(&event, 0x0D, nullptr, &persistent), 1);
	event.Value = 2;
	CheckIs("86: three, more than 2", Library::Gamma12::Event_Occured(&event, 0x0D, nullptr, &persistent), 0);
	std::strcpy(event.String, "G12ENONE");
	CheckIs("86: no such type", Library::Gamma12::Event_Occured(&event, 0x0D, nullptr, &persistent), 0);

	// KeepAlive=.
	Library::Read_Techno_Type(&keeper, &ini);
	Library::Read_Techno_Type(&tower, &ini);
	Check("a building keeps alive", Library::Gamma12::Keeps_Alive(&base));
	Check("DontScore= does not", !Library::Gamma12::Keeps_Alive(&shed));
	Check("KeepAlive=no does not", !Library::Gamma12::Keeps_Alive(&tower));
	Check("a unit does not", !Library::Gamma12::Keeps_Alive(&tank));
	Check("KeepAlive=yes does", Library::Gamma12::Keeps_Alive(&keeper));
	Check("given", Library::Gamma12::Keep_Alive_Given());
	Check("two kept by its hall", Library::Gamma12::Kept_Alive(&two, false));
	Check("one by nothing", !Library::Gamma12::Kept_Alive(&one, false));
	event.EventKind = 87;
	event.Value = 1; // two's country
	persistent = false;
	CheckIs("87: two has one", Library::Gamma12::Event_Occured(&event, 8, &one, &persistent), 0);
	event.Value = 0;
	CheckIs("87: one has none", Library::Gamma12::Event_Occured(&event, 8, &two, &persistent), 1);
	Check("87 persistent", persistent);
	a.Type = &keeper;
	Check("one kept by its unit", Library::Gamma12::Kept_Alive(&one, false));
	event.EventKind = 88;
	CheckIs("88: one has no building", Library::Gamma12::Event_Occured(&event, 8, &two, &persistent), 1);
	hall.IsAlive = false;
	Check("the remembered keeper dead: none", !Library::Gamma12::Kept_Alive(&two, false));
	hall.IsAlive = true;
	Library::Gamma12::Kept_Alive(&two, false);
	Library::Gamma12::Forget_Keeper(&hall);
	Check("forgotten, found again", Library::Gamma12::Kept_Alive(&two, false));

	Library::Clear();
	Check("cleared", !Library::Gamma12::Keep_Alive_Given());
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestEvents();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
