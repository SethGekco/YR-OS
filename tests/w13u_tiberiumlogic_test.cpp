// TiberiumClass's whole-list set-up and tear-down of the spreading and
// growing bookkeeping (wave 13b, upper range). Expected values by hand
// from the pseudocode of 0x722240, 0x722390, 0x722D00 and 0x722E50: for
// every ore type the old blocks are emptied and freed and the pointers
// nulled; the set-up then makes a queue (Count 0, Capacity
// SurfaceDataCount(), LMost null, RMost -1), a node block and the cell
// bytes, and rebuilds the queue from the map. The cells each ore queues
// are counted from the map's own iterator in the test.
// VERIFIES 0x722240
// VERIFIES 0x722390
// VERIFIES 0x722D00
// VERIFIES 0x722E50
#include "cell/cellclass.h"
#include "game/globals.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/priorityqueue.h"
#include "scenario/scenarioclass.h"
#include "types/tiberiumclass.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

bool Freed(TiberiumLogic const & logic)
{
	return logic.Count == 0 && logic.Queue == nullptr && logic.Nodes == nullptr
		&& logic.CellIndexesWithTiberium == nullptr;
}

// A freshly built queue holding `count` nodes, all key 0, in the node
// block's order.
bool Built(TiberiumLogic const & logic, int count)
{
	PriorityQueueClass const * const queue = logic.Queue;
	if (queue == nullptr || logic.Nodes == nullptr || logic.CellIndexesWithTiberium == nullptr) {
		return false;
	}
	if (logic.Count != count || queue->Count != count || queue->Capacity != SurfaceDataCount()) {
		return false;
	}
	for (int i = 0; i < count; ++i) {
		if (queue->Nodes[i + 1] != &logic.Nodes[i] || logic.Nodes[i].Key != 0.0f) {
			return false;
		}
	}
	// Slot 0 and the slots past Count were nulled by the set-up.
	for (int i = count + 1; i <= queue->Capacity; ++i) {
		if (queue->Nodes[i] != nullptr) {
			return false;
		}
	}
	if (queue->Nodes[0] != nullptr) {
		return false;
	}
	// LMost the highest node handed in; RMost started at -1, so the lowest.
	if (count > 0) {
		return queue->LMost == &logic.Nodes[count - 1] && queue->RMost == &logic.Nodes[0];
	}
	return queue->LMost == nullptr
		&& reinterpret_cast<std::uintptr_t>(queue->RMost) == ~std::uintptr_t{0};
}

int BytesSet(TiberiumLogic const & logic)
{
	int set = 0;
	for (int i = 0; i < SurfaceDataCount(); ++i) {
		set += logic.CellIndexesWithTiberium[i] ? 1 : 0;
	}
	return set;
}

} // namespace

int main()
{
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	MapClass & map = MapClass::Instance;

	// A map 4 wide and 4 high (SurfaceDataCount 64), cells for every
	// position the iterator reaches.
	std::vector<CellClass *> cells(0x40000, nullptr);
	std::vector<CellClass> storage(16 * 16);
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			CellClass & cell = storage[static_cast<std::size_t>(y * 16 + x)];
			cell.MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
			cells[static_cast<std::size_t>(y * 0x200 + x)] = &cell;
		}
	}
	map.Cells.Items = cells.data();
	map.Cells.Capacity = static_cast<int>(cells.size());
	map.MapRect = RectangleStruct{0, 0, 4, 4};
	CheckIs("the map's cell bytes", SurfaceDataCount(), 64);

	int const base = OverlayTypeClass::Array.Count;
	// Made and kept (never destroyed): a type's destructor announces itself
	// to RulesClass::Instance, which this test has none of.
	OverlayTypeClass & oreType = *new OverlayTypeClass;
	OverlayTypeClass & gemType = *new OverlayTypeClass;
	oreType.ArrayIndex = base;
	gemType.ArrayIndex = base + 1;
	oreType.Tiberium = true;
	gemType.Tiberium = true;
	OverlayTypeClass::Array.AddItem(&oreType);
	OverlayTypeClass::Array.AddItem(&gemType);
	TiberiumClass & ore = *new TiberiumClass;
	TiberiumClass & gems = *new TiberiumClass;
	ore.ArrayIndex = 0;
	ore.Image = &oreType;
	ore.NumImages = 1;
	ore.NumFrames = 12;
	ore.SpreadPercentage = 0.5;
	ore.GrowthPercentage = 0.5;
	gems.ArrayIndex = 1;
	gems.Image = &gemType;
	gems.NumImages = 1;
	gems.NumFrames = 12;
	gems.SpreadPercentage = 0.5;
	gems.GrowthPercentage = 0.5;
	static TiberiumClass * list[2] = {&ore, &gems};
	TiberiumClass::Array.Items = list;
	TiberiumClass::Array.Count = 2;
	scenario.SpecialFlags = static_cast<unsigned>(ScenarioFlag::TiberiumSpreads);
	scenario.TiberiumGrowthEnabled = true;

	auto Put = [&storage](int x, int y, int overlay, int amount) -> CellClass & {
		CellClass & cell = storage[static_cast<std::size_t>(y * 16 + x)];
		cell.OverlayTypeIndex = overlay;
		cell.OverlayData = static_cast<unsigned char>(amount);
		return cell;
	};
	// Ore on (3, 3), (4, 2) and (5, 5); ore on a slope on (4, 4); full ore
	// (OverlayData 11 = NumFrames - 1, cannot grow) on (5, 4); gems on
	// (2, 4).
	Put(3, 3, base, 3);
	Put(4, 2, base, 3);
	Put(5, 5, base, 3);
	Put(4, 4, base, 3).SlopeIndex = 2;
	Put(5, 4, base, 11);
	Put(2, 4, base + 1, 3);

	// What each ore's rebuild queues, counted from the map's iterator.
	int oreSpread = 0, oreGrow = 0, gemSpread = 0, gemGrow = 0;
	map.CellIteratorReset();
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) {
		int const index = cell->GetContainedTiberiumIndex();
		if (index == 0) {
			oreSpread += cell->CanTiberiumSpread() ? 1 : 0;
			oreGrow += cell->CanTiberiumGrow() ? 1 : 0;
		} else if (index == 1) {
			gemSpread += cell->CanTiberiumSpread() ? 1 : 0;
			gemGrow += cell->CanTiberiumGrow() ? 1 : 0;
		}
	}
	// By hand: the slope spreads and grows nothing; the full cell spreads
	// but does not grow.
	CheckIs("ore cells that spread", oreSpread, 4);
	CheckIs("ore cells that grow", oreGrow, 3);
	CheckIs("gem cells that spread", gemSpread, 1);
	CheckIs("gem cells that grow", gemGrow, 1);

	// Spreading: built from nothing.
	TiberiumClass::InitAllSpreadLogic();
	Check("spread init: ore built", Built(ore.SpreadLogic, oreSpread));
	Check("spread init: gems built", Built(gems.SpreadLogic, gemSpread));
	CheckIs("spread init: ore's bytes", BytesSet(ore.SpreadLogic), oreSpread);
	CheckIs("spread init: gems' bytes", BytesSet(gems.SpreadLogic), gemSpread);
	Check("spread init: growth untouched", Freed(ore.GrowthLogic) && Freed(gems.GrowthLogic));
	// Built again over the old blocks: the old ones are freed first and the
	// count starts again from zero.
	ore.SpreadLogic.Count = 30;
	TiberiumClass::InitAllSpreadLogic();
	Check("spread init again: ore built afresh", Built(ore.SpreadLogic, oreSpread));

	// Growing: the same, on GrowthLogic.
	TiberiumClass::InitAllGrowthLogic();
	Check("growth init: ore built", Built(ore.GrowthLogic, oreGrow));
	Check("growth init: gems built", Built(gems.GrowthLogic, gemGrow));
	CheckIs("growth init: ore's bytes", BytesSet(ore.GrowthLogic), oreGrow);
	Check("growth init: spreading kept", Built(ore.SpreadLogic, oreSpread));

	// Freeing: everything nulled and zeroed; the other logic kept.
	TiberiumClass::FreeAllSpreadLogic();
	Check("spread free: ore", Freed(ore.SpreadLogic));
	Check("spread free: gems", Freed(gems.SpreadLogic));
	Check("spread free: growth kept", Built(ore.GrowthLogic, oreGrow) && Built(gems.GrowthLogic, gemGrow));
	// A second free finds nothing and changes nothing but the count.
	ore.SpreadLogic.Count = 5;
	TiberiumClass::FreeAllSpreadLogic();
	Check("spread free again: the count zeroed", Freed(ore.SpreadLogic));
	TiberiumClass::FreeAllGrowthLogic();
	Check("growth free: ore", Freed(ore.GrowthLogic));
	Check("growth free: gems", Freed(gems.GrowthLogic));

	// An empty list: nothing happens.
	TiberiumClass::Array.Count = 0;
	TiberiumClass::InitAllSpreadLogic();
	TiberiumClass::InitAllGrowthLogic();
	Check("no ores: nothing built", Freed(ore.SpreadLogic) && Freed(ore.GrowthLogic));
	TiberiumClass::Array.Count = 2;

	while (OverlayTypeClass::Array.Count > base) {
		OverlayTypeClass::Array.RemoveItem(OverlayTypeClass::Array.Count - 1);
	}
	TiberiumClass::Array.Items = nullptr;
	TiberiumClass::Array.Count = 0;
	map.Cells.Items = nullptr;
	map.Cells.Capacity = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
