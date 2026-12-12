// VERIFIES 0x74EF00
// VERIFIES 0x74CDB0
// VERIFIES 0x74D670
// VERIFIES 0x74E100
// VERIFIES 0x74E880
// VeinholeMonsterClass: the type slot, the monster whose veins cover a
// cell, where a veinhole may be put, and the two functions that free the
// growth data. Expected values by hand from the pseudocode; the surface
// indexes are worked out by hand from
// (x - width - 1 + y) * width + ((x - y - 1 + width) >> 1) with a width of 4.
#include "fakes.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/priorityqueue.h"
#include "terrain/veinholemonsterclass.h"
#include "terraintype/terraintypeclass.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <new>
#include <vector>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

using Veinhole = Concrete<VeinholeMonsterClass>;

// The converted bodies free with plain operator delete, so the test hands
// them memory from plain operator new.
unsigned char * NewBytes(std::size_t count)
{
	auto * const bytes = static_cast<unsigned char *>(::operator new(count));
	std::memset(bytes, 0, count);
	return bytes;
}

} // namespace

int main()
{
	RulesClass * const savedRules = RulesClass::Instance;
	int const savedInit = Unsorted::ScenarioInit;
	CellClass ** const savedCells = MapClass::Instance.Cells.Items;
	int const savedCapacity = MapClass::Instance.Cells.Capacity;
	RectangleStruct const savedRect = MapClass::Instance.MapRect;

	auto rulesPtr = std::make_unique<RulesClass>();
	RulesClass::Instance = rulesPtr.get();

	std::vector<CellClass> storage(512 * 8);
	std::vector<CellClass *> cells(storage.size());
	for (std::size_t i = 0; i < storage.size(); ++i) {
		storage[i].MapCoords = CellStruct{static_cast<short>(i % 512), static_cast<short>(i / 512)};
		cells[i] = &storage[i];
	}
	MapClass::Instance.Cells.Items = cells.data();
	MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
	auto at = [&](int x, int y) -> CellClass & { return storage[static_cast<std::size_t>(y * 512 + x)]; };

	// A map four cells wide and eight high: (8 + 4) * 4 * 2 = 96 surface
	// indexes.
	MapClass::Instance.MapRect.Width = 4;
	MapClass::Instance.MapRect.Height = 8;
	Check("96 surface indexes", SurfaceDataCount() == 96);
	Check("the indexes worked out by hand", ToSurfaceIndex(CellStruct{5, 3}) == 14 && ToSurfaceIndex(CellStruct{6, 3}) == 19
		&& ToSurfaceIndex(CellStruct{5, 4}) == 18 && ToSurfaceIndex(CellStruct{7, 3}) == 23);

	// GetType: [General] VeinholeTypeClass, whatever the monster.
	{
		TerrainTypeClass type;
		Veinhole monster;
		Check("no veinhole type in the rules", monster.GetType() == nullptr);
		RulesClass::Instance->VeinholeTypeClass = &type;
		Check("the rules' veinhole type", monster.GetType() == &type);
		RulesClass::Instance->VeinholeTypeClass = nullptr;
	}

	// GetVeinholeMonsterAt: the last monster whose vein map has the cell's
	// surface index set.
	{
		Veinhole a;
		Veinhole b;
		a.CellIndexesWithVeins = NewBytes(96);
		b.CellIndexesWithVeins = NewBytes(96);
		a.CellIndexesWithVeins[14] = 1;
		b.CellIndexesWithVeins[19] = 0x80;
		a.CellIndexesWithVeins[18] = 1;
		b.CellIndexesWithVeins[18] = 1;
		VeinholeMonsterClass * items[2] = {&a, &b};
		VeinholeMonsterClass::ArrayItems = items;
		VeinholeMonsterClass::ArrayCount = 2;

		CellStruct cell{5, 3};
		Check("a's vein", VeinholeMonsterClass::GetVeinholeMonsterAt(&cell) == &a);
		cell = CellStruct{6, 3};
		Check("b's vein, any non-zero byte", VeinholeMonsterClass::GetVeinholeMonsterAt(&cell) == &b);
		cell = CellStruct{5, 4};
		Check("both: the last one in the array", VeinholeMonsterClass::GetVeinholeMonsterAt(&cell) == &b);
		cell = CellStruct{7, 3};
		Check("nobody's vein", VeinholeMonsterClass::GetVeinholeMonsterAt(&cell) == nullptr);
		VeinholeMonsterClass::ArrayCount = 1;
		cell = CellStruct{6, 3};
		Check("b is out of the array", VeinholeMonsterClass::GetVeinholeMonsterAt(&cell) == nullptr);
		VeinholeMonsterClass::ArrayCount = 0;
		cell = CellStruct{5, 3};
		Check("no monsters", VeinholeMonsterClass::GetVeinholeMonsterAt(&cell) == nullptr);

		::operator delete(a.CellIndexesWithVeins);
		::operator delete(b.CellIndexesWithVeins);
		a.CellIndexesWithVeins = nullptr;
		b.CellIndexesWithVeins = nullptr;
		VeinholeMonsterClass::ArrayItems = nullptr;
	}

	// IsCellEligibleForVeinHole.
	{
		Veinhole monster;
		monster.Position = CellStruct{10, 2};
		VeinholeMonsterClass * items[1] = {&monster};
		VeinholeMonsterClass::ArrayItems = items;
		VeinholeMonsterClass::ArrayCount = 1;

		// Raised flat clear ground everywhere on rows 1 to 6.
		for (int y = 1; y <= 6; ++y) {
			for (int x = 0; x < 40; ++x) {
				at(x, y).Level = 2;
			}
		}

		Unsorted::ScenarioInit = 1;
		Check("while the scenario is set up: anywhere", VeinholeMonsterClass::IsCellEligibleForVeinHole(CellStruct{10, 2})
			&& VeinholeMonsterClass::IsCellEligibleForVeinHole(CellStruct{300, 0}));
		Unsorted::ScenarioInit = 0;

		Check("on another monster", !VeinholeMonsterClass::IsCellEligibleForVeinHole(CellStruct{10, 2}));
		Check("two cells off both ways", !VeinholeMonsterClass::IsCellEligibleForVeinHole(CellStruct{12, 4})
			&& !VeinholeMonsterClass::IsCellEligibleForVeinHole(CellStruct{8, 0}));
		Check("two rows off", !VeinholeMonsterClass::IsCellEligibleForVeinHole(CellStruct{10, 4}));
		Check("three columns off", VeinholeMonsterClass::IsCellEligibleForVeinHole(CellStruct{13, 2})
			&& VeinholeMonsterClass::IsCellEligibleForVeinHole(CellStruct{7, 2}));
		Check("three rows off", VeinholeMonsterClass::IsCellEligibleForVeinHole(CellStruct{10, 5}));
		VeinholeMonsterClass::ArrayCount = 0;

		Check("raised flat clear ground", VeinholeMonsterClass::IsCellEligibleForVeinHole(CellStruct{20, 3}));
		Check("at level 0", !VeinholeMonsterClass::IsCellEligibleForVeinHole(CellStruct{20, 0}));
		// Row 6 has row 7 (level 0) beside it.
		Check("a neighbour at another level", !VeinholeMonsterClass::IsCellEligibleForVeinHole(CellStruct{20, 6}));

		at(19, 2).SlopeIndex = 1;
		Check("a ramp at the top corner", !VeinholeMonsterClass::IsCellEligibleForVeinHole(CellStruct{20, 3}));
		at(19, 2).SlopeIndex = 0;
		at(21, 4).Land = LandType::Rough;
		Check("rough ground at the bottom corner", !VeinholeMonsterClass::IsCellEligibleForVeinHole(CellStruct{20, 3}));
		at(21, 4).Land = LandType::Clear;
		at(20, 3).Land = LandType::Tiberium;
		Check("the cell itself is one of the nine", !VeinholeMonsterClass::IsCellEligibleForVeinHole(CellStruct{20, 3}));
		at(20, 3).Land = LandType::Clear;
		at(21, 2).Level = 3;
		Check("a higher neighbour", !VeinholeMonsterClass::IsCellEligibleForVeinHole(CellStruct{20, 3}));
		at(21, 2).Level = 2;
		at(22, 3).SlopeIndex = 5;
		at(18, 3).Land = LandType::Water;
		at(20, 5).Level = 3;
		Check("two cells away does not matter", VeinholeMonsterClass::IsCellEligibleForVeinHole(CellStruct{20, 3}));
		at(22, 3).SlopeIndex = 0;
		at(18, 3).Land = LandType::Clear;
		at(20, 5).Level = 2;

		VeinholeMonsterClass::ArrayItems = nullptr;
	}

	// DeleteVeinholeGrowthData frees the shared map only;
	// ClearVeinGrowthData every monster's heap, nodes and vein map too.
	{
		Veinhole a;
		Veinhole b;
		VeinholeMonsterClass * items[2] = {&a, &b};
		VeinholeMonsterClass::ArrayItems = items;
		VeinholeMonsterClass::ArrayCount = 2;

		auto * const queue = static_cast<PriorityQueueClass *>(::operator new(sizeof(PriorityQueueClass)));
		queue->Count = 2;
		queue->Capacity = 4;
		queue->Nodes = static_cast<PriorityQueueNode **>(::operator new(sizeof(PriorityQueueNode *) * 5));
		a.Nodes = static_cast<PriorityQueueNode *>(::operator new(sizeof(PriorityQueueNode) * 4));
		for (int i = 0; i < 5; ++i) {
			queue->Nodes[i] = &a.Nodes[0];
		}
		a.Queue = queue;
		a.CellIndexesWithVeins = NewBytes(96);
		a.NextFreeNodeIndex = 3;
		b.NextFreeNodeIndex = 7;
		b.CellIndexesWithVeins = NewBytes(96);

		VeinholeMonsterClass::SharedVeinMap = nullptr;
		VeinholeMonsterClass::DeleteVeinholeGrowthData();
		Check("no shared map: nothing", VeinholeMonsterClass::SharedVeinMap == nullptr && a.Queue == queue);
		VeinholeMonsterClass::SharedVeinMap = NewBytes(96);
		VeinholeMonsterClass::DeleteVeinholeGrowthData();
		Check("the shared map is freed", VeinholeMonsterClass::SharedVeinMap == nullptr);
		Check("the monsters keep theirs", a.Queue == queue && a.Nodes != nullptr && a.CellIndexesWithVeins != nullptr && a.NextFreeNodeIndex == 3
			&& b.CellIndexesWithVeins != nullptr && b.NextFreeNodeIndex == 7);

		VeinholeMonsterClass::SharedVeinMap = NewBytes(96);
		VeinholeMonsterClass::ClearVeinGrowthData();
		Check("a's growth data is gone", a.Queue == nullptr && a.Nodes == nullptr && a.CellIndexesWithVeins == nullptr && a.NextFreeNodeIndex == 0);
		Check("b's too, with no heap to free", b.Queue == nullptr && b.Nodes == nullptr && b.CellIndexesWithVeins == nullptr && b.NextFreeNodeIndex == 0);
		Check("and the shared map", VeinholeMonsterClass::SharedVeinMap == nullptr);
		VeinholeMonsterClass::ClearVeinGrowthData();
		Check("a second time: nothing left to free", a.Queue == nullptr && VeinholeMonsterClass::SharedVeinMap == nullptr);

		VeinholeMonsterClass::ArrayCount = 0;
		VeinholeMonsterClass::ArrayItems = nullptr;
		VeinholeMonsterClass::SharedVeinMap = NewBytes(8);
		VeinholeMonsterClass::ClearVeinGrowthData();
		Check("no monsters: the shared map still goes", VeinholeMonsterClass::SharedVeinMap == nullptr);
	}

	MapClass::Instance.MapRect = savedRect;
	MapClass::Instance.Cells.Items = savedCells;
	MapClass::Instance.Cells.Capacity = savedCapacity;
	Unsorted::ScenarioInit = savedInit;
	RulesClass::Instance = savedRules;

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
