#include "platform/cpu.h"

#include "runtime/fixes.h"
#include "graphics/paletteblitters.h"
#include "platform/perfcounter.h"

#include <chrono>
#include <cstdint>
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

#if defined(_WIN32) && defined(__i386__)

// The executable's own test (0x7C5F3D, 0x7C6072): PUSHF, the bits of
// `mask` flipped, POPF, PUSHF again and compare; the flags pushed first
// are put back (POPF).
unsigned Host_FlippableFlags(unsigned mask)
{
	unsigned changed = 0;
	__asm__ volatile(
		"pushfl\n\t"
		"popl %%eax\n\t"
		"movl %%eax, %%ecx\n\t"
		"xorl %1, %%eax\n\t"
		"pushl %%eax\n\t"
		"popfl\n\t"
		"pushfl\n\t"
		"popl %%eax\n\t"
		"pushl %%ecx\n\t"
		"popfl\n\t"
		"xorl %%ecx, %%eax\n\t"
		"andl %1, %%eax\n\t"
		"movl %%eax, %0"
		: "=r"(changed)
		: "r"(mask)
		: "eax", "ecx", "cc", "memory");
	return changed;
}

#else

unsigned Host_FlippableFlags(unsigned mask)
{
	return mask & (0x40000u | 0x200000u);
}

#endif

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
unsigned char Family = 0; // 0x84E863
unsigned char Model = 0;
char Vendor[16] = "Not available"; // 0x84E865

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

// gamemd 0x7C6072 CPU::Processor_Level() (?)
// From the disassembly (PUSHF / POPF); named by behavior. Nothing in the
// executable calls it.
unsigned short Processor_Level()
{
	unsigned short level = 0; // [ebp-2]
	// Each test flips its bit with the bit before it left flipped; the
	// flags pushed first are put back at the end (POPF), which the shim's
	// own test does each time.
	if (Platform::Processor.FlippableFlags(0x40000) != 0) {
		level = 1;
		if (Platform::Processor.FlippableFlags(0x200000) != 0) {
			level = 2;
		}
	}
	return level; // `sub %eax, %eax`, then AX
}

// gamemd 0x5CAFC0 CPU::Speed() (?)
int Speed()
{
	// Only the counters' low halves take part (LowPart), so the counts are
	// 32-bit and wrap.
	long long frequencyCount = 0;
	if (!Platform::Query_Performance_Frequency(&frequencyCount)) { // 0x7E11D8
		return 0; // QueryPerformanceFrequency's 0 is the answer
	}
	unsigned const frequency = static_cast<unsigned>(frequencyCount);
	unsigned const tenth = frequency / 10;
	int round = 0;            // -0x4
	unsigned current = 0;     // EBX: this round's ticks a microsecond
	unsigned last = 0;        // -0x8: the round before
	unsigned beforeLast = 0;  // -0x14: the one before that
	unsigned sumTicks = 0;    // -0xC
	unsigned sumMicros = 0;   // -0x10
	unsigned sum = 0;         // ECX: the three rounds' sum
	auto off_by_more_than_3 = [&sum](unsigned value) {
		// |3 * value - sum| as a signed 32-bit number (cdq, xor, sub: the
		// most negative number stays negative).
		std::int32_t const difference = static_cast<std::int32_t>(3u * value - sum);
		std::int32_t const sign = difference >> 31;
		std::int32_t const magnitude = static_cast<std::int32_t>(
			(static_cast<std::uint32_t>(difference) ^ static_cast<std::uint32_t>(sign)) - static_cast<std::uint32_t>(sign));
		return magnitude > 3;
	};
	for (;;) {
		beforeLast = last;
		last = current;
		++round;
		long long countA = 0;
		long long countB = 0;
		Platform::Query_Performance_Counter(&countA); // 0x7E11D4
		// Quirk kept: the first wait asks the counter at least once (the
		// loop's first test compares a zeroed byte), then until 50 counts
		// passed; the second until 1,000 counts passed from there.
		do {
			Platform::Query_Performance_Counter(&countB);
		} while (static_cast<unsigned>(countB) - static_cast<unsigned>(countA) < 0x32);
		unsigned const ticks0 = static_cast<unsigned>(Platform::Processor.TimeStamp()); // rdtsc, EAX
		countA = countB;
		do {
			Platform::Query_Performance_Counter(&countB);
		} while (static_cast<unsigned>(countB) - static_cast<unsigned>(countA) < 1000);
		unsigned const ticks1 = static_cast<unsigned>(Platform::Processor.TimeStamp());
		unsigned const ticks = ticks1 - ticks0;
		// The counts times 100,000 (wrapping) over a tenth of the frequency:
		// microseconds.
		unsigned const span = static_cast<unsigned>(countB) * 100000u - static_cast<unsigned>(countA) * 100000u;
		if constexpr (Fixes::Enabled) {
			// FIX CpuSpeedLowFrequency: the executable divides by a tenth
			// of the frequency (a divide fault under 10); this answers 0.
			if (tenth == 0) {
				return 0;
			}
		}
		unsigned micros = span / tenth; // div
		sumMicros += micros;
		sumTicks += ticks;
		// Quirk kept: "rounded" by the remainder against the frequency
		// (micros mod frequency over half the frequency), not against
		// anything micros was divided by.
		if (micros % frequency > (frequency >> 1)) {
			++micros;
		}
		if constexpr (Fixes::Enabled) {
			// FIX CpuSpeedZeroMicros: the executable divides the ticks by
			// the round's microseconds (a divide fault for a counter so
			// fast that 1,000 counts are under a microsecond); this
			// answers 0.
			if (micros == 0) {
				return 0;
			}
		}
		current = ticks / micros; // div
		if (ticks % micros > (micros >> 1)) { // rounded to nearest
			++current;
		}
		sum = beforeLast + last + current;
		if (round < 3) {
			continue;
		}
		if (round >= 20) {
			break;
		}
		// Three rounds in a row within 3 of their average end it.
		if (off_by_more_than_3(current) || off_by_more_than_3(last) || off_by_more_than_3(beforeLast)) {
			continue;
		}
		break;
	}
	if constexpr (Fixes::Enabled) {
		// FIX CpuSpeedZeroSum: the executable divides by the summed
		// microseconds (a divide fault should the sum wrap to 0); this
		// answers 0.
		if (sumMicros == 0) {
			return 0;
		}
	}
	// Ticks a microsecond over all the rounds, rounded by tenths: the
	// tenths rounded by the hundredths first, then the whole number by
	// those tenths, each up at a digit of 6 or more (quirk kept: 5 rounds
	// down).
	unsigned tenths = sumTicks * 10 / sumMicros;
	if (sumTicks * 100 / sumMicros - tenths * 10 >= 6) {
		++tenths;
	}
	unsigned result = sumTicks / sumMicros;
	if (tenths - result * 10 >= 6) {
		++result;
	}
	return static_cast<int>(result);
}

} // namespace CPU
