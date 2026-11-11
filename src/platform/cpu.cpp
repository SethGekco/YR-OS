#include "platform/cpu.h"

#include "graphics/paletteblitters.h"

#include <chrono>
#include <cstring>

#if defined(__x86_64__) || defined(__i386__)
#include <cpuid.h>
#include <x86intrin.h>
#define OPENYR_HOST_X86 1
#elif defined(_M_X64) || defined(_M_IX86)
#include <intrin.h>
#define OPENYR_HOST_X86 2
#endif

namespace {

#if defined(OPENYR_HOST_X86)

unsigned Host_FlippableFlags(unsigned mask)
{
	return mask & (0x40000u | 0x200000u);
}

void Host_Cpuid(unsigned leaf, Platform::CpuidRegisters * out)
{
#if OPENYR_HOST_X86 == 1
	unsigned a = 0, b = 0, c = 0, d = 0;
	__cpuid(leaf, a, b, c, d);
	out->eax = a;
	out->ebx = b;
	out->ecx = c;
	out->edx = d;
#else
	int regs[4] = {};
	__cpuid(regs, static_cast<int>(leaf));
	out->eax = static_cast<unsigned>(regs[0]);
	out->ebx = static_cast<unsigned>(regs[1]);
	out->ecx = static_cast<unsigned>(regs[2]);
	out->edx = static_cast<unsigned>(regs[3]);
#endif
}

unsigned long long Host_TimeStamp()
{
	return __rdtsc();
}

#else

unsigned Host_FlippableFlags(unsigned)
{
	return 0;
}

void Host_Cpuid(unsigned, Platform::CpuidRegisters * out)
{
	*out = Platform::CpuidRegisters{0, 0, 0, 0};
}

unsigned long long Host_TimeStamp()
{
	return static_cast<unsigned long long>(std::chrono::duration_cast<std::chrono::nanoseconds>(
		std::chrono::steady_clock::now().time_since_epoch()).count());
}

#endif

} // namespace

namespace Platform {

ProcessorShim HostProcessor()
{
	return ProcessorShim{Host_FlippableFlags, Host_Cpuid, Host_TimeStamp};
}

ProcessorShim Processor = HostProcessor();

} // namespace Platform

namespace CPU {

bool HasCMOV = false;
unsigned char Family = 0;
unsigned char Model = 0;
char Vendor[16] = "Not available";

// gamemd 0x7C5F3D CPU::DetectMMX() (?)
// From the disassembly (PUSHF / POPF, CPUID); named by behavior.
bool DetectMMX()
{
	Model = 0;
	// The AC flag (bit 18) cannot be changed on a 386.
	unsigned char family = 3;
	if (Platform::Processor.FlippableFlags(0x40000) != 0) {
		// The ID flag (bit 21) can be changed where CPUID exists.
		family = 4;
		if (Platform::Processor.FlippableFlags(0x200000) != 0) {
			Platform::CpuidRegisters regs{};
			Platform::Processor.Cpuid(0, &regs);
			// EBX, EDX, ECX in that order, then the dword 0x20: a space
			// and the terminator (the three bytes behind it too).
			std::memcpy(Vendor + 0, &regs.ebx, 4);
			std::memcpy(Vendor + 4, &regs.edx, 4);
			std::memcpy(Vendor + 8, &regs.ecx, 4);
			Vendor[12] = ' ';
			Vendor[13] = '\0';
			Vendor[14] = '\0';
			Vendor[15] = '\0';
			// cmp eax, 1 / jl: a signed test of the highest leaf.
			if (static_cast<int>(regs.eax) >= 1) {
				Platform::Processor.Cpuid(1, &regs);
				Model = static_cast<unsigned char>((regs.eax & 0xF0) >> 4);
				family = static_cast<unsigned char>((regs.eax & 0xF00) >> 8);
			}
		}
	}
	Family = family;
	if (family >= 5) {
		// Leaf 1 is asked a second time.
		Platform::CpuidRegisters regs{};
		Platform::Processor.Cpuid(1, &regs);
		if ((regs.edx & 0x800000) != 0) {
			PaletteBlit::HasMMX = true;
			return true;
		}
	}
	PaletteBlit::HasMMX = false;
	return false;
}

// gamemd 0x7C5FFF CPU::DetectCMOV() (?)
// From the disassembly; named by behavior.
bool DetectCMOV()
{
	if (Family >= 5) {
		Platform::CpuidRegisters regs{};
		Platform::Processor.Cpuid(1, &regs);
		if ((regs.edx & 0x8000) != 0) {
			// Family 5 has CMOV only on some models and slowly: the fast
			// flag is for family 6 and later.
			PaletteBlit::HasFastCMOV = Family > 5;
			HasCMOV = true;
			return true;
		}
	}
	PaletteBlit::HasFastCMOV = false;
	HasCMOV = false;
	return false;
}

// gamemd 0x7C6064 CPU::ReadTimeStamp(unsigned * high) (?)
unsigned ReadTimeStamp(unsigned * high)
{
	unsigned long long const stamp = Platform::Processor.TimeStamp();
	*high = static_cast<unsigned>(stamp >> 32);
	return static_cast<unsigned>(stamp);
}

} // namespace CPU
