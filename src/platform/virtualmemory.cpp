#include "platform/virtualmemory.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>

#include <cstddef>
#endif

namespace Platform {

#ifdef _WIN32
// The executable's MEMORY_BASIC_INFORMATION is the system's: the query
// writes straight into it.
static_assert(sizeof(MemoryRegion) == sizeof(MEMORY_BASIC_INFORMATION));
static_assert(offsetof(MemoryRegion, RegionSize) == offsetof(MEMORY_BASIC_INFORMATION, RegionSize));
static_assert(offsetof(MemoryRegion, Type) == offsetof(MEMORY_BASIC_INFORMATION, Type));
#endif

std::size_t (*VirtualQueryHandler)(void const * address, MemoryRegion * region, unsigned size) = nullptr;
int (*VirtualProtectHandler)(void * address, std::size_t size, unsigned protect, unsigned * oldProtect) = nullptr;
int (*FlushInstructionCacheHandler)(void * process, void const * base, std::size_t size) = nullptr;
void (*WriteCodeWordHandler)(void const * address, unsigned value) = nullptr;

std::size_t Virtual_Query(void const * address, MemoryRegion * region, unsigned size)
{
	if (VirtualQueryHandler != nullptr) {
		return VirtualQueryHandler(address, region, size);
	}
#ifdef _WIN32
	return ::VirtualQuery(address, reinterpret_cast<MEMORY_BASIC_INFORMATION *>(region), size); // 0x7E1134
#else
	return 0;
#endif
}

int Virtual_Protect(void * address, std::size_t size, unsigned protect, unsigned * oldProtect)
{
	if (VirtualProtectHandler != nullptr) {
		return VirtualProtectHandler(address, size, protect, oldProtect);
	}
#ifdef _WIN32
	DWORD old = 0;
	BOOL const ok = ::VirtualProtect(address, size, protect, &old); // 0x7E10D0
	if (ok) {
		*oldProtect = old;
	}
	return ok;
#else
	return 0;
#endif
}

int Flush_Instruction_Cache(void * process, void const * base, std::size_t size)
{
	if (FlushInstructionCacheHandler != nullptr) {
		return FlushInstructionCacheHandler(process, base, size);
	}
#ifdef _WIN32
	return ::FlushInstructionCache(static_cast<HANDLE>(process), base, size); // 0x7E119C
#else
	return 0;
#endif
}

void Write_Code_Word(void const * address, unsigned value)
{
	if (WriteCodeWordHandler != nullptr) {
		WriteCodeWordHandler(address, value);
		return;
	}
#ifdef _WIN32
	// mov dword [address], value
	*static_cast<unsigned volatile *>(const_cast<void *>(address)) = value;
#endif
}

} // namespace Platform
