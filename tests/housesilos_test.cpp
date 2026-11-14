// VERIFIES 0x4F9970 (HouseClass::UpdateAllSilos). Expected values worked
// out by hand from the disassembly: the fill level is the fraction times 5
// plus one half, truncated.
#include "fakes.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"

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
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	HouseClass house;
	BuildingTypeClass siloType;
	siloType.SiloDamage = true;
	BuildingTypeClass plainType;
	FakeBuilding silo;
	silo.Type = &siloType;
	silo.InLimbo = false;
	silo.IsOnMap = true;
	FakeBuilding limboSilo;
	limboSilo.Type = &siloType;
	FakeBuilding plain;
	plain.Type = &plainType;
	plain.InLimbo = false;
	plain.IsOnMap = true;
	house.Buildings.AddItem(&silo);
	house.Buildings.AddItem(&limboSilo);
	house.Buildings.AddItem(&plain);
	house.Buildings.AddItem(nullptr);
	house.TotalStorage = 2000;
	house.OwnedTiberium.Tiberiums[0] = 1000.0f; // level 3 (2.5 + 0.5)

	house.UpdateAllSilos(500, 2000); // level 1 before (1.25 + 0.5)
	Check("a changed level redraws the silos on the map", silo.Marks == 1 && silo.LastMark == MarkType::Change && silo.NeedsRedraw);
	Check("not one in limbo, not other buildings", limboSilo.Marks == 0 && plain.Marks == 0);
	house.UpdateAllSilos(1000, 2000);
	Check("the same level: nothing", silo.Marks == 1);
	house.UpdateAllSilos(1999, 2000); // 4.9975 + 0.5 -> 5
	Check("a higher level before: redrawn", silo.Marks == 2);
	house.UpdateAllSilos(0, 0); // level 0 before
	Check("no previous capacity counts as level 0", silo.Marks == 3);
	house.TotalStorage = 0;
	house.UpdateAllSilos(0, 0);
	Check("no capacity either side: nothing", silo.Marks == 3);
	house.UpdateAllSilos(1000, 2000);
	Check("level 3 before, 0 now: redrawn", silo.Marks == 4);

	house.Buildings.Clear();
	Retire(silo); // the destructor is real (tests/fakes.h)
	Retire(plain);
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
