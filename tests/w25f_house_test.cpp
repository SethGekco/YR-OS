// The guards of house/houseclass.cpp and object/objectclass.cpp that wave
// 25a's fixes pass put under Fixes::Enabled, run in both builds: the
// default build does what the executable does, the fixed build what the
// FIX comment says. Fire_Sale walks the list to the count it read before
// the first sale (FIX HouseFireSaleLiveCount stops at the live count); a
// null anger node is read through null in the executable, so that case
// runs only under Fixes (FIX HouseAngerNullNode); IsCrushable asks the
// crusher's owner unchecked (FIX CrushableNullOwner runs only under
// Fixes). Expected values worked out by hand from the pseudocode and the
// disassembly (0x5013A0, 0x504790, 0x5F6D1A).
// VERIFIES 0x5013A0
// VERIFIES 0x504790
// VERIFIES 0x5F6CD0
#include "fakes.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <memory>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A building whose sale takes it out of its house's list at once (as a
// sale that finishes in the same frame would), shortening the list under
// Fire_Sale's walk.
struct LeavingBuilding : FakeBuilding
{
	void Sell(int control) override
	{
		++Sells;
		LastControl = control;
		if (House != nullptr) {
			int const index = House->Buildings.FindItemIndex(this);
			if (index != -1) {
				House->Buildings.RemoveItem(index);
			}
		}
	}
	HouseClass * House = nullptr;
	int Sells = 0;
	int LastControl = -1;
};

void TestFireSaleCount()
{
	auto house = std::make_unique<HouseClass>();
	BuildingTypeClass type;
	LeavingBuilding first;
	LeavingBuilding second;
	for (LeavingBuilding * one : {&first, &second}) {
		one->Type = &type;
		one->InLimbo = false;
		one->Health = 10;
		one->House = house.get();
		house->Buildings.AddItem(one);
	}
	house->OwnedBuildings = 2;
	Check("fire sale: S_OK", house->Fire_Sale() == 0);
	// The first sale leaves {second, second}, count 1: the executable's
	// walk reads the word past the new end (the removal left the second
	// there) and sells it; the fix stops at the live count.
	Check("fire sale: the first sold", first.Sells == 1 && first.LastControl == 1);
	if constexpr (Fixes::Enabled) {
		Check("fire sale: the walk stops at the live count (FIX HouseFireSaleLiveCount)", second.Sells == 0
			&& house->Buildings.Count == 1);
	} else {
		Check("fire sale: the stale word past the new end sold too", second.Sells == 1
			&& house->Buildings.Count == 0);
	}
	house->Buildings.Clear();
	for (LeavingBuilding * one : {&first, &second}) {
		one->House = nullptr;
		Retire(*one); // the destructor is real (tests/fakes.h)
	}
}

void TestAngerNullNode()
{
	HouseClass a;
	HouseClass b;
	a.ArrayIndex = 0;
	b.ArrayIndex = 1;
	a.Allies = 0;
	AngerStruct nodes[2] = {{&b, 5}, {nullptr, 9}};
	a.AngerNodes.Items = nodes;
	a.AngerNodes.Count = 2;
	if constexpr (Fixes::Enabled) {
		// The angriest node has no house: the executable reads its
		// Defeated through null (a fault); the fix takes it as the
		// angriest, not defeated, and so no enemy.
		a.UpdateAngerNodes(0, nullptr);
		Check("anger: a null node counts as not defeated (FIX HouseAngerNullNode)", a.EnemyHouseIndex == -1);
	}
	// A null node that is not the angriest is never read: both builds.
	nodes[1].AngerLevel = 1;
	a.UpdateAngerNodes(0, nullptr);
	Check("anger: a null node below the best is not read", a.EnemyHouseIndex == 1);
	a.AngerNodes.Items = nullptr;
	a.AngerNodes.Count = 0;
}

void TestCrushNullOwner()
{
	HouseClass victimHouse;
	victimHouse.ArrayIndex = 1;
	UnitTypeClass crusherType;
	UnitTypeClass victimType;
	crusherType.OmniCrusher = true;
	FakeTechno crusher(AbstractType::Unit);
	crusher.TypePtr = &crusherType;
	crusher.Owner = nullptr;
	FakeTechno victim(AbstractType::Infantry);
	victim.Owner = &victimHouse;
	victim.TypePtr = &victimType;
	victim.AbstractFlags = static_cast<unsigned char>(AbstractFlag::Techno) | static_cast<unsigned char>(AbstractFlag::Object);
	victim.IronCurtainTimer.TimeLeft = 0;
	if constexpr (Fixes::Enabled) {
		// The executable asks the crusher's null owner whether it is
		// allied with the owned victim (a read through null); the fix
		// takes no owner as not allied.
		Check("crush: an omni crusher without an owner crushes (FIX CrushableNullOwner)", victim.IsCrushable(&crusher));
	}
	// With an owner both builds ask it.
	HouseClass crusherHouse;
	crusherHouse.ArrayIndex = 0;
	crusherHouse.Allies = 1u << 1;
	crusher.Owner = &crusherHouse;
	Check("crush: an ally's omni crusher spares it", !victim.IsCrushable(&crusher));
	crusherHouse.Allies = 0;
	Check("crush: an enemy's omni crusher crushes", victim.IsCrushable(&crusher));
}

} // namespace

int main()
{
	RulesToTheEnd();
	TestFireSaleCount();
	TestAngerNullNode();
	TestCrushNullOwner();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
