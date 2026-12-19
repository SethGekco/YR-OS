// VERIFIES 0x481670 (CellClass::ScatterContent)
// VERIFIES 0x487190 (CellClass::IncreaseTiberium)
//
// Wave 11b, lower range: two CellClass members on the W10a test world.
// Expected values by hand from the disassembly; the random overlay pick is
// compared with a second generator on the same seed, and the redraw
// rectangle is put together from the cell's own (already pinned) rectangle
// functions and Drawing::Union.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "infantrytype/infantrytypeclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "overlay/overlayclass.h"
#include "runtime/priorityqueue.h"
#include "types/tiberiumclass.h"
#include "w18a_testqueue.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// --- 0x481670 --------------------------------------------------------------

struct Asked
{
	ObjectClass const * Who;
	CoordStruct Coords;
	bool IgnoreMission;
	bool IgnoreDestination;
};
std::vector<Asked> asked;

// A techno that records being asked to scatter; one may empty the cell's
// chain while it is asked (the chain was copied before).
class Scatterer : public FakeTechno
{
public:
	explicit Scatterer(AbstractType kind) : FakeTechno(kind) {}
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		asked.push_back(Asked{this, coords, ignoreMission, ignoreDestination});
		if (Empties != nullptr) {
			Empties->FirstObject = nullptr;
		}
	}
	CellClass * Empties = nullptr;
};

// The same for an object that is no techno (a terrain object here).
class ScatteringObject : public FakeObject
{
public:
	ScatteringObject() : FakeObject(AbstractType::Terrain) {}
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		asked.push_back(Asked{this, coords, ignoreMission, ignoreDestination});
	}
};

bool AskedAre(std::vector<ObjectClass const *> const & who)
{
	if (asked.size() != who.size()) {
		return false;
	}
	for (std::size_t i = 0; i < who.size(); ++i) {
		if (asked[i].Who != who[i]) {
			return false;
		}
	}
	return true;
}

void TestScatterContent()
{
	world.Reset();
	world.Rules.IQScatter = 3;
	static HouseClass low;
	static HouseClass high;
	low.IQLevel2 = 1;
	high.IQLevel2 = 5;
	static InfantryTypeClass able;
	able.VeteranAbilities.Flags[3] = true; // scatter

	static Scatterer a(AbstractType::Unit);
	static ScatteringObject b;
	static Scatterer c(AbstractType::Infantry);
	a.Owner = &low;
	c.Owner = &high;
	a.TypePtr = &able;
	c.TypePtr = &able;
	CellClass & cell = world.At(5, 5);
	cell.FirstObject = &a;
	a.NextObject = &b;
	b.NextObject = &c;
	c.NextObject = nullptr;
	CoordStruct const from{1000, 2000, 30};

	// Rookies, no flag: only the techno whose owner's IQ reaches
	// IQScatter (5 >= 3) is asked; the object that is no techno is not.
	asked.clear();
	cell.ScatterContent(from, false, false, false);
	Check("scatter: the owner's IQ", AskedAre({&c}) && asked[0].Coords.X == 1000 && asked[0].Coords.Y == 2000
		&& asked[0].Coords.Z == 30 && !asked[0].IgnoreMission && !asked[0].IgnoreDestination);
	// IQ exactly IQScatter is enough.
	low.IQLevel2 = 3;
	asked.clear();
	cell.ScatterContent(from, false, false, false);
	Check("scatter: IQ equal to IQScatter", AskedAre({&a, &c}));
	low.IQLevel2 = 1;

	// A veteran with the scatter ability is asked by itself.
	a.Veterancy.Veterancy = 1.0f;
	asked.clear();
	cell.ScatterContent(from, true, false, false);
	Check("scatter: the veteran ability, ignoreMission passed on", AskedAre({&a, &c}) && asked[0].IgnoreMission
		&& !asked[0].IgnoreDestination);
	// The ability list of the type decides: without it, not asked.
	able.VeteranAbilities.Flags[3] = false;
	asked.clear();
	cell.ScatterContent(from, false, false, false);
	Check("scatter: a veteran without the ability", AskedAre({&c}));
	able.VeteranAbilities.Flags[3] = true;
	a.Veterancy.Veterancy = 0.0f;

	// An elite techno on the cell: everyone, the object that is no techno
	// too.
	c.Veterancy.Veterancy = 2.0f;
	high.IQLevel2 = 0;
	able.VeteranAbilities.Flags[3] = false;
	asked.clear();
	cell.ScatterContent(from, false, false, false);
	Check("scatter: an elite on the cell, all are asked", AskedAre({&a, &b, &c}));
	// LIBRARY Delta4 (Phobos 0.4): from Delta 4 the elite asks no one;
	// each object goes on its own reasons (here none has any).
	Library::Select(Library::Id::Delta4);
	asked.clear();
	cell.ScatterContent(from, false, false, false);
	Check("scatter: Delta4, an elite on the cell, none asked", asked.empty());
	// Forced: all, as before.
	asked.clear();
	cell.ScatterContent(from, true, true, false);
	Check("scatter: Delta4, forced, all asked", AskedAre({&a, &b, &c}));
	// An infantryman's warning of a slow shot: the elite rule kept in
	// Delta 4, ended in Delta 5 (Phobos 0.4.0.2).
	Library::Delta4::Fire_Warning(true);
	asked.clear();
	cell.ScatterContent(from, false, false, false);
	Check("scatter: Delta4, a shot's warning, all asked", AskedAre({&a, &b, &c}));
	Library::Select(Library::Id::Delta5);
	asked.clear();
	cell.ScatterContent(from, false, false, false);
	Check("scatter: Delta5, a shot's warning, none asked", asked.empty());
	Library::Delta4::Fire_Warning(false);
	asked.clear();
	cell.ScatterContent(from, false, false, false);
	Check("scatter: Delta5, an elite on the cell, none asked", asked.empty());
	Library::Clear();
	c.Veterancy.Veterancy = 0.0f;

	// Forced (ignoreDestination): all, with the flags passed on.
	asked.clear();
	cell.ScatterContent(from, true, true, false);
	Check("scatter: forced, all are asked", AskedAre({&a, &b, &c}) && asked[1].IgnoreMission && asked[1].IgnoreDestination);

	// Nobody qualifies: nobody is asked.
	asked.clear();
	cell.ScatterContent(from, false, false, false);
	Check("scatter: nobody", asked.empty());

	// [General] PlayerScatter (+0x17ED): everyone, the object that is no
	// techno too, with the flags as given.
	world.Rules.PlayerScatter = true;
	asked.clear();
	cell.ScatterContent(from, false, false, false);
	Check("scatter: PlayerScatter, all are asked", AskedAre({&a, &b, &c}) && !asked[1].IgnoreMission
		&& !asked[1].IgnoreDestination);
	world.Rules.PlayerScatter = false;

	// The bridge's chain with `alt`; the ground chain without.
	cell.AltObject = &c;
	cell.FirstObject = nullptr;
	high.IQLevel2 = 5;
	asked.clear();
	cell.ScatterContent(from, false, false, false);
	Check("scatter: the ground chain is empty", asked.empty());
	cell.ScatterContent(from, false, false, true);
	Check("scatter: the bridge's chain", AskedAre({&c}));
	cell.AltObject = nullptr;

	// The chain is copied first: the first object empties the cell while it
	// is asked, the others are asked all the same.
	cell.FirstObject = &a;
	a.Empties = &cell;
	asked.clear();
	cell.ScatterContent(from, false, true, false);
	Check("scatter: the copy is walked", AskedAre({&a, &b, &c}) && cell.FirstObject == nullptr);
	a.Empties = nullptr;

	// An empty cell: nothing.
	asked.clear();
	cell.ScatterContent(from, false, true, false);
	Check("scatter: an empty cell", asked.empty());
	a.NextObject = nullptr;
	b.NextObject = nullptr;
}

// --- 0x487190 --------------------------------------------------------------

struct Things
{
	// Overlay types by index; 4 to 15 are the first ore's twelve, 16 to 19
	// the second ore's.
	OverlayTypeClass Overlays[0x20];
	OverlayTypeClass * OverlayItems[0x20];
	TiberiumClass Ore;
	TiberiumClass Blue;
	TiberiumClass * OreItems[2] = {&Ore, &Blue};
};

RectangleStruct Expected(CellClass & cell, RectangleStruct const & view)
{
	RectangleStruct tile;
	cell.GetTileRect(&tile);
	RectangleStruct containing;
	cell.GetContainingRect(&containing);
	RectangleStruct shape;
	cell.ShapeRect(&shape);
	RectangleStruct both;
	Drawing::Union(&both, tile, containing);
	RectangleStruct all;
	Drawing::Union(&all, both, shape);
	return RectangleStruct{all.X - view.X, all.Y - view.Y, all.Width, all.Height};
}

bool Same(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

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

CellStruct CellOf(PriorityQueueNode const * node)
{
	return CellStruct{static_cast<short>(node->Unknown00 & 0xFFFF), static_cast<short>((node->Unknown00 >> 16) & 0xFFFF)};
}

void TestIncreaseTiberium(Things & things)
{
	world.Reset();
	ScenarioClass & scenario = world.Scenario;
	scenario.TiberiumGrowthEnabled = false;
	scenario.SpecialFlags |= static_cast<unsigned>(ScenarioFlag::TiberiumSpreads);
	TiberiumClass & ore = things.Ore;
	Queues oreQueues;
	Queues blueQueues;
	auto resetLogic = [&] {
		oreQueues.Attach(ore);
		blueQueues.Attach(things.Blue);
	};
	resetLogic();
	bool const buildable = GroundType::Array[static_cast<int>(LandType::Clear)].Buildable;
	GroundType::Array[static_cast<int>(LandType::Clear)].Buildable = true;
	DSurface::ViewBounds = RectangleStruct{8, 16, 640, 400};

	// Germinating on bare clear ground at (5, 5).
	CellClass & bare = world.At(5, 5);
	int const overlaysBefore = OverlayClass::Array.Count;
	World::Forget();
	Check("germinate: as much as the ore's frames is refused", !bare.IncreaseTiberium(0, 12)
		&& OverlayClass::Array.Count == overlaysBefore && World::DirtyCount() == 0 && bare.OverlayData == 0);

	Randomizer second = scenario.Random;
	int const pick = second.RandomRanged(0, 11);
	Check("germinate: a new overlay", bare.IncreaseTiberium(0, 3) && OverlayClass::Array.Count == overlaysBefore + 1);
	OverlayClass * const made = OverlayClass::Array.Count > overlaysBefore ? OverlayClass::Array.Items[overlaysBefore] : nullptr;
	Check("germinate: one of the ore's first twelve types, at random", made != nullptr
		&& made->Type == things.OverlayItems[4 + pick]);
	// The game is not running, so the new overlay stays in limbo (ObjectClass::Unlimbo).
	Check("germinate: OverlayData is the amount", bare.OverlayData == 3);
	Check("germinate: offered for growing", ore.GrowthLogic.Count == 1 && CellOf(&oreQueues.GrowNodes[0]).X == 5
		&& CellOf(&oreQueues.GrowNodes[0]).Y == 5 && ore.SpreadLogic.Count == 0);
	Check("germinate: the radar is told", World::RadarCount() == 1 && World::RadarHas(5, 5));
	Check("germinate: redrawn, relative to the view", World::DirtyCount() == 1
		&& Same(World::Dirty(0), Expected(bare, DSurface::ViewBounds)));

	// A cell that cannot germinate (a sloped one) and holds no ore: growth
	// off refuses, growth on finds no ore.
	CellClass & slope = world.At(6, 6);
	slope.SlopeIndex = 2;
	World::Forget();
	resetLogic();
	Check("slope: no growth in the scenario", !slope.IncreaseTiberium(0, 1) && World::DirtyCount() == 0);
	scenario.TiberiumGrowthEnabled = true;
	Check("slope: no ore here", !slope.IncreaseTiberium(0, 1) && World::DirtyCount() == 0);
	slope.OverlayTypeIndex = 6;
	slope.OverlayData = 2;
	Check("slope: ore on a slope does not grow", !slope.IncreaseTiberium(0, 1) && slope.OverlayData == 2);
	slope.SlopeIndex = 0;
	slope.OverlayTypeIndex = -1;
	slope.OverlayData = 0;

	// Growing: (6, 5) holds 6 units of the ore.
	CellClass & held = world.At(6, 5);
	held.OverlayTypeIndex = 6;
	held.OverlayData = 5;
	World::Forget();
	scenario.TiberiumGrowthEnabled = false;
	Check("grow: not with growth off", !held.IncreaseTiberium(0, 2) && held.OverlayData == 5);
	scenario.TiberiumGrowthEnabled = true;
	Check("grow: by the amount", held.IncreaseTiberium(0, 2) && held.OverlayData == 7);
	Check("grow: offered for spreading, not growing", ore.SpreadLogic.Count == 1 && CellOf(&oreQueues.SpreadNodes[0]).X == 6
		&& CellOf(&oreQueues.SpreadNodes[0]).Y == 5 && ore.GrowthLogic.Count == 0);
	Check("grow: redrawn, the radar not told", World::DirtyCount() == 1 && World::RadarCount() == 0
		&& Same(World::Dirty(0), Expected(held, DSurface::ViewBounds)));
	Check("grow: no new overlay", OverlayClass::Array.Count == overlaysBefore + 1);
	// Capped at the last frame: 9 + 5 is 11.
	held.OverlayData = 9;
	Check("grow: capped at NumFrames - 1", held.IncreaseTiberium(0, 5) && held.OverlayData == 11);
	// Full already.
	World::Forget();
	Check("grow: full", !held.IncreaseTiberium(0, 1) && held.OverlayData == 11 && World::DirtyCount() == 0);
	// One below full grows to full.
	held.OverlayData = 10;
	Check("grow: the last unit", held.IncreaseTiberium(0, 1) && held.OverlayData == 11);
	// A GrowthPercentage below 0.00001, or not a number, refuses.
	held.OverlayData = 5;
	ore.GrowthPercentage = 0.000009;
	Check("grow: too little growth", !held.IncreaseTiberium(0, 1) && held.OverlayData == 5);
	ore.GrowthPercentage = std::numeric_limits<double>::quiet_NaN();
	Check("grow: growth not a number", !held.IncreaseTiberium(0, 1) && held.OverlayData == 5);
	ore.GrowthPercentage = 0.00001;
	Check("grow: exactly 0.00001 grows", held.IncreaseTiberium(0, 1) && held.OverlayData == 6);
	ore.GrowthPercentage = 0.5;
	// Another ore on the cell: refused (its own checks pass first).
	held.OverlayTypeIndex = 17;
	held.OverlayData = 1;
	Check("grow: another ore", !held.IncreaseTiberium(0, 1) && held.OverlayData == 1);
	Check("grow: that ore by its own index", held.IncreaseTiberium(1, 1) && held.OverlayData == 2
		&& things.Blue.SpreadLogic.Count == 1);
	// The sum is a byte: 250 + 10 wraps to 4, below the cap of a 300-frame ore.
	held.OverlayTypeIndex = 6;
	held.OverlayData = 250;
	ore.NumFrames = 300;
	Check("grow: the byte sum wraps", held.IncreaseTiberium(0, 10) && held.OverlayData == 4);
	ore.NumFrames = 12;

	GroundType::Array[static_cast<int>(LandType::Clear)].Buildable = buildable;
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
	ore.GrowthLogic = TiberiumLogic{};
	ore.SpreadLogic = TiberiumLogic{};
	things.Blue.GrowthLogic = TiberiumLogic{};
	things.Blue.SpreadLogic = TiberiumLogic{};
	world.Reset();
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	worldPointer = &theWorld;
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
	things.Ore.GrowthPercentage = 0.5;
	things.Ore.SpreadPercentage = 0.5;
	things.Blue.ArrayIndex = 1;
	things.Blue.Image = &things.Overlays[16];
	things.Blue.NumImages = 4;
	things.Blue.NumFrames = 12;
	things.Blue.GrowthPercentage = 0.5;
	things.Blue.SpreadPercentage = 0.5;
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, things.OverlayItems, 0x20);
	TiberiumClass ** const savedOre = TiberiumClass::Array.Items;
	int const savedOreCount = TiberiumClass::Array.Count;
	TiberiumClass::Array.Items = things.OreItems;
	TiberiumClass::Array.Count = 2;

	TestScatterContent();
	TestIncreaseTiberium(things);

	TiberiumClass::Array.Items = savedOre;
	TiberiumClass::Array.Count = savedOreCount;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
