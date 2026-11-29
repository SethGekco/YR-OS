#include "runtime/mathpatch.h"

#include "platform/crashprobe.h"
#include "platform/virtualmemory.h"
#include "runtime/math.h"

// gamemd 0x4CB4C0 Math::Clear_Sin_Code() (?)
// (?) no caller in the executable.
void Math::Clear_Sin_Code()
{
	// The seven words cleared (rep stos) before the query.
	Platform::MemoryRegion region{};
	void const * const code = reinterpret_cast<void const *>(&Math::sin); // 0x4CACB0
	if (Platform::Virtual_Query(code, &region, 0x1C) == 0) { // 0x7E1134
		return;
	}
	unsigned old = 0;
	if (Platform::Virtual_Protect(region.BaseAddress, region.RegionSize, 8, &old) == 0) { // PAGE_WRITECOPY; 0x7E10D0
		// GetLastError (0x7E1200) for the compiled-out log's "VirtualProtect
		// failed with error code %d - %s\n" (0x8223B8).
		return;
	}
	// Modelling: the executable stores 0 over the first four bytes of its
	// own Math::sin (its fld of the argument), which a later call runs as
	// two `add [eax], al`; the port's Math::sin is host code, so the store
	// goes to the shim, which writes nothing without a handler.
	Platform::Write_Code_Word(code, 0);
	if (Platform::Virtual_Protect(region.BaseAddress, region.RegionSize, 0x10, &old) == 0) { // PAGE_EXECUTE
		// The same log line; the flush follows all the same.
	}
	Platform::Flush_Instruction_Cache(Platform::Current_Process(), nullptr, 0); // 0x7E11A4; 0x7E119C
}
