#pragma once

#include <cstddef>

// Platform shim, not a conversion: the kernel32 calls the executable makes
// to write over its own code (wave 25a): VirtualQuery (0x7E1134),
// VirtualProtect (0x7E10D0) and FlushInstructionCache (0x7E119C), and the
// store itself (GetCurrentProcess, 0x7E11A4, is platform/crashprobe.h's
// Current_Process). The handler a test installs answers first; without
// one, on Windows the real calls and the real store (the code written is
// this program's, at the address the caller names). The host's code is
// not the executable's bytes and is not written: without a handler
// VirtualQuery and VirtualProtect fail (0) as Windows does for memory
// that is not there, writing nothing, FlushInstructionCache answers 0 and
// the store writes nothing.
namespace Platform {

// The executable's MEMORY_BASIC_INFORMATION (0x1C bytes there; the
// host's pointers and sizes are its own).
struct MemoryRegion
{
	void * BaseAddress;       // +0x00
	void * AllocationBase;    // +0x04
	unsigned AllocationProtect; // +0x08
	std::size_t RegionSize;   // +0x0C
	unsigned State;           // +0x10
	unsigned Protect;         // +0x14
	unsigned Type;            // +0x18
};

// VirtualQuery: the pages around `address` described into `*region`
// (`size` bytes of it, 0x1C in the executable); the bytes written, 0
// when nothing is there.
std::size_t Virtual_Query(void const * address, MemoryRegion * region, unsigned size);
extern std::size_t (*VirtualQueryHandler)(void const * address, MemoryRegion * region, unsigned size);

// VirtualProtect: the `size` bytes from `address` given the protection
// `protect` (PAGE_*), the old one in `*oldProtect`. Nonzero when done.
int Virtual_Protect(void * address, std::size_t size, unsigned protect, unsigned * oldProtect);
extern int (*VirtualProtectHandler)(void * address, std::size_t size, unsigned protect, unsigned * oldProtect);

// FlushInstructionCache: the processor's instruction cache for `size`
// bytes from `base` of `process` (all of it for a null base).
int Flush_Instruction_Cache(void * process, void const * base, std::size_t size);
extern int (*FlushInstructionCacheHandler)(void * process, void const * base, std::size_t size);

// The store of `value` into the code word at `address` (a `mov dword
// [address], value` in the executable).
void Write_Code_Word(void const * address, unsigned value);
extern void (*WriteCodeWordHandler)(void const * address, unsigned value);

} // namespace Platform
