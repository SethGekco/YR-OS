// VERIFIES 0x4F4240 (GScreenClass::QueryInterface)
// VERIFIES 0x40D230 (GScreenClass::AddRef)
// VERIFIES 0x40D240 (GScreenClass::Release)
// VERIFIES 0x4F42A0 (GScreenClass::One_Time)
// VERIFIES 0x4F42D0 (GScreenClass::Init_Clear)
// VERIFIES 0x4F42E0 (GScreenClass::Init_IO)
// VERIFIES 0x4F4BB0 (GScreenClass::Update)
// VERIFIES 0x5659F0 (MapClass::Init_Clear)
// VERIFIES 0x565800 (MapClass::One_Time)
//
// Wave 14b, middle range: the GScreenClass part of the map object and
// MapClass's Init_Clear. Expected values by hand from the disassembly. The
// game's idle work (Game::CallBack 0x48D080, real since wave 19a) is seen
// at its in-game movie question (tests/w19l_callbackprobe.h; its first
// step, the audio service 0x406F70, is real since wave 19b and does
// nothing without a sound device); the probe notes what was done by each
// of the three calls.
#include "w19l_callbackprobe.h"

#include "map/mapclass.h"

#include "display/displayclass.h"
#include "game/globals.h"
#include "graphics/abuffer.h"
#include "graphics/zbuffer.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"

#include <cstdio>
#include <string>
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

MapClass & Map()
{
	static MapClass * const map = new MapClass;
	return *map;
}

void TestInterface()
{
	MapClass & map = Map();
	ClassID const unknown{0x00000000u, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
	ClassID const gameMap{0x96F02EC7u, 0x6FE8, 0x11D1, {0xB6, 0xFD, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	ClassID const persist{0x0000010Cu, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
	int marker = 0;
	void * out = &marker;
	Check("query: IUnknown", map.QueryInterface(unknown, &out) == 0 && out == &map);
	out = &marker;
	Check("query: IGameMap", map.QueryInterface(gameMap, &out) == 0 && out == &map);
	out = &marker;
	Check("query: another id, E_NOINTERFACE, out left", map.QueryInterface(persist, &out) == static_cast<long>(0x80004002u)
		&& out == &marker);
	// One byte off in the last group is another id.
	ClassID almost = gameMap;
	almost.Data4[7] = 0xD0;
	Check("query: the last byte counts", map.QueryInterface(almost, &out) == static_cast<long>(0x80004002u));
	Check("query: no out, E_POINTER", map.QueryInterface(unknown, nullptr) == static_cast<long>(0x80004003u));
	Check("add and release: 1, 1, nothing counted", map.AddRef() == 1 && map.AddRef() == 1 && map.Release() == 1
		&& map.Release() == 1);
}

void TestSlots()
{
	MapClass & map = Map();
	char gadget = 0;
	GadgetClass * const someList = reinterpret_cast<GadgetClass *>(&gadget);
	GadgetClass * const saved = DisplayClass::Buttons;

	DisplayClass::Buttons = someList;
	map.GScreenOneTime();
	Check("one time: the button list forgotten", DisplayClass::Buttons == nullptr);
	DisplayClass::Buttons = someList;
	map.GScreenInitIO();
	Check("init io: the button list forgotten", DisplayClass::Buttons == nullptr);
	DisplayClass::Buttons = saved;

	map.RedrawBitfield = 7;
	map.GScreenInitClear();
	Check("init clear: a full redraw (2)", map.RedrawBitfield == 2);
}

void TestShake()
{
	MapClass & map = Map();
	int const savedFrame = Unsorted::CurrentFrame;
	int const key = 0;
	Point2D const mouse{3, 4};

	// An odd frame: nothing.
	Unsorted::CurrentFrame = 11;
	map.ScreenShakeX = 5;
	map.ScreenShakeY = -3;
	map.GScreenUpdate(key, mouse);
	Check("shake: an odd frame, nothing", map.ScreenShakeX == 5 && map.ScreenShakeY == -3);

	// Even frames: each swings back past zero one smaller.
	Unsorted::CurrentFrame = 12;
	std::vector<int> xs;
	std::vector<int> ys;
	for (int i = 0; i < 6; ++i) {
		map.GScreenUpdate(key, mouse);
		xs.push_back(map.ScreenShakeX);
		ys.push_back(map.ScreenShakeY);
	}
	Check("shake: x 5 settles", xs == std::vector<int>{-4, 3, -2, 1, 0, 0});
	Check("shake: y -3 settles", ys == std::vector<int>{2, -1, 0, 0, 0, 0});
	// A large negative offset (the sign of -1 - x).
	map.ScreenShakeX = -100;
	map.ScreenShakeY = 1;
	map.GScreenUpdate(key, mouse);
	Check("shake: -100 to 99, 1 to 0", map.ScreenShakeX == 99 && map.ScreenShakeY == 0);
	map.ScreenShakeX = 0;
	map.ScreenShakeY = 0;
	Unsorted::CurrentFrame = savedFrame;
}

bool AllWords(void const * head, int count, unsigned short value)
{
	unsigned short const * const words = static_cast<unsigned short const *>(head);
	for (int i = 0; i < count; ++i) {
		if (words[i] != value) {
			return false;
		}
	}
	return true;
}

void TestInitClear()
{
	MapClass & map = Map();
	int const savedFrame = Unsorted::CurrentFrame;
	ZBuffer depth(RectangleStruct{0, 0, 4, 2});
	ABuffer alpha(RectangleStruct{0, 0, 4, 2});
	depth.Fill(0);
	alpha.Fill(0);
	ZBuffer * const savedDepth = ZBuffer::Instance;
	ABuffer * const savedAlpha = ABuffer::Instance;
	ZBuffer::Instance = &depth;
	ABuffer::Instance = &alpha;

	// What each idle call saw: the depth buffer filled, the alpha buffer
	// filled, the redraw mode back to 2.
	std::vector<std::string> seen;
	CallBackProbe::Probe idle([&]() {
		seen.push_back(std::string(AllWords(depth.BufferHead, 8, 0xFFFF) ? "Z" : "-")
			+ (AllWords(alpha.BufferHead, 8, 0x7F) ? "A" : "-") + (map.RedrawBitfield == 2 ? "R" : "-"));
	});

	map.RedrawBitfield = 1;
	map.LowestLevel = 4;
	map.Redraws = 9;
	Unsorted::CurrentFrame = 120;
	for (Crate & crate : map.Crates) {
		crate.Location = CellStruct{3, 3};
		crate.CrateTimer = CDTimerClass{};
	}
	// Running, 20 of its 50 frames gone: 30 left.
	map.Crates[0].CrateTimer.StartTime = 100;
	map.Crates[0].CrateTimer.TimeLeft = 50;
	// Running and run out: 0 left.
	map.Crates[1].CrateTimer.StartTime = 10;
	map.Crates[1].CrateTimer.TimeLeft = 50;
	// Stopped: as it was.
	map.Crates[2].CrateTimer.StartTime = -1;
	map.Crates[2].CrateTimer.TimeLeft = 77;
	// Exactly used up (elapsed == TimeLeft): 0.
	map.Crates[255].CrateTimer.StartTime = 70;
	map.Crates[255].CrateTimer.TimeLeft = 50;

	map.Init_Clear();
	Check("init clear: three idle calls, the steps in order", seen == std::vector<std::string>{"---", "ZA-", "ZAR"});
	Check("init clear: the buffers filled", AllWords(depth.BufferHead, 8, 0xFFFF) && AllWords(alpha.BufferHead, 8, 0x7F));
	bool nowhere = true;
	for (Crate const & crate : map.Crates) {
		nowhere = nowhere && crate.Location.X == 0 && crate.Location.Y == 0 && crate.CrateTimer.StartTime == -1;
	}
	Check("init clear: every crate nowhere, its timer stopped", nowhere);
	Check("init clear: what was left kept", map.Crates[0].CrateTimer.TimeLeft == 30 && map.Crates[1].CrateTimer.TimeLeft == 0
		&& map.Crates[2].CrateTimer.TimeLeft == 77 && map.Crates[255].CrateTimer.TimeLeft == 0
		&& map.Crates[3].CrateTimer.TimeLeft == 0);
	Check("init clear: lowest level unknown, no redraws", map.LowestLevel == 13 && map.Redraws == 0);

	// Without the buffers: the executable fills through null (a fault);
	// FIX MapClearNoBuffers leaves them alone and does the rest.
	if constexpr (Fixes::Enabled) {
		ZBuffer::Instance = nullptr;
		ABuffer::Instance = nullptr;
		map.LowestLevel = 2;
		seen.clear();
		map.Init_Clear();
		Check("init clear: no buffers, the rest done (fix)", seen.size() == 3 && map.LowestLevel == 13);
	}

	ZBuffer::Instance = savedDepth;
	ABuffer::Instance = savedAlpha;
	depth.ReleaseSurface();
	alpha.ReleaseSurface();
	Unsorted::CurrentFrame = savedFrame;
}

void TestOneTime()
{
	MapClass & map = Map();
	char gadget = 0;
	GadgetClass * const saved = DisplayClass::Buttons;
	DisplayClass::Buttons = reinterpret_cast<GadgetClass *>(&gadget);
	unsigned short dummy = 0;
	for (unsigned short *& zones : map.MovementZones) {
		zones = &dummy;
	}
	map.SubzoneTracking[1].AddItem(SubzoneTrackingStruct{});
	map.unknown_pointer_14 = nullptr;

	map.One_Time();
	Check("one time: the GScreen part's (buttons forgotten)", DisplayClass::Buttons == nullptr);
	Check("one time: the sizes", map.MaxWidth == 0x200 && map.MaxHeight == 0x200 && map.MaxNumCells == 0x40000);
	bool cleared = map.Cells.Capacity == 0x40000;
	for (int i = 0; cleared && i < map.Cells.Capacity; i += 0x1001) {
		cleared = map.Cells.Items[i] == nullptr;
	}
	Check("one time: the cell vector made, cleared", cleared);
	HashTable<unsigned, unsigned> const * const zones = map.unknown_pointer_14;
	bool shaped = zones != nullptr && zones->BucketCount == 0x100 && zones->BucketGrowthStep == 0x14
		&& zones->Buckets != nullptr;
	for (int i = 0; shaped && i < 0x100; ++i) {
		shaped = zones->Buckets[i].CapacityIncrement == 0x14 && zones->Buckets[i].Count == 0;
	}
	Check("one time: the zone connection table, 256 buckets growing by 20", shaped);
	// Bits 12..15 or-ed with bits 0..3.
	unsigned const key = 0x0003A005u;
	Check("one time: its hash function", zones != nullptr && zones->BucketHashFunction != nullptr
		&& zones->BucketHashFunction(key) == 0xFu && MapClass::ZoneConnectionHash(0x00011234u) == 0x5u);
	bool levels = true;
	for (int level = 0; level < 3; ++level) {
		HashTable<unsigned, SubzoneConnectionStruct> const * const table = map.unknown_80[level];
		levels = levels && table != nullptr && table->BucketCount == 0x100 && table->BucketGrowthStep == 0x14
			&& table->Buckets != nullptr && table->Buckets[255].CapacityIncrement == 0x14
			&& table->BucketHashFunction == &MapClass::ZoneConnectionHash && map.SubzoneTracking[level].Count == 0;
	}
	Check("one time: each level's table, its tracking emptied", levels);
	bool none = true;
	for (unsigned short * table : map.MovementZones) {
		none = none && table == nullptr;
	}
	Check("one time: the movement zone pointers cleared", none);

	// Again: the zone table kept, new level tables (the old ones not freed).
	HashTable<unsigned, SubzoneConnectionStruct> * const oldLevel = map.unknown_80[0];
	map.One_Time();
	Check("one time: a zone table there is kept", map.unknown_pointer_14 == zones);
	Check("one time: the level tables made anew", map.unknown_80[0] != oldLevel && map.unknown_80[0] != nullptr);
	delete[] oldLevel->Buckets;
	delete oldLevel;
	DisplayClass::Buttons = saved;
}

} // namespace

int main()
{
	TestInterface();
	TestSlots();
	TestShake();
	TestInitClear();
	TestOneTime();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
