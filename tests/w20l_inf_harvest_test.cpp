// InfantryClass::Mission_Harvest (wave 20b, lower range), run by its
// qualified name on the wave 10a world with one ore (overlay 0, the only
// TiberiumClass). Expected values by hand from the disassembly of
// 0x522E70: the room is Storage less the load (StorageClass sums whole
// units), at most 1, cut to an int; the cell gives that many units
// (CellClass::ReduceTiberium, one frame of OverlayData each) and they are
// added to the load at the ore's index.
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/storageclass.h"
#include "types/tiberiumclass.h"

#include <cstdio>
#include <limits>
#include <string>

using namespace W12n;

namespace {

World * world = nullptr;

// A harvesting soldier whose load fraction (slot 173) is scripted; the
// sequences played and missions queued are recorded.
struct Picker : FakeInfantry
{
	bool PlayAnim(Sequence index, bool force, bool randomStartFrame) override
	{
		Anims += std::to_string(static_cast<int>(index)) + (force ? "f" : "") + (randomStartFrame ? "r" : "") + ";";
		return true;
	}
	void QueueMission(Mission mission, bool start) override
	{
		Queued += std::to_string(static_cast<int>(mission)) + (start ? "s" : "") + ";";
	}
	double GetStoragePercentage() const override { return Full; }

	std::string Anims;
	std::string Queued;
	double Full = 0.5;
};

Picker * Fresh(int storage)
{
	world->Reset();
	Picker * const picker = new Picker; // never deleted
	InfantryTypeClass * const type = new InfantryTypeClass; // never deleted
	type->Storage = storage;
	type->HarvestRate = 7;
	picker->Type = type;
	picker->Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	CellClass & cell = world->At(5, 5);
	cell.Land = LandType::Tiberium;
	cell.OverlayTypeIndex = 0;
	cell.OverlayData = 5; // six units
	return picker;
}

void TestNotHarvesting()
{
	struct Case
	{
		char const * label;
		int storage;
		bool land;
		double full;
	};
	Case const cases[] = {
		{"no Storage: Ready, Guard queued, 1", 0, true, 0.5},
		{"not tiberium land: Ready, Guard queued, 1", 10, false, 0.5},
		{"full (1.0): Ready, Guard queued, 1", 10, true, 1.0},
		{"a NaN fraction counts as full", 10, true, std::numeric_limits<double>::quiet_NaN()},
	};
	for (Case const & one : cases) {
		Picker * const picker = Fresh(one.storage);
		picker->Full = one.full;
		if (!one.land) {
			world->At(5, 5).Land = LandType::Clear;
		}
		int const answer = picker->InfantryClass::Mission_Harvest();
		// VERIFIES 0x522E70
		Check(one.label, answer == 1 && picker->Anims == "0;" && picker->Queued == "5;"
			&& world->At(5, 5).OverlayData == 5 && picker->Tiberium.GetTotalAmount() == 0.0f);
	}
}

void TestHarvesting()
{
	// Room 10: one unit taken.
	{
		Picker * const picker = Fresh(10);
		int const answer = picker->InfantryClass::Mission_Harvest();
		// VERIFIES 0x522E70
		CheckIs("room 10: HarvestRate", answer, 7);
		Check("room 10: Shovel played (not forced), nothing queued", picker->Anims == "38;" && picker->Queued.empty());
		// VERIFIES 0x522E70
		Check("room 10: one unit from the cell to the load (the ore's index 0)",
			world->At(5, 5).OverlayData == 4 && picker->Tiberium.GetAmount(0) == 1.0f
				&& picker->Tiberium.GetTotalAmount() == 1.0f);
		// Already shovelling: not played again.
		picker->SequenceAnim = Sequence::Shovel;
		picker->Anims.clear();
		// VERIFIES 0x522E70
		Check("shovelling already: not played again, another unit",
			picker->InfantryClass::Mission_Harvest() == 7 && picker->Anims.empty() && world->At(5, 5).OverlayData == 3
				&& picker->Tiberium.GetAmount(0) == 2.0f);
	}
	// Room exactly 1 (load 9.5 counts as 9): one unit.
	{
		Picker * const picker = Fresh(10);
		picker->Tiberium.AddAmount(9.5f, 0);
		// VERIFIES 0x522E70
		Check("room 1.0 (9.5 held counts 9): one unit",
			picker->InfantryClass::Mission_Harvest() == 7 && world->At(5, 5).OverlayData == 4
				&& picker->Tiberium.GetAmount(0) == 10.5f);
	}
	// No room: nothing taken, still HarvestRate.
	{
		Picker * const picker = Fresh(10);
		picker->Tiberium.AddAmount(10.0f, 0);
		// VERIFIES 0x522E70
		Check("no room: nothing taken, HarvestRate, Shovel played",
			picker->InfantryClass::Mission_Harvest() == 7 && world->At(5, 5).OverlayData == 5
				&& picker->Tiberium.GetAmount(0) == 10.0f && picker->Anims == "38;");
	}
	// Tiberium land without ore: the cell gives nothing.
	{
		Picker * const picker = Fresh(10);
		world->At(5, 5).OverlayTypeIndex = -1;
		// VERIFIES 0x522E70
		Check("no ore on the land: nothing added, HarvestRate",
			picker->InfantryClass::Mission_Harvest() == 7 && picker->Tiberium.GetTotalAmount() == 0.0f);
	}
}

} // namespace

int main()
{
	RulesToTheEnd();
	world = new World;
	OverlayTypeClass * const overlay = new OverlayTypeClass; // never deleted
	overlay->ArrayIndex = 0;
	overlay->Tiberium = true;
	OverlayTypeClass * overlayItems[1] = {overlay};
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, overlayItems, 1);
	TiberiumClass * const ore = new TiberiumClass; // never deleted
	ore->ArrayIndex = 0;
	ore->Image = overlay;
	ore->NumImages = 1;
	ore->NumFrames = 12;
	TiberiumClass * oreItems[1] = {ore};
	LentArray<TiberiumClass *> lentOre(TiberiumClass::Array, oreItems, 1);

	TestNotHarvesting();
	TestHarvesting();

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
