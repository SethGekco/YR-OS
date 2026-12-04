// Small functions of 0x401000..0x4FFFFF no earlier test pinned (wave 25b,
// lower range). The destructors that function-local and first-use statics
// register with atexit (each a lone `ret`): their statics' types have
// trivial destructors here. The qsort comparators of the IndexClass copies
// (0x41C610, 0x48BC20, 0x4D2ED0: setge, dec, and -2, inc). Expected values
// by hand from the disassembly. The EXPAND.DAT test (0x4C9160) in the
// test's own directory, without and then with the file. CCINIClass's digest
// clear (0x476EA0, no function of the ledger, tested without a VERIFIES
// line): the next GetCRC hashes again.
// VERIFIES 0x41CBD0
// VERIFIES 0x423920
// VERIFIES 0x42ABF0
// VERIFIES 0x456970
// VERIFIES 0x45EC80
// VERIFIES 0x4666B0
// VERIFIES 0x48DB70
// VERIFIES 0x4A8D40
// VERIFIES 0x4A8EA0
// VERIFIES 0x41C610
// VERIFIES 0x48BC20
// VERIFIES 0x4D2ED0
// VERIFIES 0x4C9160
// VERIFIES 0x4F1700
// VERIFIES 0x4F1710
#include "astar/astarclass.h"
#include "core/basicstructures.h"
#include "file/ccfileclass.h"
#include "ini/cciniclass.h"
#include "runtime/indexclass.h"
#include "runtime/structures.h"
#include "runtime/timer.h"

#include <climits>
#include <cstdio>
#include <type_traits>

#include <sys/stat.h>
#include <unistd.h>

class CommandClass;
class FoggedObjectClass;
class TechnoClass;

// The registered exit handlers do nothing: the statics' types (CellStruct
// lists of the GetFoundationData copies and the display's two foundation
// buffers, the path finder's one PathFinderData, the pulsing ring's white,
// the port probes' countdown, the options dialog's latency and speed
// timers) need no destruction.
static_assert(std::is_trivially_destructible_v<CellStruct>);
static_assert(std::is_trivially_destructible_v<PathFinderData>);
static_assert(std::is_trivially_destructible_v<ColorStruct>);
static_assert(std::is_trivially_destructible_v<CDTimerClass>);

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

template<class T>
void TestCompare(char const * name)
{
	// Compare is the table's private qsort comparator: pinned through
	// Sort_Table, which sorts by it. Ids that a difference would overflow
	// are ordered as signed values.
	IndexClass<T> index;
	int const ids[] = {9, INT_MIN, 2, INT_MAX, -1, 0, 2};
	for (int id : ids) {
		index.Add_Index(id, T{});
	}
	index.Sort_Table();
	int const sorted[] = {INT_MIN, -1, 0, 2, 2, 9, INT_MAX};
	bool ok = index.Count() == 7 && index.IsSorted;
	for (int i = 0; ok && i < 7; ++i) {
		ok = index.IndexTable[i].ID == sorted[i];
	}
	char what[96];
	std::snprintf(what, sizeof(what), "%s: sorted by signed id", name);
	Check(what, ok);
	std::snprintf(what, sizeof(what), "%s: found after the sort", name);
	Check(what, index.Is_Present(INT_MIN) && index.Is_Present(INT_MAX) && index.Is_Present(2) && !index.Is_Present(3));
}

void TestExpandDat()
{
	// Its own directory (ctest runs the tests in one working directory).
	mkdir("w25l_small.d", 0755);
	if (chdir("w25l_small.d") != 0) {
		Check("EXPAND.DAT: into the directory", false);
		return;
	}
	std::remove("EXPAND.DAT");
	Check("EXPAND.DAT: missing", !Expand_Dat_Exists());
	if (std::FILE * const file = std::fopen("EXPAND.DAT", "wb")) {
		std::fputs("x", file);
		std::fclose(file);
	}
	Check("EXPAND.DAT: there", Expand_Dat_Exists());
	std::remove("EXPAND.DAT");
	Check("EXPAND.DAT: gone again", !Expand_Dat_Exists());
	if (chdir("..") != 0) {
		Check("EXPAND.DAT: back", false);
	}
	rmdir("w25l_small.d");
}

void TestForgetDigest()
{
	CCINIClass ini;
	unsigned const crc = ini.GetCRC();
	Check("digest: made", ini.Digested);
	ini.Digest[0] ^= 0xFF;
	Check("digest: kept while Digested", ini.GetCRC() != crc);
	ini.ForgetDigest();
	Check("digest: forgotten", !ini.Digested);
	Check("digest: made again", ini.GetCRC() == crc && ini.Digested);
}

} // namespace

int main()
{
	TestExpandDat();
	TestForgetDigest();
	TestCompare<TechnoClass *>("TargetIndex (0x41C610)");
	TestCompare<CommandClass *>("hot keys (0x48BC20)");
	TestCompare<FoggedObjectClass *>("fogged objects (0x4D2ED0)");
	if (failures == 0) {
		std::printf("w25l_small: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
