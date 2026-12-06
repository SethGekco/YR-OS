#include "platform/disk.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#else
#include <filesystem>
#include <system_error>
#endif

namespace Platform {

#ifdef _WIN32

namespace {

using DiskFreeSpaceExA = BOOL(WINAPI *)(LPCSTR, PULARGE_INTEGER, PULARGE_INTEGER, PULARGE_INTEGER);

// Game::Free_Disk_Space's look-up (0x48DD50): GetModuleHandleA
// "KERNEL32.DLL" (0x7E1240), GetProcAddress "GetDiskFreeSpaceExA"
// (0x7E1250); null when either fails.
DiskFreeSpaceExA Look_Up_Disk_Free_Space_Ex()
{
	HMODULE const kernel = ::GetModuleHandleA("KERNEL32.DLL");
	if (kernel == nullptr) {
		return nullptr;
	}
	return reinterpret_cast<DiskFreeSpaceExA>(
		reinterpret_cast<void *>(::GetProcAddress(kernel, "GetDiskFreeSpaceExA")));
}

} // namespace

#endif

unsigned (*LogicalDriveStringsHandler)(unsigned size, char * buffer) = nullptr;

unsigned Logical_Drive_Strings(unsigned size, char * buffer)
{
	if (LogicalDriveStringsHandler != nullptr) {
		return LogicalDriveStringsHandler(size, buffer);
	}
#ifdef _WIN32
	return ::GetLogicalDriveStringsA(size, buffer); // 0x7E1154
#else
	return 0;
#endif
}

bool (*DiskFreeSpaceHandler)(char const * root, unsigned * sectorsPerCluster, unsigned * bytesPerSector,
	unsigned * freeClusters, unsigned * totalClusters) = nullptr;

bool Disk_Free_Space(char const * root, unsigned * sectorsPerCluster, unsigned * bytesPerSector,
	unsigned * freeClusters, unsigned * totalClusters)
{
	if (DiskFreeSpaceHandler != nullptr) {
		return DiskFreeSpaceHandler(root, sectorsPerCluster, bytesPerSector, freeClusters, totalClusters);
	}
#ifdef _WIN32
	DWORD sectors = 0;
	DWORD bytes = 0;
	DWORD freeCount = 0;
	DWORD totalCount = 0;
	BOOL const ok = ::GetDiskFreeSpaceA(root, &sectors, &bytes, &freeCount, &totalCount); // 0x7E1254
	*sectorsPerCluster = sectors;
	*bytesPerSector = bytes;
	*freeClusters = freeCount;
	*totalClusters = totalCount;
	return ok != 0;
#else
	return false;
#endif
}

#ifdef _WIN32
bool DiskFreeSpaceExFound = Look_Up_Disk_Free_Space_Ex() != nullptr;
#else
bool DiskFreeSpaceExFound = true;
#endif

bool (*DiskFreeSpaceExHandler)(char const * root, unsigned long long * available, unsigned long long * total,
	unsigned long long * totalFree) = nullptr;

bool Disk_Free_Space_Ex(char const * root, unsigned long long * available, unsigned long long * total,
	unsigned long long * totalFree)
{
	if (DiskFreeSpaceExHandler != nullptr) {
		return DiskFreeSpaceExHandler(root, available, total, totalFree);
	}
#ifdef _WIN32
	DiskFreeSpaceExA const call = Look_Up_Disk_Free_Space_Ex();
	if (call == nullptr) {
		return false;
	}
	ULARGE_INTEGER caller;
	ULARGE_INTEGER size;
	ULARGE_INTEGER freeBytes;
	caller.QuadPart = size.QuadPart = freeBytes.QuadPart = 0;
	BOOL const ok = call(root, &caller, &size, &freeBytes);
	*available = caller.QuadPart;
	*total = size.QuadPart;
	*totalFree = freeBytes.QuadPart;
	return ok != 0;
#else
	std::error_code error;
	std::filesystem::space_info const space = std::filesystem::space(root != nullptr ? root : ".", error);
	if (error) {
		return false;
	}
	*available = space.available;
	*total = space.capacity;
	*totalFree = space.free;
	return true;
#endif
}

} // namespace Platform
