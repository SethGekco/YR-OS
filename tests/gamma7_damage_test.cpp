// Library Gamma 7 (Ares 0.B): DamageAirThreshold= and
// DamageAirConsiderBridges=, as the library reads and answers them. The
// hook (MapClass::DamageArea's aircraft test) is checked by the code
// review.

#include "w10a_world.h"
#include "fakes.h"

#include "ini/cciniclass.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "types/warheadtypeclass.h"

#include <cstdio>

using namespace W10a;

int main()
{
	static World world;
	world.Reset();
	WarheadTypeClass & flak = *new WarheadTypeClass("G7DAFLAK");   // kept
	WarheadTypeClass & mine = *new WarheadTypeClass("G7DAMINE");   // kept
	WarheadTypeClass & plain = *new WarheadTypeClass("G7DAPLAIN"); // kept
	CCINIClass rules;
	rules.WriteString("G7DAFLAK", "DamageAirThreshold", "-1");
	rules.WriteString("G7DAMINE", "DamageAirThreshold", "9999");
	auto const read = [&]() {
		for (WarheadTypeClass * warhead : {&flak, &mine, &plain}) {
			Library::Read_Warhead_Type(warhead, &rules);
		}
		Library::Read_General(&rules);
	};

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	read();
	Check("gamma6: on the ground: no aircraft", !Library::Gamma7::Damages_Air(&flak, 0, false, 416));
	Check("gamma6: above it: aircraft", Library::Gamma7::Damages_Air(&mine, 5, false, 416));

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	read();
	Check("gamma7: -1: on the ground too", Library::Gamma7::Damages_Air(&flak, 0, false, 416));
	Check("gamma7: 9999: never", !Library::Gamma7::Damages_Air(&mine, 2000, false, 416));
	Check("gamma7: the default: above the ground", Library::Gamma7::Damages_Air(&plain, 1, false, 416)
		&& !Library::Gamma7::Damages_Air(&plain, 0, false, 416));
	Check("gamma7: a bridge counts as high up", Library::Gamma7::Damages_Air(&plain, 416, true, 416));
	rules.WriteString("General", "DamageAirConsiderBridges", "yes");
	Library::Read_General(&rules);
	Check("gamma7: DamageAirConsiderBridges=yes: the deck is the ground",
		!Library::Gamma7::Damages_Air(&plain, 416, true, 416) && Library::Gamma7::Damages_Air(&plain, 420, true, 416));
	Check("gamma7: off a bridge as before", Library::Gamma7::Damages_Air(&plain, 416, false, 416));

	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
