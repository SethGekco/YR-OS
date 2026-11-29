#include "platform/virtualmemory.h"

namespace Platform {

std::size_t (*VirtualQueryHandler)(void const * address, MemoryRegion * region, unsigned size) = nullptr;
int (*VirtualProtectHandler)(void * address, std::size_t size, unsigned protect, unsigned * oldProtect) = nullptr;
int (*FlushInstructionCacheHandler)(void * process, void const * base, std::size_t size) = nullptr;
void (*WriteCodeWordHandler)(void const * address, unsigned value) = nullptr;

std::size_t Virtual_Query(void const * address, MemoryRegion * region, unsigned size)
{
	return VirtualQueryHandler != nullptr ? VirtualQueryHandler(address, region, size) : 0;
}

int Virtual_Protect(void * address, std::size_t size, unsigned protect, unsigned * oldProtect)
{
	return VirtualProtectHandler != nullptr ? VirtualProtectHandler(address, size, protect, oldProtect) : 0;
}

int Flush_Instruction_Cache(void * process, void const * base, std::size_t size)
{
	return FlushInstructionCacheHandler != nullptr ? FlushInstructionCacheHandler(process, base, size) : 0;
}

void Write_Code_Word(void const * address, unsigned value)
{
	if (WriteCodeWordHandler != nullptr) {
		WriteCodeWordHandler(address, value);
	}
}

} // namespace Platform
