// VERIFIES 0x7228B0 (TiberiumClass::RebuildSpreadQueue)
// VERIFIES 0x722AF0 (TiberiumClass::RegisterForSpread)
// VERIFIES 0x720B20 (ThemeClass::Queue)
// VERIFIES 0x746810 (UnitClass::Init)
// VERIFIES 0x746DB0 (UnitClass::IsDeployingOrUndeploying)
// VERIFIES 0x71D160 (TerrainClass::GetRenderDimensions)
// VERIFIES 0x638840 (TechnoClass::ForgetPlannedPath)
// VERIFIES 0x6378B0 (PlanningNodeClass::MarkPending)
// VERIFIES 0x633D30 (PlanningNodeClass::~PlanningNodeClass, the destructor itself)
// VERIFIES 0x6F2070 (TeamTypeClass::GetHouse)
// VERIFIES 0x6AF580 (SlaveManagerClass::SetOwner)
// VERIFIES 0x74EEE0 (VeinholeMonsterClass::Save)
// Expected values worked out by hand from the pseudocode and the
// disassembly; the random keys are checked against a second generator
// with the same seed, the map's cell order against the map's own
// iterator.
#include "fakes.h"

#include "audio/audiocontroller.h"
#include "audio/audiostream.h"
#include "cell/cellclass.h"
#include "event/eventclass.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "planning/planningtokenclass.h"
#include "runtime/priorityqueue.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"
#include "theme/themeclass.h"
#include "types/tiberiumclass.h"
#include "unittype/unittypeclass.h"
#include "platform/com.h"
#include "spawn/slavemanagerclass.h"
#include "team/teamtypeclass.h"
#include "terrain/veinholemonsterclass.h"
#include "rules/rulesclass.h"
#include "w18a_testqueue.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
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

ScenarioClass & TheScenario()
{
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	return scenario;
}

// --- TiberiumClass -------------------------------------------------------

CellStruct CellOf(PriorityQueueNode const * node)
{
	return CellStruct{static_cast<short>(node->Unknown00 & 0xFFFF), static_cast<short>((node->Unknown00 >> 16) & 0xFFFF)};
}

void TestTiberium()
{
	ScenarioClass & scenario = TheScenario();
	unsigned const savedFlags = scenario.SpecialFlags;
	int const savedFrame = Unsorted::CurrentFrame;
	MapClass & map = MapClass::Instance;
	CellClass ** const savedCells = map.Cells.Items;
	int const savedCapacity = map.Cells.Capacity;
	RectangleStruct const savedRect = map.MapRect;

	// A map 4 wide and 4 high (SurfaceDataCount 64) with cells for every
	// position the iterator reaches before it runs off the block.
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

	// One ore: overlay type `oreType`; another overlay that is no ore.
	int const base = OverlayTypeClass::Array.Count;
	static OverlayTypeClass rock, oreType, gemType;
	rock.ArrayIndex = base;
	oreType.ArrayIndex = base + 1;
	gemType.ArrayIndex = base + 2;
	oreType.Tiberium = true;
	gemType.Tiberium = true;
	for (OverlayTypeClass * type : {&rock, &oreType, &gemType}) {
		OverlayTypeClass::Array.AddItem(type);
	}
	static TiberiumClass ore, gems;
	ore.ArrayIndex = 0;
	ore.Image = &oreType;
	ore.NumImages = 1;
	ore.SpreadPercentage = 0.5;
	gems.ArrayIndex = 1;
	gems.Image = &gemType;
	gems.NumImages = 1;
	gems.SpreadPercentage = 0.5;
	static TiberiumClass * list[2] = {&ore, &gems};
	TiberiumClass ** const savedItems = TiberiumClass::Array.Items;
	int const savedCount = TiberiumClass::Array.Count;
	TiberiumClass::Array.Items = list;
	TiberiumClass::Array.Count = 2;
	scenario.SpecialFlags = static_cast<unsigned>(ScenarioFlag::TiberiumSpreads);

	// The spread bookkeeping: a queue for 8 nodes, 64 cell bytes, 16
	// node slots.
	TestQueue queue{};
	PriorityQueueNode * heap[9] = {};
	queue.Capacity = 9;
	queue.Nodes = heap;
	PriorityQueueNode nodes[64] = {};
	bool bytes[64] = {};
	ore.SpreadLogic.Queue = &queue;
	ore.SpreadLogic.Nodes = nodes;
	ore.SpreadLogic.CellIndexesWithTiberium = bytes;

	// Ore on (3, 3), (4, 2) and (5, 5); gems on (2, 4); ore that cannot
	// spread (on a slope) on (4, 4); a plain overlay on (3, 4).
	auto Put = [&storage](int x, int y, int overlay, int amount) -> CellClass & {
		CellClass & cell = storage[static_cast<std::size_t>(y * 16 + x)];
		cell.OverlayTypeIndex = overlay;
		cell.OverlayData = static_cast<unsigned char>(amount);
		return cell;
	};
	Put(3, 3, base + 1, 3);
	Put(4, 2, base + 1, 3);
	Put(5, 5, base + 1, 3);
	Put(2, 4, base + 2, 3);
	Put(4, 4, base + 1, 3).SlopeIndex = 2;
	Put(3, 4, base, 3);

	// The order in which the map hands out the ore cells.
	std::vector<CellStruct> expected;
	map.CellIteratorReset();
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) {
		if (cell->OverlayTypeIndex == base + 1 && cell->SlopeIndex == 0) {
			expected.push_back(cell->MapCoords);
		}
	}
	CheckIs("the iterator reaches the three ore cells", static_cast<long long>(expected.size()), 3);

	// Stale state: a count, queue entries and cell bytes to be emptied.
	ore.SpreadLogic.Count = 7;
	queue.Count = 2;
	heap[0] = &nodes[40];
	heap[1] = &nodes[41];
	heap[2] = &nodes[42];
	heap[3] = &nodes[43]; // past Count: left alone by the emptying, overwritten by the third insert
	heap[8] = &nodes[44]; // never touched
	std::memset(bytes, 1, sizeof bytes);
	ore.RebuildSpreadQueue();
	CheckIs("rebuild: three nodes used", ore.SpreadLogic.Count, 3);
	CheckIs("rebuild: three in the queue", queue.Count, 3);
	Check("rebuild: the queue's slot 0 was nulled, slot 8 not touched", heap[0] == nullptr && heap[8] == &nodes[44]);
	bool order = expected.size() == 3;
	for (std::size_t i = 0; order && i < 3; ++i) {
		CellStruct const got = CellOf(&nodes[i]);
		order = got.X == expected[i].X && got.Y == expected[i].Y && nodes[i].Key == 0.0f;
	}
	Check("rebuild: the cells in the map's order, key 0", order);
	// Equal keys do not climb: the heap is in insertion order.
	Check("rebuild: the heap in insertion order", heap[1] == &nodes[0] && heap[2] == &nodes[1] && heap[3] == &nodes[2]);
	Check("rebuild: the highest and lowest node", queue.LMost == &nodes[2] && queue.RMost == nullptr);
	int set = 0;
	for (bool byte : bytes) {
		set += byte ? 1 : 0;
	}
	CheckIs("rebuild: only the ore cells' bytes are set", set, 3);
	// (3, 3): (3 - 5 + 3) * 4 + ((3 - 3 - 1 + 4) >> 1) = 5; (4, 2): 4 + 2 = 6; (5, 5): 20 + 1 = 21.
	Check("rebuild: the bytes by surface index", bytes[5] && bytes[6] && bytes[21]);

	// RegisterForSpread: a cell that cannot spread, and one already
	// queued, change nothing.
	scenario.Random = Randomizer(4242u);
	Randomizer twin(4242u);
	Unsorted::CurrentFrame = 1000;
	CellStruct const slope{4, 4};
	ore.RegisterForSpread(&slope);
	CellStruct const queued{3, 3};
	ore.RegisterForSpread(&queued);
	Check("register: a slope and a queued cell are refused", ore.SpreadLogic.Count == 3 && queue.Count == 3);
	// A new ore cell: key = this frame + |draw| % 50.
	Put(6, 3, base + 1, 3);
	CellStruct const fresh{6, 3};
	queue.RMost = &nodes[63]; // so that the lowest address is tracked
	ore.RegisterForSpread(&fresh);
	int draw = twin.Random();
	if (draw < 0) {
		draw = -draw;
	}
	float const key = static_cast<float>(draw % 50 + 1000);
	Check("register: the node", ore.SpreadLogic.Count == 4 && CellOf(&nodes[3]).X == 6 && CellOf(&nodes[3]).Y == 3
		&& nodes[3].Key == key);
	// A key above the others stays at the bottom of the heap.
	Check("register: queued at the bottom", queue.Count == 4 && heap[4] == &nodes[3] && heap[1] == &nodes[0]);
	Check("register: the lowest node address follows", queue.RMost == &nodes[3] && queue.LMost == &nodes[3]);
	// (6, 3): (6 - 5 + 3) * 4 + ((6 - 3 - 1 + 4) >> 1) = 16 + 3 = 19.
	Check("register: the cell's byte", bytes[19]);
	Check("register: one draw", scenario.Random.Random() == twin.Random());

	// A smaller key climbs to the top.
	Put(5, 4, base + 1, 3);
	CellStruct const early{5, 4};
	Unsorted::CurrentFrame = -500; // the key is negative: below the zeros
	ore.RegisterForSpread(&early);
	Check("register: a smaller key climbs to the top", queue.Count == 5 && heap[1] == &nodes[4] && heap[2] == &nodes[0]
		&& heap[5] == &nodes[1]);
	Unsorted::CurrentFrame = 1000;

	// A full queue takes no node, but the node slot and the byte are used.
	queue.Capacity = 6; // Count + 1 is not below it
	Put(6, 4, base + 1, 3);
	CellStruct const late{6, 4};
	ore.RegisterForSpread(&late);
	// (6, 4): (6 - 5 + 4) * 4 + ((6 - 4 - 1 + 4) >> 1) = 20 + 2 = 22.
	Check("register: a full queue takes nothing", queue.Count == 5 && ore.SpreadLogic.Count == 6 && bytes[22]);
	queue.Capacity = 9;

	// When fewer than 20 node slots would be left (Count >= 64 - 20) the
	// queue is built afresh first: the six ore cells that can spread now
	// (the three first ones, (6, 3), (5, 4), (6, 4)) plus the new one.
	ore.SpreadLogic.Count = 44;
	Put(7, 3, base + 1, 3);
	CellStruct const more{7, 3};
	ore.RegisterForSpread(&more);
	CheckIs("register: rebuilt first, then the new node", ore.SpreadLogic.Count, 7);
	CheckIs("register: the rebuilt queue", queue.Count, 7);
	// One below the limit does not rebuild.
	ore.SpreadLogic.Count = 43;
	queue.Count = 0;
	Put(7, 4, base + 1, 3);
	CellStruct const last{7, 4};
	ore.RegisterForSpread(&last);
	Check("register: 43 nodes do not rebuild", ore.SpreadLogic.Count == 44 && queue.Count == 1);

	ore.SpreadLogic.Queue = nullptr;
	ore.SpreadLogic.Nodes = nullptr;
	ore.SpreadLogic.CellIndexesWithTiberium = nullptr;
	ore.SpreadLogic.Count = 0;
	while (OverlayTypeClass::Array.Count > base) {
		OverlayTypeClass::Array.RemoveItem(OverlayTypeClass::Array.Count - 1);
	}
	TiberiumClass::Array.Items = savedItems;
	TiberiumClass::Array.Count = savedCount;
	map.Cells.Items = savedCells;
	map.Cells.Capacity = savedCapacity;
	map.MapRect = savedRect;
	scenario.SpecialFlags = savedFlags;
	Unsorted::CurrentFrame = savedFrame;
}

// --- ThemeClass ----------------------------------------------------------

int Locks = 0;
int Unlocks = 0;
int Stops = 0;
void CountLock(AudioChannelTag *) { ++Locks; }
void CountUnlock(AudioChannelTag *) { ++Unlocks; }
void CountStop(AudioChannelTag *) { ++Stops; }

void TestTheme()
{
	AudioDeviceTag * const savedDevice = Audio::Device;
	bool const savedScores = ThemeClass::ScoresPresent;
	bool const savedOff = ThemeClass::MusicOff;
	static int deviceStorage = 0;
	AudioDeviceTag * const device = reinterpret_cast<AudioDeviceTag *>(&deviceStorage);
	static AudioDriverTag driver;
	driver.Lock = CountLock;
	driver.Unlock = CountUnlock;
	driver.Stop = CountStop;
	static AudioChannelTag channel;
	channel.Driver = &driver;
	static AudioStream stream;
	stream.Channel = &channel;
	ThemeClass theme{};
	theme.LastTheme = 3;
	theme.QueuedTheme = 99;

	// The three switches: nothing at all, not even the queued number.
	ThemeClass::ScoresPresent = false;
	Audio::Device = device;
	ThemeClass::MusicOff = false;
	theme.Queue(5);
	CheckIs("queue: no music files", theme.QueuedTheme, 99);
	ThemeClass::ScoresPresent = true;
	Audio::Device = nullptr;
	theme.Queue(5);
	CheckIs("queue: no sound device", theme.QueuedTheme, 99);
	Audio::Device = device;
	ThemeClass::MusicOff = true;
	theme.Queue(5);
	CheckIs("queue: music switched off", theme.QueuedTheme, 99);
	ThemeClass::MusicOff = false;

	// Without a stream only the number is noted.
	theme.Queue(5);
	Check("queue: noted", theme.QueuedTheme == 5 && !theme.IsFading);

	// A playing stream is told to fade out.
	theme.Stream = &stream;
	stream.Flags = 1;
	stream.Busy = 0;
	channel.Flags = 1;
	channel.Levels.Volume.Current = 0x40000000;
	channel.Levels.Volume.Target = 0x40000000;
	theme.Queue(6);
	Check("queue: a playing stream fades out", theme.QueuedTheme == 6 && theme.IsFading && channel.Levels.Volume.Target == 0
		&& Stops == 0);
	// Still fading: not halted, told to fade again.
	theme.Queue(7);
	Check("queue: while it fades nothing is halted", theme.QueuedTheme == 7 && theme.IsFading && Stops == 0);
	// The fade is done (the level reached its target): the stream is
	// halted first. It still counts as playing here, so the fade is asked
	// for again.
	channel.Levels.Volume.Current = 0;
	theme.Queue(8);
	Check("queue: a finished fade halts the stream", Stops == 1 && Locks == 1 && Unlocks == 1 && theme.IsFading);
	// -1, -2 and the last theme only note the number.
	Stops = 0;
	for (int index : {-1, -2, 3}) {
		theme.IsFading = true;
		theme.Queue(index);
		if (theme.QueuedTheme != index || Stops != 0) {
			std::printf("FAIL queue: index %d only noted\n", index);
			++failures;
		}
	}
	// A stream that does not play: nothing is faded, the flag is left.
	theme.IsFading = false;
	stream.Flags = 0;
	channel.Levels.Volume.Target = 0x1234;
	theme.Queue(9);
	Check("queue: a silent stream", theme.QueuedTheme == 9 && !theme.IsFading && channel.Levels.Volume.Target == 0x1234);

	Audio::Device = savedDevice;
	ThemeClass::ScoresPresent = savedScores;
	ThemeClass::MusicOff = savedOff;
}

// --- UnitClass -----------------------------------------------------------

void TestUnit()
{
	static HouseTypeClass country;
	static HouseClass house;
	house.Type = &country;
	static UnitTypeClass type, veteranType;
	FakeUnit unit;

	// Deploying or undeploying.
	Check("deploying: neither", !unit.IsDeployingOrUndeploying());
	unit.Deploying = true;
	Check("deploying: deploying", unit.IsDeployingOrUndeploying());
	unit.Deploying = false;
	unit.Undeploying = true;
	Check("deploying: undeploying", unit.IsDeployingOrUndeploying());
	unit.Undeploying = false;
	unit.Deployed = true;
	Check("deploying: deployed is neither", !unit.IsDeployingOrUndeploying());
	unit.Deployed = false;

	// Init: nothing of the unit's own without a type.
	unit.Type = nullptr;
	unit.Owner = nullptr;
	unit.CurrentWeaponNumber = 5;
	unit.UnitClass::Init();
	Check("init: no type", !unit.Veterancy.IsVeteran() && unit.CurrentWeaponNumber == 5);

	// A plain type of a plain owner: no rank.
	unit.Type = &type;
	unit.Owner = &house;
	unit.UnitClass::Init();
	Check("init: a plain unit", !unit.Veterancy.IsVeteran());
	// Without an owner the type alone decides nothing.
	unit.Owner = nullptr;
	type.Trainable = true;
	unit.UnitClass::Init();
	Check("init: no owner", !unit.Veterancy.IsVeteran());

	// The country's veteran units.
	unit.Owner = &house;
	country.VeteranUnits.AddItem(&veteranType);
	type.Trainable = false;
	unit.UnitClass::Init();
	Check("init: another type is the veteran one", !unit.Veterancy.IsVeteran());
	country.VeteranUnits.AddItem(&type);
	unit.UnitClass::Init();
	Check("init: a veteran type starts veteran", unit.Veterancy.IsVeteran());
	country.VeteranUnits.Count = 0;
	unit.Veterancy = VeterancyStruct();

	// An infiltrated war factory: trainable land units.
	house.WarFactoryInfiltrated = true;
	type.Trainable = false;
	unit.UnitClass::Init();
	Check("init: infiltrated, not trainable", !unit.Veterancy.IsVeteran());
	type.Trainable = true;
	type.Naval = true;
	unit.UnitClass::Init();
	Check("init: infiltrated, naval", !unit.Veterancy.IsVeteran());
	type.Naval = false;
	unit.UnitClass::Init();
	Check("init: infiltrated, trainable land unit", unit.Veterancy.IsVeteran());
	house.WarFactoryInfiltrated = false;
	unit.Veterancy = VeterancyStruct();

	// A gunner type starts on weapon 0.
	type.Gunner = true;
	unit.CurrentWeaponNumber = 5;
	unit.UnitClass::Init();
	CheckIs("init: a gunner type picks weapon 0", unit.CurrentWeaponNumber, 0);
	type.Gunner = false;
	unit.CurrentWeaponNumber = 5;
	unit.UnitClass::Init();
	CheckIs("init: another type keeps its weapon", unit.CurrentWeaponNumber, 5);
	unit.Type = nullptr;
	unit.Owner = nullptr;
}

// --- TerrainClass --------------------------------------------------------

struct ShapeFile
{
	short Type;
	short Width;
	short Height;
	short Frames;
	struct Frame
	{
		short X, Y, Width, Height;
		unsigned Flags;
		unsigned Color;
		unsigned Reserved;
		unsigned Offset;
	} Headers[4];
};

void TestTerrain()
{
	TacticalClass * const savedTactical = TacticalClass::Instance;
	static TacticalClass tactical{};
	TacticalClass::Instance = &tactical;
	tactical.TacticalPos = Point2D{100, 40};
	static TerrainTypeClass type;
	FakeTerrain tree;
	tree.Type = &type;
	tree.unknown_rect_D0 = RectangleStruct{0, 0, 500, 300}; // the point Unlimbo noted: (500, 300)

	// No shape: the empty rectangle.
	type.Image = nullptr;
	RectangleStruct rect{9, 9, 9, 9};
	Check("terrain: answers its argument", tree.TerrainClass::GetRenderDimensions(&rect) == &rect);
	Check("terrain: no shape", rect.X == 0 && rect.Y == 0 && rect.Width == 0 && rect.Height == 0);

	// A 40 x 30 shape of 4 frames: frame 0 at (4, 6) 10 x 8, the middle
	// frame (2) at (2, 9) 20 x 10. Joined: x 2, y 6; the middle reaches
	// further right (22 against 14) and down (19 against 14): 22 - 2 + 1
	// = 21 wide and 19 - 6 + 1 = 14 high (the union's extra pixel).
	static ShapeFile shape{};
	shape.Width = 40;
	shape.Height = 30;
	shape.Frames = 4;
	shape.Headers[0] = ShapeFile::Frame{4, 6, 10, 8, 0, 0, 0, 0};
	shape.Headers[2] = ShapeFile::Frame{2, 9, 20, 10, 0, 0, 0, 0};
	type.Image = reinterpret_cast<SHPStruct *>(&shape);
	tree.TerrainClass::GetRenderDimensions(&rect);
	// x: 2 - 40 / 2 + (500 - 100) = 382; y: 6 - 30 / 2 + (300 - 40) = 251.
	Check("terrain: both frames joined, moved to the view", rect.X == 382 && rect.Y == 251 && rect.Width == 21
		&& rect.Height == 14);
	// An empty first frame: the middle frame alone.
	shape.Headers[0] = ShapeFile::Frame{4, 6, 0, 8, 0, 0, 0, 0};
	tree.TerrainClass::GetRenderDimensions(&rect);
	Check("terrain: an empty first frame", rect.X == 2 - 20 + 400 && rect.Y == 9 - 15 + 260 && rect.Width == 20
		&& rect.Height == 10);
	// An empty middle frame: the first alone. Odd sizes halve toward zero.
	shape.Headers[0] = ShapeFile::Frame{4, 6, 10, 8, 0, 0, 0, 0};
	shape.Headers[2] = ShapeFile::Frame{2, 9, 20, 0, 0, 0, 0, 0};
	shape.Width = 41;
	shape.Height = 31;
	tree.TerrainClass::GetRenderDimensions(&rect);
	Check("terrain: an empty middle frame", rect.X == 4 - 20 + 400 && rect.Y == 6 - 15 + 260 && rect.Width == 10
		&& rect.Height == 8);
	// Without a view the corner counts as (0, 0).
	TacticalClass::Instance = nullptr;
	tree.TerrainClass::GetRenderDimensions(&rect);
	Check("terrain: no view", rect.X == 4 - 20 + 500 && rect.Y == 6 - 15 + 300);

	type.Image = nullptr;
	tree.Type = nullptr;
	TacticalClass::Instance = savedTactical;
}

// --- Planning ------------------------------------------------------------

EventClass * NewPacket(unsigned char seed)
{
	unsigned char * const bytes = static_cast<unsigned char *>(::operator new(sizeof(EventClass)));
	std::memset(bytes, seed, sizeof(EventClass));
	return reinterpret_cast<EventClass *>(bytes);
}

PlanningMemberClass * NewMember(TechnoClass * owner, unsigned char seed)
{
	PlanningMemberClass * const member = new PlanningMemberClass;
	member->Owner = owner;
	member->Packet = NewPacket(seed);
	return member;
}

void TestPlanning()
{
	int const savedMode = SessionClass::Instance.GameMode;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	SessionClass::Instance.GameMode = 3; // not a campaign: only the player's own house is controlled
	HouseClass::CurrentPlayer = nullptr;
	static HouseClass house;
	house.ArrayIndex = 2;
	static FakeTechno techno, other;
	techno.Owner = &house;
	other.Owner = &house;
	int const plannedBefore = PlanningTokenClass::PlannedTechnos.Count;
	int const pendingBefore = PlanningNodeClass::PendingNodes.Count;
	int const list1Before = PlanningNodeClass::Unknown1.Count;
	int const list2Before = PlanningNodeClass::Unknown2.Count;

	// MarkPending: listed once.
	{
		PlanningNodeClass * const node = new PlanningNodeClass;
		node->MarkPending();
		Check("pending: listed", node->IsPending && PlanningNodeClass::PendingNodes.Count == pendingBefore + 1
			&& PlanningNodeClass::PendingNodes.Items[pendingBefore] == node);
		node->MarkPending();
		Check("pending: only once", PlanningNodeClass::PendingNodes.Count == pendingBefore + 1);
		// The destructor takes the node out of the three lists and the
		// three pointers.
		PlanningNodeClass::Unknown1.AddItem(node);
		PlanningNodeClass::Unknown2.AddItem(node);
		PlanningNodeClass::unknown_AC4CCC = node;
		PlanningNodeClass::unknown_AC4C38 = node;
		PlanningNodeClass::unknown_AC4BF0 = node;
		delete node;
		Check("node destructor: out of the lists", PlanningNodeClass::PendingNodes.Count == pendingBefore
			&& PlanningNodeClass::Unknown1.Count == list1Before && PlanningNodeClass::Unknown2.Count == list2Before);
		Check("node destructor: out of the pointers", PlanningNodeClass::unknown_AC4CCC == nullptr
			&& PlanningNodeClass::unknown_AC4C38 == nullptr && PlanningNodeClass::unknown_AC4BF0 == nullptr);
	}

	// ForgetPlannedPath without a token: nothing.
	techno.ForgetPlannedPath();

	// Three nodes: the first shared with another techno (it survives),
	// the second with a selected member on a branch that empties (the node
	// would be listed as pending, but it empties and dies), the third
	// plain.
	PlanningTokenClass * const token = new PlanningTokenClass(&techno);
	techno.SetPlanningToken(token);
	PlanningNodeClass * const n1 = new PlanningNodeClass;
	PlanningNodeClass * const n2 = new PlanningNodeClass;
	PlanningNodeClass * const n3 = new PlanningNodeClass;
	PlanningMemberClass * const stays = NewMember(&other, 0x40);
	PlanningMemberClass * const shared = NewMember(&techno, 0x10);
	n1->PlanningMembers.AddItem(stays);
	n1->PlanningMembers.AddItem(shared);
	// On n1 both members share branch 0; the techno's is selected.
	PlanningBranchClass * const branch = new PlanningBranchClass;
	branch->MemberCount = 2;
	branch->unknown_74 = 6;
	n1->PlanningBranches.AddItem(branch);
	stays->Branch = 0;
	shared->Branch = 0;
	shared->Selected = true;
	n1->SelectedCount = 1;
	n1->unknown_B0 = 4;
	n1->unknown_B4 = 5;
	n2->PlanningMembers.AddItem(NewMember(&techno, 0x20));
	n3->PlanningMembers.AddItem(NewMember(&techno, 0x30));
	token->AddNode(n1);
	token->AddNode(n2);
	token->AddNode(n3);
	token->field_8C = 1;
	token->ClosedLoopNodeCount = 2;
	token->StepsToClosedLoop = 1;
	token->field_98 = true;
	token->field_99 = true;
	token->field_1C = true;
	PlanningNodeClass::Unknown1.AddItem(n2); // to see n2 and n3 die
	PlanningNodeClass::Unknown1.AddItem(n3);
	PlanningTokenClass::PlannedTechnos.AddItem(&techno);
	PlanningTokenClass::PlannedCount[2] = 3;

	techno.ForgetPlannedPath();
	Check("forget: the path is emptied", token->PlanningNodes.Count == 0 && token->field_8C == -1
		&& token->ClosedLoopNodeCount == -1 && token->StepsToClosedLoop == -1 && !token->field_98 && !token->field_99);
	Check("forget: the wait flag is not this function's", token->field_1C);
	Check("forget: the token stays", techno.GetPlanningToken() == token && token->OwnerUnit == &techno);
	Check("forget: the shared node keeps the other member", n1->PlanningMembers.Count == 1
		&& n1->PlanningMembers.Items[0] == stays);
	Check("forget: its member was deselected", n1->SelectedCount == 0 && n1->unknown_B0 == -1);
	Check("forget: and taken off its branch", branch->MemberCount == 1 && branch->unknown_74 == -1 && n1->unknown_B4 == -1
		&& !n1->IsPending);
	Check("forget: the emptied nodes are destroyed", PlanningNodeClass::Unknown1.Count == list1Before);
	Check("forget: the planned lists drop", PlanningTokenClass::PlannedCount[2] == 2
		&& PlanningTokenClass::PlannedTechnos.Count == plannedBefore);

	// A branch that empties lists the node as pending (the node itself
	// survives through the other techno's member).
	PlanningMemberClass * const again = NewMember(&techno, 0x50);
	again->Branch = 0;
	n1->PlanningMembers.AddItem(again);
	branch->MemberCount = 1; // only `again` counts on it now
	stays->Branch = -1;
	token->AddNode(n1);
	PlanningTokenClass::PlannedTechnos.AddItem(&techno);
	// The player's own house counts under the player's index.
	static HouseClass player;
	player.ArrayIndex = 6;
	HouseClass::CurrentPlayer = &house;
	PlanningTokenClass::PlannedCount[2] = 0; // not lowered below 0
	techno.ForgetPlannedPath();
	Check("forget: an emptied branch lists the node as pending", branch->MemberCount == 0 && n1->IsPending
		&& PlanningNodeClass::PendingNodes.Count == pendingBefore + 1);
	Check("forget: the count stops at 0", PlanningTokenClass::PlannedCount[2] == 0
		&& PlanningTokenClass::PlannedTechnos.Count == plannedBefore);

	// A token without nodes: the lists are left alone.
	PlanningTokenClass::PlannedCount[2] = 5;
	token->field_8C = 7;
	techno.ForgetPlannedPath();
	Check("forget: no nodes, the count stays", PlanningTokenClass::PlannedCount[2] == 5 && token->field_8C == -1);
	PlanningTokenClass::PlannedCount[2] = 0;

	// Tidy up: the surviving node with its member and branch.
	::operator delete(stays->Packet);
	delete stays;
	n1->PlanningMembers.Count = 0;
	delete n1; // frees the branch
	Check("tidy: the pending list is back", PlanningNodeClass::PendingNodes.Count == pendingBefore);
	techno.SetPlanningToken(nullptr);
	token->OwnerUnit = nullptr;
	delete token;
	SessionClass::Instance.GameMode = savedMode;
	HouseClass::CurrentPlayer = savedPlayer;
}

// --- TeamTypeClass, SlaveManagerClass, VeinholeMonsterClass -------------

struct CountingStream : IStream
{
	long OPENYR_SYSTEM_CALL Read(void *, unsigned long, unsigned long * read) override
	{
		if (read != nullptr) {
			*read = 0;
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL Write(void const *, unsigned long count, unsigned long * written) override
	{
		Total += count;
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	unsigned long Total = 0;
};

void TestSmall()
{
	ScenarioClass & scenario = TheScenario();
	// GetHouse: the owner; else the house of a multiplayer slot.
	static HouseClass owner, slotHouse;
	static TeamTypeClass type;
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	static HouseClass * houses[2] = {&owner, &slotHouse};
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 2;
	for (int & index : scenario.HouseIndices) {
		index = -1;
	}
	scenario.HouseIndices[3] = 1; // slot 3 (0x117E) is houses[1]
	type.Owner = &owner;
	type.idxHouse = 0x117E;
	Check("team house: the owner first", type.GetHouse() == &owner);
	type.Owner = nullptr;
	Check("team house: the multiplayer slot", type.GetHouse() == &slotHouse);
	type.idxHouse = 0x117B; // nobody plays slot 0
	Check("team house: an empty slot", type.GetHouse() == nullptr);
	type.idxHouse = 1; // no slot number at all
	Check("team house: no slot number", type.GetHouse() == nullptr);
	type.idxHouse = -1;
	Check("team house: -1", type.GetHouse() == nullptr);
	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;

	// SetOwner: the manager moves with its slaves; the new owner's own
	// manager is told its owner died and deleted.
	{
		FakeTechno oldOwner, newOwner;
		FakeInfantry slave;
		SlaveManagerClass * const manager = new SlaveManagerClass;
		SlaveManagerClass * const replaced = new SlaveManagerClass;
		manager->Owner = &oldOwner;
		oldOwner.SlaveManager = manager;
		replaced->Owner = &newOwner;
		newOwner.SlaveManager = replaced;
		SlaveControl withSlave{};
		SlaveControl empty{};
		withSlave.Slave = &slave;
		slave.SlaveOwner = &oldOwner;
		SlaveControl * nodes[2] = {&empty, &withSlave};
		manager->SlaveNodes.Items = nodes;
		manager->SlaveNodes.Capacity = 2;
		manager->SlaveNodes.Count = 2;
		manager->SetOwner(&newOwner);
		Check("set owner: the old owner forgets the manager", oldOwner.SlaveManager == nullptr);
		Check("set owner: the new owner takes it", newOwner.SlaveManager == manager && manager->Owner == &newOwner);
		Check("set owner: the slaves follow", slave.SlaveOwner == &newOwner);
		// (The replaced manager was deleted by SetOwner.)
		// Back again: the old owner has no manager to replace.
		manager->SetOwner(&oldOwner);
		Check("set owner: to an owner without a manager", oldOwner.SlaveManager == manager && newOwner.SlaveManager == nullptr
			&& manager->Owner == &oldOwner && slave.SlaveOwner == &oldOwner);
		// Give the vector back before the manager's destructor frees
		// what it lists.
		manager->SlaveNodes.Items = nullptr;
		manager->SlaveNodes.Capacity = 0;
		manager->SlaveNodes.Count = 0;
		oldOwner.SlaveManager = nullptr;
		slave.SlaveOwner = nullptr;
		delete manager;
	}

	// The veinhole monster's Save: the object's address and 0x108 bytes
	// of image.
	{
		// The destructor looks at the 5 x 5 cells around the monster: a
		// map of empty cells (each the map's InvalidCell).
		std::vector<CellClass *> noCells(0x40000, nullptr);
		MapClass::Instance.Cells.Items = noCells.data();
		{
			VeinholeMonsterClass monster;
			CountingStream stream;
			monster.Dirty = true;
			Check("veinhole save: ok", monster.Save(&stream, 1) == 0 && !monster.Dirty);
			CheckIs("veinhole save: four bytes and the image", static_cast<long long>(stream.Total), 4 + 0x108);
			Check("veinhole save: without a stream", static_cast<int>(monster.Save(nullptr, 0)) == static_cast<int>(0x80004003u));
		}
		MapClass::Instance.Cells.Items = nullptr;
	}
}

} // namespace

int main()
{
	// The type destructors announce the death (wave 12t), and
	// RulesClass::PointerGotInvalid hears it: rules that outlive every
	// type, never deleted.
	RulesClass::Instance = new RulesClass;
	TestSmall();
	TestTiberium();
	TestTheme();
	TestUnit();
	TestTerrain();
	TestPlanning();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
