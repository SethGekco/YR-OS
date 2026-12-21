// TiberiumClass's spreading and growing steps, their per-frame drivers,
// one ore's bookkeeping freed, and the [Tiberiums] list (wave 18a, world).
// VERIFIES 0x722A20
// VERIFIES 0x723510
// VERIFIES 0x722440
// VERIFIES 0x722F00
// VERIFIES 0x7221B0
// VERIFIES 0x722C40
// VERIFIES 0x721D10
//
// Expected values by hand from the disassembly; random-dependent ones
// replayed from a copy of the scenario's generator taken before the call
// (the step's first draw is its count: 1 + |draw| % 5 here, the queue's
// count times the percentage being below 5). The ore (first image the
// overlay type 4, 12 images and frames) sits on (5, 5) of the wave 10a
// map. Spreading: each cell taken off the queue with free neighbours
// spreads one of them (CellClass::SpreadTiberium, 3 units) and, with more
// than one free, is queued again (key 0), so n steps give n new ore cells;
// a cell whose neighbours all refuse has its byte cleared. Growing: each
// cell of the ore taken off grows one unit and is queued again (key this
// frame plus |draw % 50|); a full one (11) has its byte cleared. The
// drivers step an ore whose timer has run out and restart the timer for
// Spread frames, or Growth frames times 0.3 with TiberiumGrows (100 * 0.3
// chopped is 29.999999999999996: 29 frames, a Python model of the x87's
// chopped multiply), not at all while growth is off.
#include "w10a_world.h"

#include "ini/iniclass.h"
#include "library/library.h"
#include "overlay/overlayclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/fixes.h"
#include "runtime/priorityqueue.h"
#include "types/tiberiumclass.h"

#include <cstdlib>
#include <cstring>

using namespace W10a;

namespace {

struct Things
{
	OverlayTypeClass Overlays[0x20];
	OverlayTypeClass * OverlayItems[0x20];
	TiberiumClass Ore;
	TiberiumClass Blue;
};

World * worldPointer = nullptr;

CellClass & At(int x, int y)
{
	return worldPointer->At(x, y);
}

// The neighbour of (5, 5) in direction `facing` (N, NE, E, SE, S, SW, W, NW).
CellClass & Neighbour(int facing)
{
	static int const dx[8] = {0, 1, 1, 1, 0, -1, -1, -1};
	static int const dy[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
	return At(5 + dx[facing & 7], 5 + dy[facing & 7]);
}

int OreCells()
{
	int count = 0;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			int const overlay = At(x, y).OverlayTypeIndex;
			count += overlay >= 4 && overlay < 16 ? 1 : 0;
		}
	}
	return count;
}

bool SameGenerator(Randomizer const & a, Randomizer const & b)
{
	return std::memcmp(&a, &b, sizeof(Randomizer)) == 0;
}

// A fresh map with ore at (5, 5) and both processes built from it.
void Fresh(Things & things, int amount)
{
	TiberiumClass::FreeAllSpreadLogic();
	TiberiumClass::FreeAllGrowthLogic();
	worldPointer->Reset();
	At(5, 5).OverlayTypeIndex = 4;
	At(5, 5).OverlayData = static_cast<unsigned char>(amount);
	TiberiumClass::InitAllSpreadLogic();
	TiberiumClass::InitAllGrowthLogic();
	(void)things;
}

bool Freed(TiberiumLogic const & logic)
{
	return logic.Count == 0 && logic.Queue == nullptr && logic.Nodes == nullptr
		&& logic.CellIndexesWithTiberium == nullptr;
}

void TestFree(Things & things)
{
	Fresh(things, 3);
	Check("free: both built first", things.Ore.SpreadLogic.Queue != nullptr && things.Ore.GrowthLogic.Queue != nullptr
		&& things.Blue.SpreadLogic.Queue != nullptr);
	things.Ore.FreeSpreadLogic();
	Check("free spread: the ore's spreading freed", Freed(things.Ore.SpreadLogic));
	Check("free spread: its growing and the other ore kept", things.Ore.GrowthLogic.Queue != nullptr
		&& things.Blue.SpreadLogic.Queue != nullptr);
	things.Ore.FreeGrowthLogic();
	Check("free growth: the ore's growing freed", Freed(things.Ore.GrowthLogic));
	Check("free growth: the other ore kept", things.Blue.GrowthLogic.Queue != nullptr);
	// Again: nothing left, the count zeroed.
	things.Ore.SpreadLogic.Count = 4;
	things.Ore.FreeSpreadLogic();
	Check("free spread again: the count zeroed", Freed(things.Ore.SpreadLogic));
}

void TestSpreadStep(Things & things, ScenarioClass & scenario)
{
	Fresh(things, 3);
	TiberiumClass & ore = things.Ore;
	int const bytes = ToSurfaceIndex(CellStruct{5, 5});
	Check("spread: one cell queued", ore.SpreadLogic.Queue->Count == 1 && ore.SpreadLogic.CellIndexesWithTiberium[bytes]);

	// No step: the percentage not above 0.00001, an empty queue, no queue.
	Randomizer before = scenario.Random;
	ore.SpreadPercentage = 1e-05;
	ore.SpreadStep();
	Check("spread: nothing at 0.00001, no draw", ore.SpreadLogic.Queue->Count == 1 && OreCells() == 1
		&& SameGenerator(before, scenario.Random));
	ore.SpreadPercentage = 0.5;
	things.Blue.SpreadStep();
	Check("spread: nothing from an empty queue, no draw", SameGenerator(before, scenario.Random) && OreCells() == 1);
	PriorityQueueClass * const queue = things.Blue.SpreadLogic.Queue;
	things.Blue.SpreadLogic.Queue = nullptr;
	things.Blue.SpreadStep();
	Check("spread: nothing without a queue", SameGenerator(before, scenario.Random));
	things.Blue.SpreadLogic.Queue = queue;

	// The step: n new cells, the source queued again with key 0. The game
	// is marked active so each new overlay lands on its cell (OverlayClass's
	// constructor unlimbos it only then), as in a running game.
	Randomizer twin = scenario.Random;
	int const draw = twin.Random();
	int const steps = 1 + std::abs(draw) % 5;
	int const nodes = ore.SpreadLogic.Count;
	Game::IsActive = true;
	ore.SpreadStep();
	Game::IsActive = false;
	CheckIs("spread: n new ore cells", OreCells(), 1 + steps);
	Check("spread: the source left at 3, queued again with key 0, its byte set", At(5, 5).OverlayData == 3
		&& ore.SpreadLogic.Queue->Count == 1 && ore.SpreadLogic.Queue->Nodes[1]->Key == 0.0f
		&& ore.SpreadLogic.CellIndexesWithTiberium[bytes]);
	CheckIs("spread: a node used per spread", ore.SpreadLogic.Count, nodes + steps);
	int spreadInto = 0;
	for (int facing = 0; facing < 8; ++facing) {
		spreadInto += Neighbour(facing).OverlayData == 3 && Neighbour(facing).OverlayTypeIndex >= 4 ? 1 : 0;
	}
	CheckIs("spread: into the neighbours, 3 units each", spreadInto, steps);

	// A cell whose neighbours all refuse: its byte cleared, the queue
	// emptied, one draw.
	Fresh(things, 3);
	for (int facing = 0; facing < 8; ++facing) {
		Neighbour(facing).Flags = 0x400; // a bridge's body
	}
	twin = scenario.Random;
	(void)twin.Random();
	ore.SpreadStep();
	Check("spread blocked: nothing spread, the byte cleared, the queue empty", OreCells() == 1
		&& !ore.SpreadLogic.CellIndexesWithTiberium[bytes] && ore.SpreadLogic.Queue->Count == 0
		&& SameGenerator(twin, scenario.Random));
}

void TestGrowthStep(Things & things, ScenarioClass & scenario)
{
	Unsorted::CurrentFrame = 500;
	Fresh(things, 3);
	TiberiumClass & ore = things.Ore;
	int const bytes = ToSurfaceIndex(CellStruct{5, 5});
	Check("grow: one cell queued", ore.GrowthLogic.Queue->Count == 1 && ore.GrowthLogic.CellIndexesWithTiberium[bytes]);

	Randomizer before = scenario.Random;
	ore.GrowthPercentage = 0.0;
	ore.GrowthStep();
	Check("grow: nothing at 0, no draw", At(5, 5).OverlayData == 3 && SameGenerator(before, scenario.Random));
	ore.GrowthPercentage = 0.5;

	// n steps of one unit each, the cell queued again each time.
	Randomizer twin = scenario.Random;
	int const steps = 1 + std::abs(twin.Random()) % 5;
	int key = 0;
	for (int i = 0; i < steps; ++i) {
		key = std::abs(twin.Random() % 50) + 500;
	}
	int const nodes = ore.GrowthLogic.Count;
	ore.GrowthStep();
	CheckIs("grow: n units more", At(5, 5).OverlayData, 3 + steps);
	Check("grow: queued again, its byte set", ore.GrowthLogic.Queue->Count == 1
		&& ore.GrowthLogic.CellIndexesWithTiberium[bytes]);
	CheckIs("grow: a node used per step", ore.GrowthLogic.Count, nodes + steps);
	CheckIs("grow: the last key this frame plus |draw % 50|", static_cast<long long>(ore.GrowthLogic.Queue->Nodes[1]->Key),
		key);
	// RegisterForSpread found the cell queued for spreading: no draw.
	Check("grow: the draws as replayed", SameGenerator(twin, scenario.Random));

	// A full cell: no growth, its byte cleared, dropped.
	Fresh(things, 3);
	At(5, 5).OverlayData = 11;
	twin = scenario.Random;
	(void)twin.Random();
	ore.GrowthStep();
	Check("grow full: kept at 11, the byte cleared, the queue empty", At(5, 5).OverlayData == 11
		&& !ore.GrowthLogic.CellIndexesWithTiberium[bytes] && ore.GrowthLogic.Queue->Count == 0
		&& SameGenerator(twin, scenario.Random));

	// A cell of no ore: dropped with its byte left set.
	Fresh(things, 3);
	At(5, 5).OverlayTypeIndex = 30;
	ore.GrowthStep();
	Check("grow none: dropped, the byte left set", ore.GrowthLogic.Queue->Count == 0
		&& ore.GrowthLogic.CellIndexesWithTiberium[bytes] && At(5, 5).OverlayData == 3);
}

void TestDrivers(Things & things, ScenarioClass & scenario)
{
	Unsorted::CurrentFrame = 1000;
	Fresh(things, 3);
	TiberiumClass & ore = things.Ore;
	TiberiumClass & blue = things.Blue;
	ore.Spread = 40;
	blue.Spread = 50;
	ore.Growth = 100;
	blue.Growth = 7;
	auto set = [](CDTimerClass & timer, int start, int left) {
		timer.StartTime = start;
		timer.TimeLeft = left;
	};

	// Growth off: nothing.
	scenario.TiberiumGrowthEnabled = false;
	set(ore.SpreadLogic.Timer, 900, 10);
	set(ore.GrowthLogic.Timer, 900, 10);
	TiberiumClass::Spread_All();
	TiberiumClass::Growth_All();
	Check("growth off: no step, no restart", OreCells() == 1 && ore.SpreadLogic.Timer.StartTime == 900
		&& ore.GrowthLogic.Timer.StartTime == 900);
	scenario.TiberiumGrowthEnabled = true;

	// The ore's timers out, the other ore's running: one stepped and
	// restarted.
	set(blue.SpreadLogic.Timer, 1000, 5);
	set(blue.GrowthLogic.Timer, 1000, 5);
	Randomizer twin = scenario.Random;
	int const steps = 1 + std::abs(twin.Random()) % 5;
	Game::IsActive = true;
	TiberiumClass::Spread_All();
	Game::IsActive = false;
	CheckIs("spread all: the ore stepped", OreCells(), 1 + steps);
	Check("spread all: its timer from now for Spread", ore.SpreadLogic.Timer.StartTime == 1000
		&& ore.SpreadLogic.Timer.TimeLeft == 40);
	Check("spread all: the running one kept", blue.SpreadLogic.Timer.StartTime == 1000
		&& blue.SpreadLogic.Timer.TimeLeft == 5);

	scenario.SpecialFlags |= static_cast<unsigned>(ScenarioFlag::TiberiumGrows);
	unsigned char const amount = At(5, 5).OverlayData;
	TiberiumClass::Growth_All();
	Check("growth all: the ore grew", At(5, 5).OverlayData > amount);
	Check("growth all: its timer from now for 100 * 0.3 chopped, 29", ore.GrowthLogic.Timer.StartTime == 1000
		&& ore.GrowthLogic.Timer.TimeLeft == 29);
	Check("growth all: the running one kept", blue.GrowthLogic.Timer.TimeLeft == 5);
	// Without TiberiumGrows: Growth frames as they are.
	scenario.SpecialFlags &= ~static_cast<unsigned>(ScenarioFlag::TiberiumGrows);
	set(ore.GrowthLogic.Timer, 0, 0);
	set(blue.GrowthLogic.Timer, 0, 0);
	TiberiumClass::Growth_All();
	Check("growth all: Growth frames without TiberiumGrows, both ores", ore.GrowthLogic.Timer.TimeLeft == 100
		&& blue.GrowthLogic.Timer.TimeLeft == 7 && blue.GrowthLogic.Timer.StartTime == 1000);
}

void TestReadAll(Things & things)
{
	std::strcpy(things.Ore.ID, "Riparius");
	std::strcpy(things.Blue.ID, "Cruentus");
	things.Ore.Value = 1;
	things.Blue.Value = 2;
	INIClass ini;
	ini.WriteString("Tiberiums", "0", "Riparius");
	ini.WriteString("Tiberiums", "1", "Cruentus");
	ini.WriteString("Tiberiums", "2", "Aboreus");
	// A negative entry is read before the list's items in the executable
	// (FIX TiberiumNegativeIndex): only under Fixes.
	if constexpr (Fixes::Enabled) {
		ini.WriteString("Tiberiums", "-1", "Before");
	}
	ini.WriteString("Riparius", "Value", "25");
	ini.WriteString("Cruentus", "Value", "50");
	ini.WriteString("Aboreus", "Value", "77");
	ini.WriteString("Before", "Value", "99");
	int const count = TiberiumClass::Array.Count;
	Check("read all: true", TiberiumClass::Read_All(&ini));
	Check("read all: the listed ores read their sections", things.Ore.Value == 25 && things.Blue.Value == 50);
	Check("read all: a new ore past the list, named by the value", TiberiumClass::Array.Count == count + 1
		&& std::strcmp(TiberiumClass::Array.Items[count]->ID, "Aboreus") == 0
		&& TiberiumClass::Array.Items[count]->Value == 77);
	// The new ore stays (types announce themselves; it is never deleted);
	// the list is cut back to the two of the test.
	TiberiumClass::Array.Count = count;

	// LIBRARY Delta6 (Phobos 0.6): a map's override of a kind it does not
	// list. gamemd reads only the listed kinds.
	INIClass map;
	map.WriteString("Riparius", "Value", "40");
	TiberiumClass::Read_All(&map);
	Check("read all: an unlisted kind's section, before Delta 6: unread", things.Ore.Value == 25);
	Library::Select(Library::Id::Delta6);
	TiberiumClass::Read_All(&map);
	Check("delta6 read all: an unlisted kind's section read", things.Ore.Value == 40 && things.Blue.Value == 50);
	// Listed and unlisted together; the listed one is read once.
	INIClass mode;
	mode.WriteString("Tiberiums", "1", "Cruentus");
	mode.WriteString("Cruentus", "Value", "60");
	mode.WriteString("Riparius", "Value", "45");
	TiberiumClass::Read_All(&mode);
	Check("delta6 read all: listed and unlisted", things.Ore.Value == 45 && things.Blue.Value == 60
		&& TiberiumClass::Array.Count == count);
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	worldPointer = &world;
	static Things things;
	for (int i = 0; i < 0x20; ++i) {
		things.Overlays[i].ArrayIndex = i;
		things.Overlays[i].Land = LandType::Clear;
		things.Overlays[i].Tiberium = i >= 4 && i < 20;
		things.OverlayItems[i] = &things.Overlays[i];
	}
	things.Ore.ArrayIndex = 0;
	things.Ore.Image = &things.Overlays[4];
	things.Ore.NumImages = 12;
	things.Ore.NumFrames = 12;
	things.Ore.SpreadPercentage = 0.5;
	things.Ore.GrowthPercentage = 0.5;
	things.Blue.ArrayIndex = 1;
	things.Blue.Image = &things.Overlays[16];
	things.Blue.NumImages = 4;
	things.Blue.NumFrames = 12;
	things.Blue.SpreadPercentage = 0.5;
	things.Blue.GrowthPercentage = 0.5;
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, things.OverlayItems, 0x20);
	TiberiumClass::Array.Clear();
	TiberiumClass::Array.AddItem(&things.Ore);
	TiberiumClass::Array.AddItem(&things.Blue);
	ScenarioClass & scenario = world.Scenario;
	scenario.SpecialFlags = static_cast<unsigned>(ScenarioFlag::TiberiumSpreads);
	scenario.TiberiumGrowthEnabled = true;
	bool const buildable = GroundType::Array[static_cast<int>(LandType::Clear)].Buildable;
	GroundType::Array[static_cast<int>(LandType::Clear)].Buildable = true;
	// Clear ground tracked vehicles cross (speed 1): a new overlay's
	// placing asks CellClass::IsClearToMove for it (OverlayClass::Mark).
	float const track = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1];
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = 1.0f;

	TestFree(things);
	TestSpreadStep(things, scenario);
	TestGrowthStep(things, scenario);
	TestDrivers(things, scenario);
	TestReadAll(things);

	TiberiumClass::FreeAllSpreadLogic();
	TiberiumClass::FreeAllGrowthLogic();
	TiberiumClass::Array.Clear();
	GroundType::Array[static_cast<int>(LandType::Clear)].Buildable = buildable;
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = track;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
