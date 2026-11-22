// VERIFIES 0x6B0490
// VERIFIES 0x6B1A70
// VERIFIES 0x6B8B30
//
// Wave 22u, fork B2: SlaveManagerClass::All_Slaves_Guard (from the last
// node to the first, each node that is not Dead and has a slave sends it
// to guard, slot 244), the cell offset's Magnitude (the square root of
// X^2 + Y^2 by the game's table root, truncated: the root itself from
// Math::sqrt, pinned by its own tests; 1,1 gives 1 and -7,1 gives 7) and ScenarioFlags::Write (the thirteen
// [SpecialFlags] keys as booleans, each from its bit). Expected values by
// hand from the disassembly; the slaves count their Guard calls and the
// order they came in.
#include "w10a_world.h"

#include "ini/iniclass.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"
#include "spawn/slavemanagerclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

using namespace W10a;

namespace {

// Check and failures are W10a's.
std::vector<int> Order;

class CountingSlave : public FakeInfantry
{
public:
	explicit CountingSlave(int id) : Id(id) {}
	void Guard() override
	{
		++Guards;
		Order.push_back(Id);
	}
	int Id;
	int Guards = 0;
};

void TestGuard()
{
	SlaveManagerClass manager{};
	CountingSlave a(1);
	CountingSlave b(2);
	CountingSlave c(3);
	SlaveControl n0{};
	SlaveControl n1{};
	SlaveControl n2{};
	SlaveControl n3{};
	SlaveControl * nodes[4] = {&n0, &n1, &n2, &n3};
	LentNodes lent(manager.SlaveNodes);
	manager.SlaveNodes.Items = nodes;
	manager.SlaveNodes.Count = 4;
	n0.Slave = &a;
	n0.State = SlaveControl::Harvesting;
	n1.Slave = &b;
	n1.State = SlaveControl::Dead;
	n2.Slave = nullptr;
	n3.Slave = &c;
	manager.All_Slaves_Guard();
	Check("guard: the living slaves, the last first", a.Guards == 1 && b.Guards == 0 && c.Guards == 1
		&& Order == std::vector<int>{3, 1});
	manager.SlaveNodes.Count = 0;
	manager.All_Slaves_Guard();
	Check("guard: no nodes, nothing", Order.size() == 2);
	n0 = n1 = n2 = n3 = SlaveControl{};
}

// The root as the game's table square root gives it (Math::sqrt, pinned
// by its own tests), truncated toward zero.
int Expected(int x, int y)
{
	double const root = Math::sqrt(static_cast<double>(x * x + y * y));
	return static_cast<int>(root);
}

void TestMagnitude()
{
	Check("magnitude: 3, 4", Magnitude(CellStruct{3, 4}) == Expected(3, 4) && Expected(3, 4) >= 4);
	Check("magnitude: -7, 1", Magnitude(CellStruct{-7, 1}) == Expected(-7, 1) && Expected(-7, 1) == 7);
	Check("magnitude: 0, 0", Magnitude(CellStruct{0, 0}) == 0);
	Check("magnitude: 1, 1", Magnitude(CellStruct{1, 1}) == 1);
	Check("magnitude: 300, -400", Magnitude(CellStruct{300, -400}) == Expected(300, -400));
	Check("magnitude: -32768, 0", Magnitude(CellStruct{-32768, 0}) == Expected(-32768, 0));
}

void TestWrite()
{
	INIClass ini;
	unsigned const flags = 0x40u | 0x4000u | 0x100u | 0x400u | 0x1000u | 0x20000u | 0x40000u;
	ScenarioFlags::Write(flags, ini);
	struct Key
	{
		char const * Name;
		bool Expected;
	};
	Key const keys[] = {{"TiberiumGrows", true}, {"TiberiumSpreads", false}, {"TiberiumExplosive", true},
		{"DestroyableBridges", false}, {"MCVDeploy", true}, {"InitialVeteran", false}, {"FixedAlliance", true},
		{"HarvesterImmune", false}, {"FogOfWar", true}, {"Inert", false}, {"IonStorms", true},
		{"Meteorites", false}, {"Visceroids", true}};
	bool all = true;
	for (Key const & key : keys) {
		// Read back with the opposite default: the key must be there.
		all = all && ini.ReadBool("SpecialFlags", key.Name, !key.Expected) == key.Expected;
	}
	Check("write: each key from its bit", all);
	Check("write: thirteen keys", ini.GetKeyCount("SpecialFlags") == 13);
}

} // namespace

int main()
{
	World world;
	world.Reset();
	TestGuard();
	TestMagnitude();
	TestWrite();
	if (failures == 0) {
		std::printf("w22u_b2_slaveflags: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
