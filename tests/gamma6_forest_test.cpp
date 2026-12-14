// Library Gamma 6 (Ares 0.8): forest fires. A Sparky=yes, Wood=yes
// warhead's hit with damage sets an [TerrainType] IsFlammable=yes tree
// alight; a burning tree, one frame in a hundred, gives each tree of the
// eight cells around [General] TreeFlammability= chance to catch. The
// hooks (TerrainClass::ReceiveDamage; the main loop after the logic) are
// checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "cell/cellclass.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/randomizer.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"
#include "types/warheadtypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

void TestAlight()
{
	TerrainTypeClass & pine = *new TerrainTypeClass("G6PINE"); // kept
	TerrainTypeClass & rock = *new TerrainTypeClass("G6STUMP"); // kept
	pine.IsFlammable = true;
	WarheadTypeClass & napalm = *new WarheadTypeClass("G6NAPALMWH"); // kept
	WarheadTypeClass & sparks = *new WarheadTypeClass("G6SPARKSWH"); // kept
	napalm.Sparky = true;
	napalm.Wood = true;
	sparks.Sparky = true;
	TerrainClass tree;
	tree.Type = &pine;
	TerrainClass stump;
	stump.Type = &rock;

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	Check("gamma5: no forest fires", !Library::Gamma6::Sets_Alight(&tree, &napalm, 10));
	Library::Select(Library::Id::Gamma6);
	Check("gamma6: Sparky=, Wood=, damage, IsFlammable=", Library::Gamma6::Sets_Alight(&tree, &napalm, 10));
	Check("gamma6: Sparky= alone, no", !Library::Gamma6::Sets_Alight(&tree, &sparks, 10));
	Check("gamma6: no damage, no", !Library::Gamma6::Sets_Alight(&tree, &napalm, 0));
	Check("gamma6: not IsFlammable=, no", !Library::Gamma6::Sets_Alight(&stump, &napalm, 10));
	Library::Clear();
	tree.Type = nullptr;
	stump.Type = nullptr;
}

void TestSpread(World & world)
{
	RulesClass & rules = *RulesClass::Instance;
	double const saved = rules.TreeFlammability;
	TerrainTypeClass & pine = *new TerrainTypeClass("G6SPREADPINE"); // kept
	TerrainTypeClass & dry = *new TerrainTypeClass("G6DAMPPINE"); // kept
	pine.IsFlammable = true;
	TerrainClass burning;
	TerrainClass next;
	TerrainClass damp;
	TerrainClass alight;
	TerrainClass far;
	burning.Type = &pine;
	next.Type = &pine;
	damp.Type = &dry;
	alight.Type = &pine;
	far.Type = &pine;
	Place(burning, Centre(5, 5));
	Place(next, Centre(6, 5));
	Place(damp, Centre(4, 5));
	Place(alight, Centre(5, 6));
	Place(far, Centre(8, 8));
	burning.IsBurning = true;
	alight.IsBurning = true;
	world.At(5, 5).FirstObject = &burning;
	world.At(6, 5).FirstObject = &next;
	world.At(4, 5).FirstObject = &damp;
	world.At(5, 6).FirstObject = &alight;
	world.At(8, 8).FirstObject = &far;
	Randomizer random(9);
	TerrainClass * caught[Library::Gamma6::Most_Caught];

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	rules.TreeFlammability = 1.0;
	int reached = 0;
	bool only = true;
	for (int frame = 0; frame < 3000; ++frame) {
		int const count = Library::Gamma6::Fire_Spread(&burning, random, caught);
		if (count != 0) {
			++reached;
			only = only && count == 1 && caught[0] == &next;
		}
	}
	Check("gamma6: about one frame in a hundred", reached >= 10 && reached <= 60);
	Check("gamma6: the flammable neighbour not yet alight only", only);
	rules.TreeFlammability = 0.0;
	int none = 0;
	for (int frame = 0; frame < 3000; ++frame) {
		none += Library::Gamma6::Fire_Spread(&burning, random, caught);
	}
	Check("gamma6: TreeFlammability=0, none", none == 0);
	rules.TreeFlammability = 1.0;
	burning.IsBurning = false;
	int cold = 0;
	for (int frame = 0; frame < 3000; ++frame) {
		cold += Library::Gamma6::Fire_Spread(&burning, random, caught);
	}
	Check("gamma6: not burning, none", cold == 0);
	Library::Select(Library::Id::Gamma5);
	burning.IsBurning = true;
	int old = 0;
	for (int frame = 0; frame < 3000; ++frame) {
		old += Library::Gamma6::Fire_Spread(&burning, random, caught);
	}
	Check("gamma5: none", old == 0);
	Library::Clear();
	rules.TreeFlammability = saved;
	for (int x : {4, 5, 6, 8}) {
		world.At(x, 5).FirstObject = nullptr;
	}
	world.At(5, 6).FirstObject = nullptr;
	world.At(8, 8).FirstObject = nullptr;
	burning.IsBurning = false;
	alight.IsBurning = false;
	for (TerrainClass * tree : {&burning, &next, &damp, &alight, &far}) {
		tree->Type = nullptr;
	}
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestAlight();
	TestSpread(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
