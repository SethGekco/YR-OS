// Game::Free_Disk_Space (0x48DD50, wave 21b lower range): the free space of
// the current directory's disk in KB, through the platform handlers.
// Expected values from a Python model of the x87 path ((signed high *
// 2^32 + signed low) / 1024, truncated, low 32 bits) and by hand for the
// GetDiskFreeSpaceA path (unsigned 32-bit products).
// VERIFIES 0x48DD50
#include "game/game.h"
#include "platform/disk.h"

#include <cstdio>

namespace {

int failures = 0;

void CheckIs(char const * what, unsigned got, unsigned expected)
{
	if (got != expected) {
		std::printf("FAIL %s: %u, expected %u\n", what, got, expected);
		++failures;
	}
}

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

unsigned long long available = 0;
bool exFails = false;
int exCalls = 0;
char const * exRoot = "unset";

bool Ex(char const * root, unsigned long long * free, unsigned long long * total, unsigned long long * totalFree)
{
	++exCalls;
	exRoot = root;
	if (exFails) {
		return false;
	}
	*free = available;
	*total = available * 2;
	*totalFree = available + 12345; // not read
	return true;
}

unsigned sectors = 0;
unsigned bytes = 0;
unsigned clusters = 0;
bool oldFails = false;
int oldCalls = 0;
char const * oldRoot = "unset";

bool Old(char const * root, unsigned * sectorsPerCluster, unsigned * bytesPerSector, unsigned * freeClusters,
	unsigned * totalClusters)
{
	++oldCalls;
	oldRoot = root;
	if (oldFails) {
		return false;
	}
	*sectorsPerCluster = sectors;
	*bytesPerSector = bytes;
	*freeClusters = clusters;
	*totalClusters = clusters * 3;
	return true;
}

} // namespace

int main()
{
	Platform::DiskFreeSpaceExHandler = Ex;
	Platform::DiskFreeSpaceHandler = Old;

	// GetDiskFreeSpaceExA.
	available = 0x123456789ull;
	CheckIs("0x123456789 bytes", Game::Free_Disk_Space(), 4772185u);
	Check("the current directory's disk (null root)", exRoot == nullptr && exCalls == 1 && oldCalls == 0);
	// The low dword's top bit set: added as a negative number (4 GB short).
	available = 0x290000400ull;
	CheckIs("low dword negative: 4 GB short", Game::Free_Disk_Space(), 6553601u);
	available = 0x7FFFFFFFFull;
	CheckIs("0x7FFFFFFFF: (7 * 2^32 - 1) / 1024", Game::Free_Disk_Space(), 29360127u);
	// 2^52 bytes: 2^42 KB, of which the low 32 bits (0) are kept.
	available = 1ull << 52;
	CheckIs("2^52 bytes: the low dword of 2^42", Game::Free_Disk_Space(), 0u);
	available = 1023;
	CheckIs("under 1 KB: 0", Game::Free_Disk_Space(), 0u);

	// GetDiskFreeSpaceExA fails: the old call.
	exFails = true;
	sectors = 8;
	bytes = 512;
	clusters = 1000;
	exCalls = 0;
	oldCalls = 0;
	CheckIs("Ex fails: (8 * 512 >> 10) * 1000", Game::Free_Disk_Space(), 4000u);
	Check("Ex fails: both asked, null roots", exCalls == 1 && oldCalls == 1 && oldRoot == nullptr);
	// Kernel32 without the function: the old call alone.
	Platform::DiskFreeSpaceExFound = false;
	exCalls = 0;
	oldCalls = 0;
	exFails = false;
	CheckIs("no Ex: the old call", Game::Free_Disk_Space(), 4000u);
	Check("no Ex: Ex not asked", exCalls == 0 && oldCalls == 1);
	// Unsigned 32-bit products: 16 KB clusters * 0x10000001 wraps to 0x10.
	sectors = 4;
	bytes = 4096;
	clusters = 0x10000001u;
	CheckIs("the product wraps", Game::Free_Disk_Space(), 0x10u);
	// The cluster size is cut to whole KB before the product: 1536 bytes
	// count as 1 KB.
	sectors = 3;
	bytes = 512;
	clusters = 10;
	CheckIs("cluster size cut to whole KB", Game::Free_Disk_Space(), 10u);
	// Both fail: 0.
	oldFails = true;
	CheckIs("both fail: 0", Game::Free_Disk_Space(), 0u);

	Platform::DiskFreeSpaceExFound = true;
	Platform::DiskFreeSpaceExHandler = nullptr;
	Platform::DiskFreeSpaceHandler = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
