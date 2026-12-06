// Three type-class slot bodies (wave 27, batch b03), called through the
// vtable and by their qualified names. Expected values by hand from the
// disassembly:
// - 0x41CFB0, AircraftTypeClass slot 11 (vtable 0x7E2868): `mov eax, 3`.
// - 0x41CFD0, AircraftTypeClass slot 16: `mov eax, [ecx+0xDF8]`, the
//   ArrayIndex field.
// - 0x41FFD0, AITriggerTypeClass slot 11 (vtable 0x7E2A50): `mov eax,
//   0x3B` (59).
#include "fakes.h"
#include "w12a_typerules.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "aitrigger/aitriggertypeclass.h"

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

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft types die announcing themselves to the rules
	{
		AircraftTypeClass type;
		AbstractClass const & abstract = type;

		// VERIFIES 0x41CFB0
		Check("AircraftTypeClass::WhatAmI: 3", static_cast<int>(abstract.WhatAmI()) == 3
			&& static_cast<int>(type.AircraftTypeClass::WhatAmI()) == 3);

		// VERIFIES 0x41CFD0
		type.ArrayIndex = 7;
		Check("GetArrayIndex: the field (7)", abstract.GetArrayIndex() == 7);
		type.ArrayIndex = -1;
		Check("GetArrayIndex: the field (-1)", type.AircraftTypeClass::GetArrayIndex() == -1);
		type.ArrayIndex = 0x12345;
		Check("GetArrayIndex: the field (0x12345)", abstract.GetArrayIndex() == 0x12345);
		type.ArrayIndex = -1;
	}
	{
		AITriggerTypeClass trigger;
		AbstractClass const & abstract = trigger;

		// VERIFIES 0x41FFD0
		Check("AITriggerTypeClass::WhatAmI: 0x3B", static_cast<int>(abstract.WhatAmI()) == 0x3B
			&& static_cast<int>(trigger.AITriggerTypeClass::WhatAmI()) == 0x3B);
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
