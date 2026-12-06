// Wave 26 (w26a11, middle range): the functions no caller reaches, out of
// line copies and small helpers. Expected values by hand from the
// disassembly; the band key's draw is the randomizer's next number (a copy
// of MapSeedRandomizer asked first).
// VERIFIES 0x5B3B10
// VERIFIES 0x5B3C00
// VERIFIES 0x5B3E90
// VERIFIES 0x5B4020
// VERIFIES 0x5B4050
// VERIFIES 0x5B4350
// VERIFIES 0x5AFC00
// VERIFIES 0x5AFF50
// VERIFIES 0x5B1E20
// VERIFIES 0x5BD560
// VERIFIES 0x5BDBC0
// VERIFIES 0x5BDC00
// VERIFIES 0x5BECC0
// VERIFIES 0x5A1190
// VERIFIES 0x5A80B0
// VERIFIES 0x5C00C0
// VERIFIES 0x5CAFB0
#include "display/displayclass.h"
#include "game/globals.h"
#include "graphics/matrix3dmath.h"
#include "graphics/motlib.h"
#include "graphics/shpstruct.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "locomotion/mechlocomotionclass.h"
#include "mapseed/mapseedclass.h"
#include "mapseed/mapseedrandom.h"
#include "mapseed/rmgcells.h"
#include "mapseed/rmgroads.h"
#include "mix/mixfileclass.h"
#include "movie/movie.h"
#include "movie/vqaplayer.h"
#include "platform/mmtimer.h"
#include "runtime/fpu.h"
#include "runtime/list.h"
#include "runtime/millisecondtimerclass.h"
#include "runtime/randomizer.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <new>
#include <sys/stat.h>
#include <type_traits>
#include <unistd.h>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

static_assert(!std::is_trivially_destructible_v<List<MixFileClass>>, "MIXes has an exit routine (0x5B3B10)");

void TestMix()
{
	// The directory order.
	int a = -5;
	int b = 7;
	Check("compare: less", MixFileClass::CompareIDs(&a, &b) == -1);
	Check("compare: more", MixFileClass::CompareIDs(&b, &a) == 1);
	Check("compare: same", MixFileClass::CompareIDs(&a, &a) == 0);

	// The cache tree: 10 at the root, 5 left (no data), 5 below it (data),
	// 20 right.
	int data = 0;
	MixFileClass::CacheNode deep{nullptr, nullptr, 5, &data};
	MixFileClass::CacheNode left{&deep, nullptr, 5, nullptr};
	MixFileClass::CacheNode right{nullptr, nullptr, 20, &data};
	MixFileClass::CacheNode root{&left, &right, 10, &data};
	Check("cache find: root", MixFileClass::CacheFind(10, &root) == &root);
	Check("cache find: past the node without data", MixFileClass::CacheFind(5, &root) == &deep);
	Check("cache find: right", MixFileClass::CacheFind(20, &root) == &right);
	Check("cache find: none", MixFileClass::CacheFind(7, &root) == nullptr && MixFileClass::CacheFind(7, nullptr) == nullptr);
	MixFileClass::CacheForget(5, &root);
	Check("cache forget", deep.Data == nullptr && left.Data == nullptr && root.Data == &data);
	MixFileClass::CacheForget(7, &root);
	MixFileClass::CacheForget(7, nullptr);
	Check("cache forget: none", root.Data == &data && right.Data == &data);

	// An archive in a folder (old format: one file of 4 bytes).
	mkdir("sub", 0755);
	{
		std::ofstream out("sub/W26A11_A.MIX", std::ios::binary);
		char const bytes[22] = {1, 0, 4, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 'a', 'b', 'c', 'd'};
		out.write(bytes, sizeof bytes);
	}
	MixFileClass * const mix = new MixFileClass("sub/W26A11_A.MIX", nullptr);
	Check("finder: by the base name", MixFileClass::Finder("w26a11_a.mix") == mix);
	Check("finder: not by the path", MixFileClass::Finder("sub/W26A11_A.MIX") == nullptr);
	Check("finder: none", MixFileClass::Finder("other.mix") == nullptr);
	mix->Buffer = ::operator new(16);
	mix->BufferAllocated = true;
	Check("free: found", MixFileClass::Free("W26A11_A.mix") && mix->Buffer == nullptr && !mix->BufferAllocated);
	Check("free: none", !MixFileClass::Free("other.mix"));
	delete mix;

	// The list's destructor (the exit routine's body): the nodes unlinked.
	GenericNode node;
	{
		List<MixFileClass> list;
		list.AddTail(&node);
		Check("list: linked", IsLinked(&node));
	}
	Check("list: unlinked by the destructor", node.Next() == nullptr && node.Prev() == nullptr);
}

void TestSmall()
{
	Matrix3D from;
	float * const f = reinterpret_cast<float *>(&from);
	for (int i = 0; i < 12; ++i) {
		f[i] = static_cast<float>(i) + 0.5f;
	}
	Matrix3D to;
	Check("matrix copy", Matrix3D_Copy(&to, &from) == &to && std::memcmp(&to, &from, sizeof to) == 0);

	delete new MechLocomotionClass(); // the deleting destructor runs 0x5AFF50's body
	Check("mech destructor", true);

	// The timer's destructor gives the resolution back when the clock is
	// not 1.0.
	static int ends = 0;
	static unsigned lastPeriod = 0;
	Platform::TimeEndPeriodHandler = [](unsigned period) -> unsigned {
		++ends;
		lastPeriod = period;
		return 0;
	};
	{
		alignas(MillisecondTimerClass) unsigned char space[sizeof(MillisecondTimerClass)];
		MillisecondTimerClass * const timer = new (space) MillisecondTimerClass;
		timer->TicksPerMillisecond = 1.0;
		timer->~MillisecondTimerClass();
		Check("timer: 1.0, nothing", ends == 0);
		MillisecondTimerClass * const other = new (space) MillisecondTimerClass;
		other->TicksPerMillisecond = 3579.545;
		other->~MillisecondTimerClass();
		Check("timer: given back", ends == 1 && lastPeriod == 1);
	}
	Platform::TimeEndPeriodHandler = nullptr;

	MillisecondTimerClass::StampLow = 0;
	MillisecondTimerClass::StampHigh = 0;
	MillisecondTimerClass::Stamp();
	Check("stamp", MillisecondTimerClass::StampLow != 0 || MillisecondTimerClass::StampHigh != 0);

	MotLib const empty;
	Check("motlib: empty", !empty.LoadedFailed && empty.LayerCount == 0 && empty.FrameCount == 0 && empty.Matrixes == nullptr);

	// The cursor's frame: the first frame (the minimap's when it has one)
	// plus the current frame.
	DisplayClass & display = DisplayClass::Instance;
	display.MouseCursorCurrentFrame = 5;
	bool framesOk = true;
	for (int i = 0; i < 86; ++i) {
		DisplayClass::MouseCursor const & entry = DisplayClass::Cursors[i];
		int const mini = entry.MiniFrame != -1 ? entry.MiniFrame : entry.Frame;
		framesOk = framesOk && display.MouseCursorFrame(i, false) == entry.Frame + 5
			&& display.MouseCursorFrame(i, true) == mini + 5;
	}
	Check("cursor frame", framesOk);

	// The hot spot over a 31 x 20 shape.
	SHPStruct shape{};
	shape.Width = 31;
	shape.Height = 20;
	SHPStruct * const saved = DisplayClass::MouseShape;
	DisplayClass::MouseShape = &shape;
	bool hotOk = true;
	for (int i = 0; i < 86; ++i) {
		DisplayClass::MouseCursor const & entry = DisplayClass::Cursors[i];
		int const x = entry.HotX == 0x3039 ? 15 : entry.HotX == 0xD431 ? 31 : 0;
		int const y = entry.HotY == 0x3039 ? 10 : entry.HotY == 0xD431 ? 20 : 0;
		Point2D hot{-1, -1};
		hotOk = hotOk && MapClass::MouseCursorHotSpot(&hot, i) == &hot && hot.X == x && hot.Y == y;
	}
	DisplayClass::MouseShape = saved;
	Check("cursor hot spot", hotOk);

	// The table made symmetric from below the diagonal.
	static unsigned char table[0x10000];
	for (int i = 0; i < 0x10000; ++i) {
		table[i] = static_cast<unsigned char>(i * 7 + (i >> 8));
	}
	static unsigned char before[0x10000];
	std::memcpy(before, table, sizeof table);
	Game::Mirror_Table(table);
	bool mirrorOk = true;
	for (int row = 0; row < 0x100; ++row) {
		for (int col = 0; col < 0x100; ++col) {
			unsigned char const want = col > row ? before[col * 0x100 + row] : before[row * 0x100 + col];
			mirrorOk = mirrorOk && table[row * 0x100 + col] == want;
		}
	}
	Check("mirror table", mirrorOk);

	// A player without a movie, and none: nothing.
	VQAPlayer::Pause(nullptr);
	Check("vqa pause: none", true);
}

double Draw()
{
	Randomizer copy = MapSeedRandomizer;
	return FPU::Chop_Multiply(static_cast<double>(static_cast<unsigned>(copy.Random())), 2.3283064370807974e-10);
}

void TestGenerator()
{
	CellStruct const from{0, 0};
	CellStruct const east{1, 0};
	CellStruct const south{0, 3};
	double draw = Draw();
	double key = RMG::BandKey(&from, &east, 0.0);
	Check("band key: straight on", key == FPU::Chop_Multiply(draw, 2.0));
	draw = Draw();
	key = RMG::BandKey(&from, &south, 0.0);
	Check("band key: dx 0 is pi / 2", key == FPU::Chop_Add(FPU::Chop_Multiply(draw, 2.0), FPU::Chop_Multiply(1.5707963267948966, 1.5)));
	draw = Draw();
	key = RMG::BandKey(&from, &east, 7.0);
	double const folded = FPU::Chop_Subtract(7.0, 6.283185307179586);
	Check("band key: folded", key == FPU::Chop_Add(FPU::Chop_Multiply(draw, 2.0), FPU::Chop_Multiply(folded, 1.5)));
	draw = Draw();
	key = RMG::BandKey(&from, &east, 4.0);
	Check("band key: past pi", key == FPU::Chop_Add(FPU::Chop_Multiply(draw, 2.0),
		FPU::Chop_Multiply(FPU::Chop_Subtract(6.283185307179586, 4.0), 1.5)));

	// No roads wanted (UrbanPresence 0: (0 + 0.49) * 2 truncates to 0):
	// only the road pieces' tiles are set, and nothing is drawn.
	int const savedCurve = IsometricTileTypeClass::DirtRoadCurve;
	int const savedSlopes = IsometricTileTypeClass::DirtRoadSlopes;
	IsometricTileTypeClass::DirtRoadCurve = 1000;
	IsometricTileTypeClass::DirtRoadSlopes = 2000;
	MapSeedClass & seed = MapSeedClass::Instance;
	seed.UrbanPresence = 0;
	Randomizer copy = MapSeedRandomizer;
	unsigned const next = static_cast<unsigned>(copy.Random());
	seed.CreateDirtRoads();
	bool piecesOk = true;
	for (int i = 0; i < 101; ++i) {
		piecesOk = piecesOk && RMG::DirtRoadPieces[i].TileIndex == 1000 + i;
	}
	for (int i = 0; i < 8; ++i) {
		piecesOk = piecesOk && RMG::DirtRoadPieces[101 + i].TileIndex == 2000 + i;
	}
	Check("dirt roads: the pieces' tiles", piecesOk);
	Check("dirt roads: none, nothing drawn", static_cast<unsigned>(MapSeedRandomizer.Random()) == next);
	IsometricTileTypeClass::DirtRoadCurve = savedCurve;
	IsometricTileTypeClass::DirtRoadSlopes = savedSlopes;
}

} // namespace

int main()
{
	// The archives' CD check (CD::ForceAvailable) asks for no disc, as
	// Bootstrap has it for the game's own archives.
	Game::RequiredCD = -2;
	mkdir("w26a11_misc.d", 0755);
	if (chdir("w26a11_misc.d") != 0) {
		std::printf("FAIL chdir\n");
		return 1;
	}
	TestMix();
	TestSmall();
	TestGenerator();
	if (chdir("..") != 0) {
		std::printf("FAIL chdir back\n");
		return 1;
	}
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
