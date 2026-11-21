#include "game/game.h"

#include "platform/disk.h"
#include "runtime/fpu.h"

// gamemd 0x48DD50 Game::Free_Disk_Space() (?)
unsigned Game::Free_Disk_Space()
{
	// "Checking available disk space" (dropped).
	if (Platform::DiskFreeSpaceExFound) { // GetModuleHandleA "KERNEL32.DLL", GetProcAddress "GetDiskFreeSpaceExA"
		unsigned long long available = 0;
		unsigned long long total = 0;
		unsigned long long totalFree = 0;
		if (Platform::Disk_Free_Space_Ex(nullptr, &available, &total, &totalFree)) {
			// fildl high; fmul 2^32 (0x7E51F8); fiadd low (signed);
			// fmul 1/1024 (0x7E51F0); _ftol.
			int const high = static_cast<int>(static_cast<unsigned>(available >> 32));
			int const low = static_cast<int>(static_cast<unsigned>(available));
			double const bytes = FPU::Chop_Add(FPU::Chop_Multiply(high, 4294967296.0), low);
			return static_cast<unsigned>(FPU::Ftol(FPU::Chop_Multiply(bytes, 0.0009765625)));
		}
		// "GetDiskFreeSpaceEx failed with error code %d - %s" (dropped).
	}
	// Without the function: "GetProcAddress failed ..." or "Failed to get
	// module handle for KERNEL32.DLL" (dropped).
	unsigned sectorsPerCluster = 0;
	unsigned bytesPerSector = 0;
	unsigned freeClusters = 0;
	unsigned totalClusters = 0;
	if (!Platform::Disk_Free_Space(nullptr, &sectorsPerCluster, &bytesPerSector, &freeClusters, &totalClusters)) { // 0x7E1254
		return 0;
	}
	return ((sectorsPerCluster * bytesPerSector) >> 10) * freeClusters;
}
