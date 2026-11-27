// A foot's weighted pick of an ore cell (wave 23b, lower range). See
// foot/footclass.h. Nothing in the executable calls it.
#include "foot/footclass.h"

#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "runtime/discretedistributionclass.h"
#include "runtime/fpu.h"
#include "runtime/vectorclass.h"
#include "scenario/scenarioclass.h"

// gamemd 0x4DD2F0 FootClass::PickTiberiumCell(CellStruct *, int) const (?)
CellStruct * FootClass::PickTiberiumCell(CellStruct * result, int range) const
{
	DynamicVectorClass<CellDistributionObject> cells(0, nullptr); // 0x4E0A00
	unsigned total = 0;
	cells.Clear(); // slot 3 (+0x0C)
	MapClass & map = MapClass::Instance; // 0x87F7E8
	CoordStruct where;
	CoordStruct const & position = *GetCoords(&where); // slot 18 (+0x48)
	CellStruct const home(static_cast<short>(position.X / 256), static_cast<short>(position.Y / 256));
	if (map.GetCellAt(home)->Land == LandType::Tiberium) { // 0x5657A0; +0xEC
		*result = home;
		return result; // the vector's destructor (0x4E0950)
	}

	int gatherers = Owner->CountResourceGatherers; // +0x21C; +0x158
	if (gatherers < 1) {
		gatherers = 1;
	}
	for (int ring = 1; ring < range; ++ring) {
		int share = 3 * ring / gatherers;
		if (share < 1) {
			share = 1;
		}
		double const scale = FPU::Chop_Divide(1.0, static_cast<double>(share)); // 0x7E1718
		// Whether the last cell asked on each side (top, bottom, left,
		// right) was harvestable: only the first of a run goes in.
		bool runs[4] = {false, false, false, false};
		for (int i = -ring; i <= ring; ++i) {
			CellStruct const sides[4] = {
				CellStruct(static_cast<short>(home.X + i), static_cast<short>(home.Y - ring)),
				CellStruct(static_cast<short>(home.X + i), static_cast<short>(home.Y + ring)),
				CellStruct(static_cast<short>(home.X - ring), static_cast<short>(home.Y + i)),
				CellStruct(static_cast<short>(home.X + ring), static_cast<short>(home.Y + i)),
			};
			for (int side = 0; side < 4; ++side) {
				if (!IsHarvestableCell(&sides[side])) { // 0x4DCE80
					runs[side] = false;
					continue;
				}
				if (runs[side]) {
					continue;
				}
				CellClass * const cell = map.GetCellAt(sides[side]);
				// The ore value is asked again for the weight when it is
				// at least 1 (0x485020 twice); a pure question.
				double const weighted = FPU::Chop_Multiply(static_cast<double>(cell->GetContainedTiberiumValue()), scale);
				int const weight = weighted < 1.0 ? 1 : FPU::Ftol(weighted); // 0x7C5F00
				runs[side] = true;
				CellDistributionObject item;
				item.Value = cell;
				item.Weight = static_cast<unsigned>(weight);
				// 0x4E0C40 for the first three sides, in line for the
				// fourth; the weight counts whether it was taken or not.
				cells.AddItem(item);
				total += static_cast<unsigned>(weight);
			}
		}
	}

	*result = Jumpjet_NoCell; // 0x8B3D88
	if (total >= 1 && cells.Count != 0) {
		unsigned const pick = static_cast<unsigned>(
			ScenarioClass::Instance->Random.RandomRanged(1, static_cast<int>(total))); // 0x65C7E0; +0x218
		unsigned sum = 0;
		for (int k = 0; k < cells.Count; ++k) {
			sum += cells.Items[k].Weight;
			if (sum >= pick) {
				if (CellClass const * const cell = cells.Items[k].Value; cell != nullptr) {
					*result = cell->MapCoords; // +0x24
				}
				break;
			}
		}
	}
	return result; // the vector's storage freed in line (VectorClass's vtable 0x7E9264)
}
