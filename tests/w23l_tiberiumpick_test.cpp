// VERIFIES 0x4DD2F0
//
// Wave 23b, lower range: a foot's weighted pick of an ore cell
// (FootClass::PickTiberiumCell 0x4DD2F0, which nothing in the executable
// calls). Expected values by hand from the disassembly: the distribution's
// items in their order and weights (the scale 1 / share chopped, the
// product chopped, then truncated), and its total. The number drawn is
// predicted by a copy of the scenario's generator (Randomizer::RandomRanged
// 0x65C7E0, verified elsewhere) asked for 1 .. the hand-made total; each
// case is drawn many times so the order, the weights and the total all
// show. The world and the harvester are as in tests/w13l_slots2_test.cpp
// (every zone reaches every other, no shroud test, ore worth 7 a unit).
#include "w12n_common.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"

#include "house/houseclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "types/tiberiumclass.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

using namespace W12n;

namespace {

struct Harvester : Vehicle
{
	int IsCellOccupied(CellClass *, FacingType, int, CellClass *, bool) const override { return 0; }
};

struct Item
{
	int X;
	int Y;
	unsigned Weight;
};

// The cell the hand-made list gives for the number `pick`.
CellStruct Expected(std::vector<Item> const & items, unsigned pick)
{
	unsigned sum = 0;
	for (Item const & item : items) {
		sum += item.Weight;
		if (sum >= pick) {
			return CellStruct{static_cast<short>(item.X), static_cast<short>(item.Y)};
		}
	}
	return Jumpjet_NoCell;
}

void TestPick()
{
	static World w;
	w.Reset();
	int const oldMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 5; // no shroud test

	static OverlayTypeClass overlays[2];
	for (int i = 0; i < 2; ++i) {
		overlays[i].ArrayIndex = i;
		OverlayTypeClass::Array.AddItem(&overlays[i]);
	}
	overlays[1].Tiberium = true;
	static TiberiumClass ore;
	ore.ArrayIndex = 0;
	ore.Image = &overlays[1];
	ore.NumImages = 1;
	ore.Value = 7;
	TiberiumClass * ores[1] = {&ore};
	TiberiumClass ** const oldOres = TiberiumClass::Array.Items;
	int const oldOreCount = TiberiumClass::Array.Count;
	TiberiumClass::Array.Items = ores;
	TiberiumClass::Array.Count = 1;
	auto const seed = [&](int x, int y, int units) {
		CellClass & cell = w.At(x, y);
		cell.Land = LandType::Tiberium;
		cell.OverlayTypeIndex = 1;
		cell.OverlayData = static_cast<unsigned char>(units - 1);
	};

	auto scenario = std::make_unique<ScenarioClass>();
	ScenarioClass::Instance = scenario.get();
	auto house = std::make_unique<HouseClass>();
	static UnitTypeClass type;
	type.MovementZone = -1;
	Harvester miner;
	miner.Type = &type;
	miner.Owner = house.get();
	Place(miner, Centre(5, 5));
	LentLocomotor lent(miner); // the pick asks its destination
	CellStruct const none = Jumpjet_NoCell;
	auto const same = [](CellStruct const & a, CellStruct const & b) { return a.X == b.X && a.Y == b.Y; };
	auto const pick = [&](int range) {
		CellStruct found{-7, -7};
		CellStruct const * const answer = miner.PickTiberiumCell(&found, range);
		return answer == &found ? found : CellStruct{-9, -9};
	};
	// `rounds` picks, each checked against the list and a copy of the
	// generator; false at the first that differs.
	auto const agrees = [&](int range, std::vector<Item> const & items, unsigned total, int rounds) {
		for (int round = 0; round < rounds; ++round) {
			Randomizer twin = scenario->Random;
			unsigned const drawn = static_cast<unsigned>(twin.RandomRanged(1, static_cast<int>(total)));
			CellStruct const got = pick(range);
			if (!same(got, Expected(items, drawn))) {
				std::printf("  round %d: drew %u, got %d,%d\n", round, drawn, got.X, got.Y);
				return false;
			}
			if (std::memcmp(&twin, &scenario->Random, sizeof(Randomizer)) != 0) {
				std::printf("  round %d: the generator moved differently\n", round);
				return false;
			}
		}
		return true;
	};

	// Nothing: the no-cell answer, nothing drawn.
	house->CountResourceGatherers = 2;
	Randomizer before = scenario->Random;
	CellStruct got = pick(4);
	Check("no ore: the no-cell answer, nothing drawn", same(got, none)
		&& std::memcmp(&before, &scenario->Random, sizeof(Randomizer)) == 0);

	// The foot's own cell of ore: that cell, nothing drawn.
	seed(5, 5, 1);
	got = pick(4);
	Check("own cell: that cell", same(got, CellStruct{5, 5})
		&& std::memcmp(&before, &scenario->Random, sizeof(Randomizer)) == 0);
	w.Reset();

	// Two gatherers, range 3 (rings 1 and 2).
	// Ring 1: share 3 / 2 = 1, scale 1. i = -1: the top row's (4, 4) (7)
	// and the left column's (4, 4) again (7). i = 0: the top row's (5, 4)
	// continues the run of (4, 4), passed over; the right column's (6, 5)
	// (21).
	// Ring 2: share 6 / 2 = 3, scale 1/3 chopped (0x3FD5555555555555).
	// i = 0: the bottom row's (5, 7): 7 x 1/3 = 2.33, 2; the right
	// column's (7, 5): 63 x 1/3 is just below 21 once chopped, 20.
	seed(4, 4, 1);
	seed(5, 4, 2);
	seed(6, 5, 3);
	seed(5, 7, 1);
	seed(7, 5, 9);
	std::vector<Item> const first = {{4, 4, 7}, {4, 4, 7}, {6, 5, 21}, {5, 7, 2}, {7, 5, 20}};
	Check("two gatherers: the list, its weights and total 57", agrees(3, first, 57, 200));

	// Range 2: ring 1 only (total 35).
	std::vector<Item> const ringOne = {{4, 4, 7}, {4, 4, 7}, {6, 5, 21}};
	Check("range 2: ring 1 only", agrees(2, ringOne, 35, 100));
	// Range 1: no ring at all.
	before = scenario->Random;
	got = pick(1);
	Check("range 1: nothing", same(got, none) && std::memcmp(&before, &scenario->Random, sizeof(Randomizer)) == 0);

	// The generator disabled: the minimum (1), the first item.
	scenario->Random.Disabled = true;
	got = pick(3);
	Check("disabled generator: the first item", same(got, CellStruct{4, 4}));
	scenario->Random.Disabled = false;

	// No gatherers counted (taken as 1), range 4: ring 3 only has ore.
	// Share 9, scale 1/9 chopped. The top row's (5, 2): 7 / 9 below 1,
	// weight 1; the bottom row's (5, 8): 63 x 1/9 just below 7 chopped, 6.
	w.Reset();
	house->CountResourceGatherers = 0;
	seed(5, 2, 1);
	seed(5, 8, 9);
	std::vector<Item> const third = {{5, 2, 1}, {5, 8, 6}};
	Check("no gatherers: ring 3, weights 1 and 6", agrees(4, third, 7, 100));

	// A run along a column: (3, 4), (3, 5), (3, 6) and (3, 7) on the left
	// column of ring 2 (i = -1 .. 2) give only (3, 4). (3, 7) is also the
	// bottom row's corner at i = -2, which comes first. Three gatherers:
	// share 6 / 3 = 2, scale 0.5: 21 x 0.5 = 10.5, 10.
	w.Reset();
	house->CountResourceGatherers = 3;
	seed(3, 4, 3);
	seed(3, 5, 3);
	seed(3, 6, 3);
	seed(3, 7, 3);
	std::vector<Item> const run = {{3, 7, 10}, {3, 4, 10}};
	Check("a run: its first cell only, the corner first", agrees(3, run, 20, 100));

	w.Reset();
	miner.Type = nullptr;
	miner.Owner = nullptr;
	ScenarioClass::Instance = nullptr;
	OverlayTypeClass::Array.Clear();
	TiberiumClass::Array.Items = oldOres;
	TiberiumClass::Array.Count = oldOreCount;
	SessionClass::Instance.GameMode = oldMode;
	house.release(); // its destructor announces to arrays not set up here
}

} // namespace

int main()
{
	RulesToTheEnd();
	TestPick();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w23l_tiberiumpick: all passed\n");
	return 0;
}
