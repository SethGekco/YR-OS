#include "platform/disk.h"

#include <filesystem>
#include <system_error>

namespace Platform {

unsigned (*LogicalDriveStringsHandler)(unsigned size, char * buffer) = nullptr;

unsigned Logical_Drive_Strings(unsigned size, char * buffer)
{
	if (LogicalDriveStringsHandler != nullptr) {
		return LogicalDriveStringsHandler(size, buffer);
	}
	return 0;
}

bool (*DiskFreeSpaceHandler)(char const * root, unsigned * sectorsPerCluster, unsigned * bytesPerSector,
	unsigned * freeClusters, unsigned * totalClusters) = nullptr;

bool Disk_Free_Space(char const * root, unsigned * sectorsPerCluster, unsigned * bytesPerSector,
	unsigned * freeClusters, unsigned * totalClusters)
{
	if (DiskFreeSpaceHandler != nullptr) {
		return DiskFreeSpaceHandler(root, sectorsPerCluster, bytesPerSector, freeClusters, totalClusters);
	}
	return false;
}

bool DiskFreeSpaceExFound = true;

bool (*DiskFreeSpaceExHandler)(char const * root, unsigned long long * available, unsigned long long * total,
	unsigned long long * totalFree) = nullptr;

bool Disk_Free_Space_Ex(char const * root, unsigned long long * available, unsigned long long * total,
	unsigned long long * totalFree)
{
	if (DiskFreeSpaceExHandler != nullptr) {
		return DiskFreeSpaceExHandler(root, available, total, totalFree);
	}
	std::error_code error;
	std::filesystem::space_info const space = std::filesystem::space(root != nullptr ? root : ".", error);
	if (error) {
		return false;
	}
	*available = space.available;
	*total = space.capacity;
	*totalFree = space.free;
	return true;
}

} // namespace Platform
