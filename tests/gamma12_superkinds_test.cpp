// Library Gamma 12 (Ares 3.0), the eleventh batch: Chronosphere.KillCargo=,
// Deliver.BaseNormal= and the Hunter Seeker harvesters, as the library
// reads and answers them. The hooks (SuperClass's warp, Gamma 2's
// chronoshifted buildings, Gamma 1's deliveries, DisplayClass's adjacency
// test, Gamma 6's release and update) are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma12.h"
#include "library/library.h"
#include "super/superweapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

void TestKinds()
{
	CCINIClass ini;
	ini.WriteString("G12KSPHERE", "Chronosphere.KillCargo", "yes");
	ini.WriteString("G12KDROP", "Deliver.BaseNormal", "no");
	ini.WriteString("G12KDROPN", "Deliver.BaseNormal", "yes");
	SuperWeaponTypeClass & sphere = *new SuperWeaponTypeClass("G12KSPHERE"); // kept
	SuperWeaponTypeClass & drop = *new SuperWeaponTypeClass("G12KDROP");     // kept
	SuperWeaponTypeClass & normal = *new SuperWeaponTypeClass("G12KDROPN");  // kept
	UnitTypeClass & harvester = *new UnitTypeClass("G12KHARV"); // kept
	UnitTypeClass & hunter = *new UnitTypeClass("G12KHUNT");    // kept
	harvester.Harvester = true;
	hunter.Harvester = false;

	auto const read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		for (SuperWeaponTypeClass * type : {&sphere, &drop, &normal}) {
			Library::Read_Super_Weapon_Type(type, &ini);
		}
	};

	FakeBuilding placed;
	FakeBuilding other;

	read(Library::Id::Gamma11);
	Check("gamma11: hunters hunt", !Library::Gamma12::Hunter_Harvests(&harvester));
	Library::Gamma12::Delivery_Begins("G12KDROP");
	Library::Gamma12::Delivered(&placed);
	Library::Gamma12::Delivery_Ends();
	Check("gamma11: base space", Library::Gamma12::Base_Normal(&placed));

	read(Library::Id::Gamma12);
	Check("a harvester harvests", Library::Gamma12::Hunter_Harvests(&harvester)
		&& !Library::Gamma12::Hunter_Harvests(&hunter) && !Library::Gamma12::Hunter_Harvests(nullptr));

	// Deliver.BaseNormal=: no for G12KDROP (the ID in any case), yes given.
	Library::Gamma12::Delivery_Begins("g12kdrop");
	Library::Gamma12::Delivered(&placed);
	Library::Gamma12::Delivery_Ends();
	Check("no base space", !Library::Gamma12::Base_Normal(&placed));
	Library::Gamma12::Delivered(&other);
	Check("after the delivery: not noted", Library::Gamma12::Base_Normal(&other));
	Library::Gamma12::Delivery_Begins("G12KDROPN");
	Library::Gamma12::Delivered(&other);
	Library::Gamma12::Delivery_Ends();
	Check("yes: base space", Library::Gamma12::Base_Normal(&other));
	Library::Gamma12::Forget_Delivered(&placed);
	Check("destroyed: forgotten", Library::Gamma12::Base_Normal(&placed));

	// Chronosphere.KillCargo= (the kill itself is gamemd's KillPassengers
	// and KillOccupants): without a warp nothing is asked.
	Library::Gamma12::Kill_Cargo(nullptr, &placed);

	Library::Clear();
	Check("cleared", !Library::Gamma12::Hunter_Harvests(&harvester));
}

} // namespace

int main()
{
	TestKinds();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
