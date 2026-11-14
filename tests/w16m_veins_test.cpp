// The veins rebuilt from their centres at a scenario's start (wave 16b,
// middle range). Expected values by hand from the disassembly; the
// pictures the centres grow again are asked of CellClass::GrowVeins
// (0x485AF0, verified in w10l_cell_test) run on a cleared copy of the map
// with a twin of the scenario's generator. The overlay types are set up
// as in w10l_cell_test.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "overlay/overlayclass.h"
#include "overlaytype/overlaytypeclass.h"

#include <cstdio>
#include <vector>

using namespace W10a;

namespace {

// Check and failures are w10a_world.h's.
World * worldPointer = nullptr;
#define world (*worldPointer)

struct Snapshot
{
	std::vector<int> Types;
	std::vector<int> Frames;
};

Snapshot Take()
{
	Snapshot snapshot;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			snapshot.Types.push_back(world.At(x, y).OverlayTypeIndex);
			snapshot.Frames.push_back(world.At(x, y).OverlayData);
		}
	}
	return snapshot;
}

void Put(int x, int y, int type, int frame)
{
	world.At(x, y).OverlayTypeIndex = type;
	world.At(x, y).OverlayData = static_cast<unsigned char>(frame);
}

// VERIFIES 0x5FDDF0
void TestRebuild()
{
	world.Reset();
	World::Forget();
	// On the cells the map's iterator visits (w10a_world.h: x + y from 5
	// to 26, x and y less than 4 apart): a centre at (5, 5) with an edge
	// beside it, a lone edge, a centre on water (cannot grow), a centre of
	// the other veins type (0x7F, not looked at) and an ore overlay.
	Put(5, 5, 0x7E, 0x31);
	Put(5, 4, 0x7E, 0x0C);
	Put(10, 10, 0x7E, 0x05);
	Put(9, 7, 0x7E, 0x30);
	world.At(9, 7).Land = LandType::Water;
	Put(7, 9, 0x7F, 0x30);
	Put(6, 8, 0x10, 0x07);
	Randomizer const twin = world.Scenario.Random;
	OverlayClass::Rebuild_Veins();
	Snapshot const got = Take();
	Randomizer gotRandom = world.Scenario.Random;

	// The same map with the veins of 0x7E cleared, the one centre that
	// can grow grown again with the same numbers.
	world.Reset();
	World::Forget();
	world.At(9, 7).Land = LandType::Water;
	Put(7, 9, 0x7F, 0x30);
	Put(6, 8, 0x10, 0x07);
	world.Scenario.Random = twin;
	world.At(5, 5).GrowVeins();
	Snapshot const expected = Take();

	Check("veins: the map as the centre's growth alone leaves it",
		got.Types == expected.Types && got.Frames == expected.Frames);
	auto At = [](Snapshot const &, int x, int y) { return y * World::Side + x; };
	int const centre = At(got, 5, 5);
	Check("veins: the centre grown again", got.Types[centre] == 0x7E && got.Frames[centre] >= 0x30 && got.Frames[centre] <= 0x32);
	Check("veins: a lone edge cleared", got.Types[At(got, 10, 10)] == -1 && got.Frames[At(got, 10, 10)] == 0);
	Check("veins: a centre on water cleared, not grown", got.Types[At(got, 9, 7)] == -1 && got.Frames[At(got, 9, 7)] == 0);
	Check("veins: the other veins type and ore untouched", got.Types[At(got, 7, 9)] == 0x7F && got.Frames[At(got, 7, 9)] == 0x30
		&& got.Types[At(got, 6, 8)] == 0x10 && got.Frames[At(got, 6, 8)] == 0x07);
	Check("veins: the edge beside the centre drawn again", got.Types[At(got, 5, 4)] == 0x7E);
	Check("veins: the generator as far as the growth", gotRandom.Random() == world.Scenario.Random.Random());

	// Nothing to rebuild: the generator is not touched.
	world.Reset();
	World::Forget();
	Put(10, 10, 0x7E, 0x2F);
	Randomizer const before = world.Scenario.Random;
	OverlayClass::Rebuild_Veins();
	Randomizer copy = before;
	Check("veins: edges only, all cleared, no numbers drawn", world.At(10, 10).OverlayTypeIndex == -1
		&& world.Scenario.Random.Random() == copy.Random());
}

// Two centres: the last found (the iterator's order) grows first.
void TestOrder()
{
	world.Reset();
	World::Forget();
	Put(4, 4, 0x7E, 0x30);
	Put(11, 11, 0x7E, 0x30);
	Randomizer const twin = world.Scenario.Random;
	OverlayClass::Rebuild_Veins();
	Snapshot const got = Take();

	// Which of the two the iterator meets last.
	MapClass & map = MapClass::Instance;
	std::vector<CellClass *> order;
	map.CellIteratorReset();
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) {
		if (cell == &world.At(4, 4) || cell == &world.At(11, 11)) {
			order.push_back(cell);
		}
	}
	world.Reset();
	World::Forget();
	world.Scenario.Random = twin;
	bool const two = order.size() == 2;
	if (two) {
		order[1]->GrowVeins();
		order[0]->GrowVeins();
	}
	Snapshot const expected = Take();
	Check("veins: both centres, the last found first", two && got.Types == expected.Types && got.Frames == expected.Frames);
}

} // namespace

int main()
{
	RulesToTheEnd(); // the type destructors announce themselves to the rules
	static World theWorld;
	worldPointer = &theWorld;
	static OverlayTypeClass overlays[0x80];
	static OverlayTypeClass * overlayItems[0x80];
	for (int i = 0; i < 0x80; ++i) {
		overlays[i].ArrayIndex = i;
		overlays[i].Land = LandType::Clear;
		overlays[i].NoUseTileLandType = true;
		overlayItems[i] = &overlays[i];
	}
	overlays[0x7E].IsVeins = true;
	overlays[0x7F].IsVeins = true;
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, overlayItems, 0x80);
	TestRebuild();
	TestOrder();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
