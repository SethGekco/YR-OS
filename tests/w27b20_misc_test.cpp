// Small bodies of 0x656580-0x6C9AC0 (wave 27, batch 20): the radar's
// foundation pixel list, RadSiteClass's deleting destructor, the session's
// random seed, the slave manager's long ore scan and the movie subtitles'
// constructor. Expected values by hand from the disassembly; the seed by
// the rotate-and-add of 0x64DE80 worked out below.
// VERIFIES 0x656580
// VERIFIES 0x65BED0
// VERIFIES 0x69A340
// VERIFIES 0x6B02C0
// VERIFIES 0x6C9AC0
#include "fakes.h"
#include "w15a_cellmap.h"

#include "buildingtype/buildingtypeclass.h"
#include "movie/moviesubtitles.h"
#include "platform/disk.h"
#include "platform/time.h"
#include "radar/radarclass.h"
#include "radsite/radsiteclass.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"
#include "spawn/slavemanagerclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>

// The deleting destructor's operator delete, seen.
namespace {
void const * lastFreed = nullptr;
}

void operator delete(void * block) noexcept
{
	lastFreed = block;
	std::free(block);
}

void operator delete(void * block, std::size_t) noexcept
{
	lastFreed = block;
	std::free(block);
}

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void TestFoundationPixels()
{
	// this + (Shape + 0xC5) * 0x18: the list of the type's shape.
	BuildingTypeClass & type = *new BuildingTypeClass; // never deleted
	type.Shape = static_cast<Foundation>(5);
	Check("pixels: the shape's list", RadarClass::Instance.GetFoundationPixels(&type)
		== &RadarClass::Instance.FoundationTypePixels[5]);
	type.Shape = static_cast<Foundation>(0);
	Check("pixels: the first list", RadarClass::Instance.GetFoundationPixels(&type)
		== &RadarClass::Instance.FoundationTypePixels[0]);
}

void TestRadSiteDelete()
{
	W15aMap::NoCells map;
	int const before = RadSiteClass::Array.Count;
	RadSiteClass * const site = new RadSiteClass;
	Check("rad site: listed", RadSiteClass::Array.Count == before + 1);
	lastFreed = nullptr;
	delete site; // 0x65B2F0, then operator delete with the flag
	Check("rad site: destroyed (off the list)", RadSiteClass::Array.Count == before);
	Check("rad site: freed", lastFreed == site);
}

unsigned clock = 0;
unsigned long long freeBytes = 0;

unsigned TheClock()
{
	return clock;
}

bool TheDisk(char const *, unsigned long long * available, unsigned long long * total,
	unsigned long long * totalFree)
{
	*available = freeBytes;
	*total = freeBytes;
	*totalFree = freeBytes;
	return true;
}

unsigned AddCrc(unsigned crc, int value)
{
	return (crc >> 31) + crc * 2u + static_cast<unsigned>(value);
}

void TestRandomSeed()
{
	unsigned (*const savedClock)() = TimeGetTimeHandler;
	auto const savedDisk = Platform::DiskFreeSpaceExHandler;
	bool const savedFound = Platform::DiskFreeSpaceExFound;
	char const * const savedPathValue = std::getenv("PATH");
	std::string const savedPath = savedPathValue != nullptr ? savedPathValue : "";
	TimeGetTimeHandler = TheClock;
	Platform::DiskFreeSpaceExHandler = TheDisk;
	Platform::DiskFreeSpaceExFound = true;

	// The clock 0x80000001, 5 KiB free (5), PATH "a\xFF": the top bit
	// comes round each step, the characters signed (0xFF is -1).
	clock = 0x80000001u;
	freeBytes = 5 * 1024;
	setenv("PATH", "a\xFF", 1);
	unsigned expected = AddCrc(0x80000001u, 5); // 0x00000003 + 5 = 8
	expected = AddCrc(expected, 'a');           // 16 + 97 = 0x71
	expected = AddCrc(expected, -1);            // 0xE2 - 1 = 0xE1
	Check("seed: model", expected == 0xE1u);
	Check("seed: clock, disk and PATH", SessionClass::Random_Seed() == expected);

	// No PATH: the clock and the disk alone.
	unsetenv("PATH");
	clock = 0x12345678u;
	freeBytes = 3 * 1024;
	Check("seed: without PATH", SessionClass::Random_Seed() == 0x12345678u * 2u + 3u);

	// An empty PATH: nothing added.
	setenv("PATH", "", 1);
	Check("seed: an empty PATH", SessionClass::Random_Seed() == 0x12345678u * 2u + 3u);

	if (savedPathValue != nullptr) {
		setenv("PATH", savedPath.c_str(), 1);
	}
	TimeGetTimeHandler = savedClock;
	Platform::DiskFreeSpaceExHandler = savedDisk;
	Platform::DiskFreeSpaceExFound = savedFound;
}

// An owner whose slot 206 answers a fixed cell from its own buffer and
// records what it was asked.
class Scanner : public FakeBuilding
{
public:
	CellStruct * ScanForTiberium(CellStruct * result, int range, int unknown) const override
	{
		++Asked;
		AskedRange = range;
		AskedUnknown = unknown;
		AskedResult = result;
		Answer = CellStruct{17, -4};
		return &Answer;
	}
	mutable int Asked = 0;
	mutable int AskedRange = 0;
	mutable int AskedUnknown = 0;
	mutable CellStruct * AskedResult = nullptr;
	mutable CellStruct Answer{};
};

void TestLongScan()
{
	RulesClass & rules = *new RulesClass; // never deleted
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	BuildingTypeClass & type = *new BuildingTypeClass; // never deleted
	Scanner owner;
	owner.Type = &type;
	SlaveManagerClass manager;
	manager.Owner = &owner;

	// 20480 / 256 = 80 cells; the cell the slot answered copied out.
	rules.SlaveMinerLongScan = 20480;
	CellStruct result{1, 1};
	Check("long scan: the answer", manager.LongScanOre(&result) == &result && result.X == 17 && result.Y == -4);
	Check("long scan: 80, 1", owner.Asked == 1 && owner.AskedRange == 80 && owner.AskedUnknown == 1
		&& owner.AskedResult != &result);
	// A negative range divides toward zero (cdq, and 0xFF, sar 8): -300
	// gives -1, not -2.
	rules.SlaveMinerLongScan = -300;
	manager.LongScanOre(&result);
	Check("long scan: -300 / 256 is -1", owner.AskedRange == -1);
	rules.SlaveMinerLongScan = 255;
	manager.LongScanOre(&result);
	Check("long scan: 255 / 256 is 0", owner.AskedRange == 0);

	manager.Owner = nullptr;
	RulesClass::Instance = savedRules;
}

void TestSubtitles()
{
	// +0x00 .. +0x20 zeroed (Lines to Drawn); Previous (+0x24) is not
	// looked at (the executable leaves it as the allocation had it).
	alignas(MovieSubtitles) unsigned char storage[sizeof(MovieSubtitles)];
	std::memset(storage, 0xCD, sizeof(storage));
	MovieSubtitles * const subtitles = new (storage) MovieSubtitles;
	Check("subtitles: zero", subtitles->Lines == nullptr && subtitles->NextLine == 0 && subtitles->CurrentLine == nullptr
		&& subtitles->Callback == nullptr && subtitles->Picture == nullptr && subtitles->Drawn.X == 0
		&& subtitles->Drawn.Y == 0 && subtitles->Drawn.Width == 0 && subtitles->Drawn.Height == 0);
	subtitles->~MovieSubtitles();
}

} // namespace

int main()
{
	TestFoundationPixels();
	TestRadSiteDelete();
	TestRandomSeed();
	TestLongScan();
	TestSubtitles();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
