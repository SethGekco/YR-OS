// Library Gamma 7 (Ares 0.9, Type 2): an open-topped Gunner= vehicle's
// passenger whose temporal device is lent to the vehicle does not fire
// its own. The hook (TechnoClass::GetFireError, the open-topped tests) is
// checked by the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "library/gamma7.h"
#include "library/library.h"
#include "temporal/temporalclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>

using namespace W10a;

int main()
{
	static World world;
	world.Reset();
	WarheadTypeClass & erase = *new WarheadTypeClass("G7TPERASE"); // kept
	erase.Temporal = true;
	WarheadTypeClass & plain = *new WarheadTypeClass("G7TPPLAIN"); // kept
	WeaponTypeClass & chrono = *WeaponTypeClass::FindOrAllocate("G7TPCHRONO");
	chrono.Warhead = &erase;
	WeaponTypeClass & rifle = *WeaponTypeClass::FindOrAllocate("G7TPRIFLE");
	rifle.Warhead = &plain;
	FakeInfantry legionnaire;
	legionnaire.TemporalImUsing = nullptr; // lent to the vehicle

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Check("gamma6: gamemd fires", !Library::Gamma7::Temporal_Lent(&legionnaire, &chrono));

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Check("gamma7: no fire while lent", Library::Gamma7::Temporal_Lent(&legionnaire, &chrono));
	Check("gamma7: another weapon fires", !Library::Gamma7::Temporal_Lent(&legionnaire, &rifle));

	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
