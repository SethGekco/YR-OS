// CellClass functions from the frontier list (wave 12a, item 4).
// VERIFIES 0x483780 (CellClass::SpreadTiberium)
// VERIFIES 0x484680 (CellClass::UpdateCellLighting)
//
// Expected values by hand from the disassembly. SpreadTiberium is read
// through its effect: the neighbour that germinates (CellClass::
// CanTiberiumGerminate 0x4838E0 and IncreaseTiberium 0x487190, both
// separately verified) holds the ore amount 3 and a new overlay of that ore
// is listed; the neighbour asked first is the generator's pick, compared
// with a second generator on the same seed. The ore set-up is
// tests/w11l_cell_test.cpp's: overlay types 4 to 15 are the first ore's,
// 16 to 19 the second's, 20 to 23 a third's.
#include "w10a_world.h"

#include "overlay/overlayclass.h"
#include "runtime/priorityqueue.h"
#include "super/lightningstorm.h"
#include "super/nukeflash.h"
#include "super/psydom.h"
#include "types/tiberiumclass.h"
#include "w18a_testqueue.h"

#include <algorithm>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

struct Things
{
	OverlayTypeClass Overlays[0x20];
	OverlayTypeClass * OverlayItems[0x20];
	TiberiumClass Ore;
	TiberiumClass Blue;
	TiberiumClass Third;
	TiberiumClass * OreItems[3] = {&Ore, &Blue, &Third};
};

// The growth and spread queues of one ore, empty.
struct Queues
{
	Queues()
		: GrowBytes(static_cast<std::size_t>(SurfaceDataCount()), 0), SpreadBytes(GrowBytes.size(), 0),
		  GrowNodes(GrowBytes.size() + 8), SpreadNodes(GrowBytes.size() + 8)
	{
	}
	void Attach(TiberiumClass & ore)
	{
		std::fill(GrowBytes.begin(), GrowBytes.end(), 0);
		std::fill(SpreadBytes.begin(), SpreadBytes.end(), 0);
		GrowQueue = TestQueue{};
		SpreadQueue = TestQueue{};
		for (PriorityQueueNode *& node : GrowHeap) {
			node = nullptr;
		}
		for (PriorityQueueNode *& node : SpreadHeap) {
			node = nullptr;
		}
		GrowQueue.Capacity = 32;
		GrowQueue.Nodes = GrowHeap;
		SpreadQueue.Capacity = 32;
		SpreadQueue.Nodes = SpreadHeap;
		ore.GrowthLogic = TiberiumLogic{};
		ore.GrowthLogic.Queue = &GrowQueue;
		ore.GrowthLogic.Nodes = GrowNodes.data();
		ore.GrowthLogic.CellIndexesWithTiberium = reinterpret_cast<bool *>(GrowBytes.data());
		ore.SpreadLogic = TiberiumLogic{};
		ore.SpreadLogic.Queue = &SpreadQueue;
		ore.SpreadLogic.Nodes = SpreadNodes.data();
		ore.SpreadLogic.CellIndexesWithTiberium = reinterpret_cast<bool *>(SpreadBytes.data());
	}
	std::vector<char> GrowBytes;
	std::vector<char> SpreadBytes;
	std::vector<PriorityQueueNode> GrowNodes;
	std::vector<PriorityQueueNode> SpreadNodes;
	TestQueue GrowQueue{};
	TestQueue SpreadQueue{};
	PriorityQueueNode * GrowHeap[32] = {};
	PriorityQueueNode * SpreadHeap[32] = {};
};

// The neighbour of (5, 5) in direction `facing` (N, NE, E, SE, S, SW, W, NW).
CellClass & Neighbour(int facing)
{
	static int const dx[8] = {0, 1, 1, 1, 0, -1, -1, -1};
	static int const dy[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
	return world.At(5 + dx[facing & 7], 5 + dy[facing & 7]);
}

void TestSpreadTiberium(Things & things)
{
	ScenarioClass & scenario = world.Scenario;
	unsigned const spreads = static_cast<unsigned>(ScenarioFlag::TiberiumSpreads);
	unsigned const savedFlags = scenario.SpecialFlags;
	bool const buildable = GroundType::Array[static_cast<int>(LandType::Clear)].Buildable;
	GroundType::Array[static_cast<int>(LandType::Clear)].Buildable = true;
	Queues queues[3];
	auto fresh = [&]() {
		world.Reset();
		World::Forget();
		for (int i = 0; i < 3; ++i) {
			queues[i].Attach(*things.OreItems[i]);
		}
		scenario.SpecialFlags = savedFlags | spreads;
	};
	CellClass & source = world.At(5, 5);
	auto ore = [&](int overlay, int amount) {
		source.OverlayTypeIndex = overlay;
		source.OverlayData = static_cast<unsigned char>(amount);
	};
	auto untouched = [&]() {
		for (int facing = 0; facing < 8; ++facing) {
			if (Neighbour(facing).OverlayData != 0) {
				return false;
			}
		}
		return true;
	};

	// The refusals of an unforced spread, each with nothing spread.
	fresh();
	ore(4, 3);
	scenario.SpecialFlags = savedFlags & ~spreads;
	int const overlays = OverlayClass::Array.Count;
	Check("spread: not without TiberiumSpreads", !source.SpreadTiberium(false) && untouched());
	scenario.SpecialFlags = savedFlags | spreads;
	ore(-1, 3);
	Check("spread: no overlay", !source.SpreadTiberium(false) && untouched());
	ore(2, 3); // an overlay that is not ore
	Check("spread: an overlay that is no ore", !source.SpreadTiberium(false) && untouched());
	ore(4, 0);
	Check("spread: ore 0 with nothing in it (0 <= 0 / 2)", !source.SpreadTiberium(false) && untouched());
	// The amount is compared with half the ore's index, not its frames:
	// the third ore (index 2) needs more than 1.
	ore(20, 1);
	Check("spread: the third ore at 1 (1 <= 2 / 2)", !source.SpreadTiberium(false) && untouched());
	ore(4, 3);
	source.SlopeIndex = 1;
	Check("spread: not on a slope", !source.SpreadTiberium(false) && untouched());
	source.SlopeIndex = 0;
	things.Ore.SpreadPercentage = 0.0;
	Check("spread: not for an ore that does not spread", !source.SpreadTiberium(false) && untouched());
	things.Ore.SpreadPercentage = 0.00001;
	static FakeObject occupant;
	source.FirstObject = &occupant;
	Check("spread: not from an occupied cell", !source.SpreadTiberium(false) && untouched());
	source.FirstObject = nullptr;
	Check("spread: no overlay made by the refusals", OverlayClass::Array.Count == overlays);

	// Spreading: the neighbour at the generator's pick gets 3 of the same
	// ore. (SpreadPercentage exactly 1e-05 passes.)
	Randomizer second = scenario.Random;
	int const pick = second.RandomRanged(0, 7);
	Check("spread: spreads", source.SpreadTiberium(false));
	Check("spread: into the neighbour picked, amount 3", Neighbour(pick).OverlayData == 3
		&& OverlayClass::Array.Count == overlays + 1);
	OverlayClass * made = OverlayClass::Array.Count > overlays ? OverlayClass::Array.Items[overlays] : nullptr;
	Check("spread: an overlay of the first ore", made != nullptr && made->Type->ArrayIndex >= 4 && made->Type->ArrayIndex < 16);
	Check("spread: the source left alone", source.OverlayTypeIndex == 4 && source.OverlayData == 3);
	things.Ore.SpreadPercentage = 0.5;

	// The third ore at 2: spreads (2 > 2 / 2); the pick's neighbour is a
	// bridge, so the next one round takes it.
	fresh();
	ore(20, 2);
	second = scenario.Random;
	int const blocked = second.RandomRanged(0, 7);
	Neighbour(blocked).Flags = 0x100;
	int const before = OverlayClass::Array.Count;
	Check("spread: the third ore at 2", source.SpreadTiberium(false));
	Check("spread: past the bridge to the next neighbour", Neighbour(blocked).OverlayData == 0
		&& Neighbour(blocked + 1).OverlayData == 3);
	made = OverlayClass::Array.Count > before ? OverlayClass::Array.Items[before] : nullptr;
	Check("spread: an overlay of the third ore", made != nullptr && made->Type->ArrayIndex >= 20 && made->Type->ArrayIndex < 24);

	// No neighbour can take it: false, nothing made.
	fresh();
	ore(4, 3);
	for (int facing = 0; facing < 8; ++facing) {
		Neighbour(facing).Flags = 0x400;
	}
	int const none = OverlayClass::Array.Count;
	Check("spread: every neighbour refuses", !source.SpreadTiberium(false) && untouched() && OverlayClass::Array.Count == none);

	// Forced: none of the checks, and a cell with no ore spreads the
	// first ore.
	fresh();
	ore(-1, 0);
	scenario.SpecialFlags = savedFlags & ~spreads;
	source.SlopeIndex = 2;
	second = scenario.Random;
	int const forcedPick = second.RandomRanged(0, 7);
	int const forcedBefore = OverlayClass::Array.Count;
	Check("forced: spreads from a bare sloped cell", source.SpreadTiberium(true));
	Check("forced: into the neighbour picked", Neighbour(forcedPick).OverlayData == 3);
	made = OverlayClass::Array.Count > forcedBefore ? OverlayClass::Array.Items[forcedBefore] : nullptr;
	Check("forced: the first ore", made != nullptr && made->Type->ArrayIndex >= 4 && made->Type->ArrayIndex < 16);
	source.SlopeIndex = 0;

	fresh();
	GroundType::Array[static_cast<int>(LandType::Clear)].Buildable = buildable;
	scenario.SpecialFlags = savedFlags;
}

struct EffectState
{
	EffectState() : Storm(LightningStorm::Active), Dominator(PsyDom::Status), Nuke(NukeFlash::Status) {}
	~EffectState()
	{
		LightningStorm::Active = Storm;
		PsyDom::Status = Dominator;
		NukeFlash::Status = Nuke;
	}
	bool Storm;
	unsigned Dominator;
	unsigned Nuke;
};

bool Lit(CellClass const & cell, int normal, int terrain, int raised)
{
	return cell.Intensity_Normal == normal && cell.Intensity_Terrain == terrain && cell.Color1_Blue == raised;
}

void TestUpdateCellLighting()
{
	EffectState saved;
	LightningStorm::Active = false;
	PsyDom::Status = 0;
	NukeFlash::Status = 0;
	ScenarioClass & scenario = world.Scenario;
	scenario.NormalLighting.Ground = 30;
	scenario.NormalLighting.Level = 10;
	scenario.IonLighting.Ground = 0;
	scenario.IonLighting.Level = 100;
	scenario.DominatorLighting.Ground = 100;
	scenario.DominatorLighting.Level = 50;
	scenario.NukeLighting.Ground = -2000;
	scenario.NukeLighting.Level = 0;
	CellClass & cell = world.At(5, 5);
	cell.Intensity = 0x10000;
	cell.Ambient = 100;
	cell.Level = 2;
	cell.Intensity_Terrain = 77;
	scenario.AmbientCurrent = 50;

	// 50 * 1000 / 100 = 500, plus Ambient 100: 600. Normal lighting at
	// level 2: 600 + 10 * 2 - 30 = 590; the raised word at level 2 + 4:
	// 600 + 60 - 30 = 630. Full light (1.0 in 16.16) keeps them.
	cell.UpdateCellLighting();
	Check("light: normal, full light", Lit(cell, 590, 590, 630));
	Check("light: Ambient and Intensity untouched", cell.Ambient == 100 && cell.Intensity == 0x10000);

	// Half light scales the terrain and raised words, not the normal one.
	cell.Intensity = 0x8000;
	cell.UpdateCellLighting();
	Check("light: half light", Lit(cell, 590, 295, 315));
	cell.Intensity = 0x10000;

	// A cell below level 0 (the level is signed): 600 - 10 - 30 = 560 and
	// 600 + 30 - 30 = 600.
	cell.Level = -1;
	cell.UpdateCellLighting();
	Check("light: level -1", Lit(cell, 560, 560, 600));
	cell.Level = 2;

	// A lightning storm wins over the dominator and the nuke flash:
	// 600 + 200 = 800 and 600 + 600 = 1200.
	LightningStorm::Active = true;
	PsyDom::Status = 1;
	NukeFlash::Status = 1;
	cell.UpdateCellLighting();
	Check("light: the storm's lighting first", Lit(cell, 800, 800, 1200));
	// The dominator over the nuke flash: 600 + 100 - 100 = 600 and
	// 600 + 300 - 100 = 800. Status 5 counts as running here.
	LightningStorm::Active = false;
	cell.UpdateCellLighting();
	Check("light: the dominator's lighting next", Lit(cell, 600, 600, 800));
	PsyDom::Status = 5;
	cell.UpdateCellLighting();
	Check("light: the dominator's status 5 still counts", Lit(cell, 600, 600, 800));
	// The nuke flash fading in: 600 + 2000 = 2600, held to 2000; the scaled
	// words at half light are 1300 each.
	PsyDom::Status = 0;
	cell.Intensity = 0x8000;
	cell.UpdateCellLighting();
	Check("light: the nuke flash's, held to 2000", Lit(cell, 2000, 1300, 1300));
	// Fading out is not fading in: the normal lighting.
	NukeFlash::Status = 2;
	cell.Intensity = 0x10000;
	cell.UpdateCellLighting();
	Check("light: a nuke flash fading out lights normally", Lit(cell, 590, 590, 630));

	// Below zero is held to 0: no ambient light, Ground 100 at level 0.
	NukeFlash::Status = 0;
	scenario.AmbientCurrent = 0;
	cell.Ambient = 0;
	cell.Level = 0;
	scenario.NormalLighting.Ground = 100;
	scenario.NormalLighting.Level = 0;
	cell.UpdateCellLighting();
	Check("light: below zero held to 0", Lit(cell, 0, 0, 0));
	// The sum is a word: 500 + 65000 = 65500 is -36, held to 0.
	scenario.AmbientCurrent = 50;
	cell.Ambient = 65000;
	scenario.NormalLighting.Ground = 0;
	cell.UpdateCellLighting();
	Check("light: the word sum wraps below zero", Lit(cell, 0, 0, 0));

	cell.Ambient = 0;
	scenario.AmbientCurrent = 0;
	scenario.NormalLighting = LightingStruct{};
	scenario.IonLighting = LightingStruct{};
	scenario.DominatorLighting = LightingStruct{};
	scenario.NukeLighting = LightingStruct{};
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	static Things things;
	for (int i = 0; i < 0x20; ++i) {
		things.Overlays[i].ArrayIndex = i;
		things.Overlays[i].Land = LandType::Clear;
		things.Overlays[i].Tiberium = i >= 4 && i < 24;
		things.OverlayItems[i] = &things.Overlays[i];
	}
	things.Ore.ArrayIndex = 0;
	things.Ore.Image = &things.Overlays[4];
	things.Ore.NumImages = 12;
	things.Ore.NumFrames = 12;
	things.Ore.SpreadPercentage = 0.5;
	things.Blue.ArrayIndex = 1;
	things.Blue.Image = &things.Overlays[16];
	things.Blue.NumImages = 4;
	things.Blue.NumFrames = 12;
	things.Blue.SpreadPercentage = 0.5;
	things.Third.ArrayIndex = 2;
	things.Third.Image = &things.Overlays[20];
	things.Third.NumImages = 4;
	things.Third.NumFrames = 12;
	things.Third.SpreadPercentage = 0.5;
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, things.OverlayItems, 0x20);
	TiberiumClass ** const savedOre = TiberiumClass::Array.Items;
	int const savedOreCount = TiberiumClass::Array.Count;
	TiberiumClass::Array.Items = things.OreItems;
	TiberiumClass::Array.Count = 3;

	TestSpreadTiberium(things);
	TestUpdateCellLighting();

	TiberiumClass::Array.Items = savedOre;
	TiberiumClass::Array.Count = savedOreCount;
	// The ores' blocks were the tests' own: nulled before the (static)
	// ores die, whose destructor frees them (wave 18b).
	for (TiberiumClass * const ore : things.OreItems) {
		ore->SpreadLogic = TiberiumLogic{};
		ore->GrowthLogic = TiberiumLogic{};
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
