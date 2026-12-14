// Library Gamma 7 (Ares 0.A): CanPassiveAquire.Guard= and
// CanPassiveAquire.Cloak=, as the library reads and answers them. The
// hook (TechnoClass::CanPassiveAcquireTargets) is checked by the code
// review.

#include "w10a_world.h"
#include "fakes.h"

#include "house/houseclass.h"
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
	HouseClass & human = *new HouseClass; // kept
	human.IsHumanPlayer = true;
	HouseClass & computer = *new HouseClass; // kept
	computer.IsHumanPlayer = false;
	UnitTypeClass & sniper = *new UnitTypeClass("G7PASNIPER"); // kept
	UnitTypeClass & stealth = *new UnitTypeClass("G7PASTEALTH"); // kept
	UnitTypeClass & plain = *new UnitTypeClass("G7PAPLAIN");   // kept
	CCINIClass rules;
	rules.WriteString("G7PASNIPER", "CanPassiveAquire.Guard", "no");
	rules.WriteString("G7PASTEALTH", "CanPassiveAquire.Cloak", "no");
	auto const read = [&]() {
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&sniper, &stealth, &plain}) {
			Library::Read_Techno_Type(type, &rules);
		}
	};
	FakeUnit a;
	a.Type = &sniper;
	a.Owner = &human;
	a.CurrentMission = Mission::Guard;
	FakeUnit b;
	b.Type = &stealth;
	b.Owner = &human;
	b.CurrentMission = Mission::Guard;
	FakeUnit c;
	c.Type = &plain;
	c.Owner = &human;
	c.CurrentMission = Mission::Guard;

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	read();
	Check("gamma6: no hold", !Library::Gamma7::Holds_Fire(&a));

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	read();
	Check("gamma7: Guard=no holds fire in guard", Library::Gamma7::Holds_Fire(&a));
	a.CurrentMission = Mission::Area_Guard;
	Check("gamma7: not in area guard", !Library::Gamma7::Holds_Fire(&a));
	a.CurrentMission = Mission::Guard;
	a.Owner = &computer;
	Check("gamma7: not for the computer", !Library::Gamma7::Holds_Fire(&a));
	Check("gamma7: Cloak=no, not cloakable: fires", !Library::Gamma7::Holds_Fire(&b));
	b.Cloakable = true;
	Check("gamma7: Cloak=no, a crate's cloak: holds", Library::Gamma7::Holds_Fire(&b));
	b.Cloakable = false;
	stealth.Cloakable = true;
	Check("gamma7: Cloak=no, Cloakable=yes: holds", Library::Gamma7::Holds_Fire(&b));
	Check("gamma7: no keys", !Library::Gamma7::Holds_Fire(&c));

	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
