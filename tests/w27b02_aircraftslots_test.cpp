// Four vtable-only entries of AircraftClass's vtable (0x7E22A4), called by
// their qualified names. Expected values by hand from the disassembly:
// - IsStrange (slot 32, 0x41B910): `mov eax, [ecx]; jmp [eax+0x50]`, a
//   tail call of slot 20 (IsOnFloor) through the vtable, its answer.
// - WhatAmI (slot 11, 0x41C180): `mov eax, 2`, Aircraft.
// - GetUIName (slot 36, 0x41C1D0): the type (+0x6C4), its UIName pointer
//   (+0x60), unchanged.
// - GetType (slot 34, 0x41C200): the type pointer (+0x6C4).
#include "fakes.h"
#include "w12a_typerules.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "map/mapclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// Slot 20 recorded: counted, answering Floor.
struct Jet : FakeAircraft
{
	bool IsOnFloor() const override
	{
		++FloorAsked;
		return Floor;
	}
	bool Floor = false;
	mutable int FloorAsked = 0;
};

} // namespace

int main()
{
	RulesToTheEnd(); // the types die announcing themselves to the rules
	static CellClass * cellTable[0x40000] = {};
	MapClass::Instance.Cells.Items = cellTable;
	MapClass::Instance.Cells.Capacity = 0x40000;

	AircraftTypeClass harrier;
	AircraftTypeClass kirov;
	static WideChar const harrierName[] = u"Harrier";
	static WideChar const kirovName[] = u"Kirov";
	harrier.UIName = harrierName;
	kirov.UIName = kirovName;
	{
		Jet jet;

		// VERIFIES 0x41B910
		jet.Floor = true;
		Check("IsStrange: slot 20's true", jet.AircraftClass::IsStrange());
		Check("IsStrange: slot 20 asked once", jet.FloorAsked == 1);
		jet.Floor = false;
		Check("IsStrange: slot 20's false", !jet.AircraftClass::IsStrange());
		Check("IsStrange: slot 20 asked again", jet.FloorAsked == 2);

		// VERIFIES 0x41C180
		Check("WhatAmI: Aircraft, 2", jet.AircraftClass::WhatAmI() == AbstractType::Aircraft
			&& static_cast<int>(jet.AircraftClass::WhatAmI()) == 2);

		// VERIFIES 0x41C200
		jet.Type = &harrier;
		Check("GetType: the Type field", jet.AircraftClass::GetType() == &harrier);
		jet.Type = &kirov;
		Check("GetType: follows the field", jet.AircraftClass::GetType() == &kirov);
		jet.Type = nullptr;
		Check("GetType: null for none", jet.AircraftClass::GetType() == nullptr);

		// VERIFIES 0x41C1D0
		jet.Type = &harrier;
		Check("GetUIName: the type's pointer", jet.AircraftClass::GetUIName() == harrierName);
		jet.Type = &kirov;
		Check("GetUIName: the other type's", jet.AircraftClass::GetUIName() == kirovName);
		kirov.UIName = nullptr;
		Check("GetUIName: a null UIName as it is", jet.AircraftClass::GetUIName() == nullptr);
		jet.Type = &harrier;
	}

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
