// Wave 27, batch 21: one ore type's set-up of its spreading and growing
// bookkeeping (InitSpreadLogic 0x722770, InitGrowthLogic 0x723260: the
// same code on +0xF0 and +0x10C), called on its own. Expected values by
// hand from the disassembly: the old queue's slots 0 to Count nulled and
// its Count zeroed, then its slot block (+0x08) and the queue freed; the
// node block (+0x0C), then the cell bytes (+0x08) freed; the count
// (+0x00) zeroed; then a node block of SurfaceDataCount() eight-byte nodes,
// the cell bytes, and a queue (0x14 bytes: LMost +0x0C null, RMost +0x10
// -1, Count 0, Capacity SurfaceDataCount(), a block of Capacity + 1 slots
// all nulled), and the queue rebuilt from the map (RebuildSpreadQueue
// 0x7228B0 / RebuildGrowthQueue 0x7233A0, verified with the whole-list
// set-up in tests/w13u_tiberiumlogic_test.cpp). The other process's
// bookkeeping and the other ore types are not touched. The map is that
// test's: 4 x 4 (SurfaceDataCount 64), ore on four cells that spread and
// three that grow; the cells each queues are counted from the map's own
// iterator.
// VERIFIES 0x722770
// VERIFIES 0x723260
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
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(std::string const & what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what.c_str());
		++failures;
	}
}

bool Freed(TiberiumLogic const & logic)
{
	return logic.Count == 0 && logic.Queue == nullptr && logic.Nodes == nullptr
		&& logic.CellIndexesWithTiberium == nullptr;
}

// A freshly built queue holding `count` nodes, all key 0, in the node
// block's order; slot 0 and the slots past Count null.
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
		if (queue->Nodes[i + 1] != &logic.Nodes[i]) {
			return false;
		}
	}
	for (int i = count + 1; i <= queue->Capacity; ++i) {
		if (queue->Nodes[i] != nullptr) {
			return false;
		}
	}
	if (queue->Nodes[0] != nullptr) {
		return false;
	}
	if (count > 0) {
		return queue->LMost == &logic.Nodes[count - 1] && queue->RMost == &logic.Nodes[0];
	}
	return queue->LMost == nullptr && reinterpret_cast<std::uintptr_t>(queue->RMost) == ~std::uintptr_t{0};
}

int BytesSet(TiberiumLogic const & logic)
{
	int set = 0;
	for (int i = 0; i < SurfaceDataCount(); ++i) {
		set += logic.CellIndexesWithTiberium[i] ? 1 : 0;
	}
	return set;
}

struct Process
{
	char const * Name;
	void (TiberiumClass::*Init)();
	TiberiumLogic TiberiumClass::*Mine;
	TiberiumLogic TiberiumClass::*Other;
	int Expected; // the ore cells it queues
};

} // namespace

int main()
{
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	MapClass & map = MapClass::Instance;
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
	Check("the map's cell bytes", SurfaceDataCount() == 64);

	int const base = OverlayTypeClass::Array.Count;
	OverlayTypeClass & oreType = *new OverlayTypeClass; // kept, as the game's types
	oreType.ArrayIndex = base;
	oreType.Tiberium = true;
	OverlayTypeClass::Array.AddItem(&oreType);
	OverlayTypeClass & gemType = *new OverlayTypeClass; // on no cell
	gemType.ArrayIndex = base + 1;
	gemType.Tiberium = true;
	OverlayTypeClass::Array.AddItem(&gemType);
	TiberiumClass & ore = *new TiberiumClass;
	TiberiumClass & other = *new TiberiumClass;
	ore.ArrayIndex = 0;
	ore.Image = &oreType;
	ore.NumImages = 1;
	ore.NumFrames = 12;
	ore.SpreadPercentage = 0.5;
	ore.GrowthPercentage = 0.5;
	other.ArrayIndex = 1;
	other.Image = &gemType;
	other.NumImages = 1;
	other.NumFrames = 12;
	other.SpreadPercentage = 0.5;
	other.GrowthPercentage = 0.5;
	static TiberiumClass * list[2] = {&ore, &other};
	TiberiumClass::Array.Items = list;
	TiberiumClass::Array.Count = 2;
	scenario.SpecialFlags = static_cast<unsigned>(ScenarioFlag::TiberiumSpreads);
	scenario.TiberiumGrowthEnabled = true;

	auto Put = [&storage](int x, int y, int amount) -> CellClass & {
		CellClass & cell = storage[static_cast<std::size_t>(y * 16 + x)];
		cell.OverlayTypeIndex = 0;
		cell.OverlayData = static_cast<unsigned char>(amount);
		return cell;
	};
	for (CellClass & cell : storage) {
		cell.OverlayTypeIndex = -1;
	}
	// Ore on (3, 3), (4, 2) and (5, 5); a slope (4, 4) neither spreads nor
	// grows; full ore (5, 4) spreads only.
	Put(3, 3, 3).OverlayTypeIndex = base;
	Put(4, 2, 3).OverlayTypeIndex = base;
	Put(5, 5, 3).OverlayTypeIndex = base;
	Put(4, 4, 3).OverlayTypeIndex = base;
	storage[4 * 16 + 4].SlopeIndex = 2;
	Put(5, 4, 11).OverlayTypeIndex = base;
	int spread = 0;
	int grow = 0;
	map.CellIteratorReset();
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) {
		if (cell->GetContainedTiberiumIndex() == 0) {
			spread += cell->CanTiberiumSpread() ? 1 : 0;
			grow += cell->CanTiberiumGrow() ? 1 : 0;
		}
	}
	Check("the cells that spread (by hand 4)", spread == 4);
	Check("the cells that grow (by hand 3)", grow == 3);

	Process const processes[] = {
		{"spread", &TiberiumClass::InitSpreadLogic, &TiberiumClass::SpreadLogic, &TiberiumClass::GrowthLogic, spread},
		{"growth", &TiberiumClass::InitGrowthLogic, &TiberiumClass::GrowthLogic, &TiberiumClass::SpreadLogic, grow},
	};
	for (Process const & process : processes) {
		std::string const name = process.Name;
		TiberiumLogic & mine = ore.*process.Mine;
		TiberiumLogic & others = ore.*process.Other;
		Check(name + ": starts empty", Freed(mine) && Freed(others) && Freed(other.*process.Mine));
		// From nothing.
		(ore.*process.Init)();
		Check(name + ": built", Built(mine, process.Expected));
		Check(name + ": the cell bytes", BytesSet(mine) == process.Expected);
		Check(name + ": the other process untouched", Freed(others));
		Check(name + ": the other ore untouched", Freed(other.*process.Mine) && Freed(other.*process.Other));
		// Again over the old blocks: the count starts again from zero (an
		// inflated old count and queue count are dropped).
		mine.Count = 30;
		mine.Queue->Count = 2;
		(ore.*process.Init)();
		Check(name + ": built afresh", Built(mine, process.Expected));
		// An ore with no cells: an empty queue.
		(other.*process.Init)();
		Check(name + ": an ore with no cells", Built(other.*process.Mine, 0) && BytesSet(other.*process.Mine) == 0);
		TiberiumClass::FreeAllSpreadLogic();
		TiberiumClass::FreeAllGrowthLogic();
	}
	TiberiumClass::FreeAllSpreadLogic();
	TiberiumClass::FreeAllGrowthLogic();
	TiberiumClass::Array.Items = nullptr;
	TiberiumClass::Array.Count = 0;
	map.Cells.Items = nullptr;
	map.Cells.Capacity = 0;
	ScenarioClass::Instance = nullptr;
	if (failures == 0) {
		std::printf("w27b21 tiberium logic: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
