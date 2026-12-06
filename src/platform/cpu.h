#pragma once

// Platform shim and the three processor tests that sit on it.
//
// The executable asks the processor directly: it flips EFLAGS bits with
// PUSHF / POPF, runs CPUID and RDTSC. Those three instructions go through
// the injectable Platform::Processor here, so a test (or a host that is not
// an x86) decides what the "processor" answers. The default is the host's
// own processor.

namespace Platform {

struct CpuidRegisters
{
	unsigned eax;
	unsigned ebx;
	unsigned ecx;
	unsigned edx;
};

// The processor as the converted tests see it. Every pointer is always set.
struct ProcessorShim
{
	// Which of the EFLAGS bits in `mask` a program can change (PUSHF, flip,
	// POPF, PUSHF, compare). The tests ask for 0x40000 (AC: a 486 or later)
	// and 0x200000 (ID: the CPUID instruction exists).
	unsigned (*FlippableFlags)(unsigned mask);
	// CPUID with EAX = leaf.
	void (*Cpuid)(unsigned leaf, CpuidRegisters * out);
	// RDTSC: the 64-bit time stamp counter.
	unsigned long long (*TimeStamp)();
};

// The host's processor: real CPUID / RDTSC on an x86 host; on 32-bit
// Windows the flags are tested as the executable tests them (PUSHF /
// POPF), on a 64-bit x86 both are taken as flippable (every one can, and
// its flags test would need the 32-bit instructions); on any other host a
// processor that cannot flip either flag (a "386": no CPUID is asked) with
// a time stamp counted in nanoseconds of the monotonic clock.
ProcessorShim HostProcessor();

// What the three tests below ask. Starts as HostProcessor().
extern ProcessorShim Processor;

} // namespace Platform

// Names chosen by behavior (?): YRpp names none of this. Globals at
// 0x84E860..0x84E874, set by the two tests; the executable's data starts
// the bytes at 0 and the vendor text at "Not available".
namespace CPU {

// 0x84E861: CMOV (CPUID feature bit 15) on a family 5 or later processor.
// (0x84E860, the same on family 6 or later, is PaletteBlit::HasFastCMOV;
// 0x84E862 is PaletteBlit::HasMMX.)
extern bool HasCMOV;
// 0x84E863: the processor family: 3 when the AC flag cannot be flipped, 4
// when the ID flag cannot (or CPUID has no leaf 1), else bits 8..11 of
// CPUID leaf 1's EAX.
extern unsigned char Family;
// 0x84E864: the model, bits 4..7 of CPUID leaf 1's EAX; 0 without CPUID.
extern unsigned char Model;
// 0x84E865: the vendor text. "Not available" until CPUID answered; then
// the twelve vendor characters followed by a space (the test stores the
// dword 0x20 behind them).
extern char Vendor[16];

// The first test: fills Family, Model, Vendor and PaletteBlit::HasMMX (MMX
// is CPUID feature bit 23, asked only of a family 5 or later processor).
// Answers whether MMX is there.
// Quirks kept: leaf 1 is asked when leaf 0's EAX is 1 or more as a signed
// number; the family is only the low family nibble (an extended family
// reads 15).
bool DetectMMX();

// The second test, run after the first (it reads Family): fills HasCMOV
// and PaletteBlit::HasFastCMOV. Answers HasCMOV.
bool DetectCMOV();

// The time stamp counter: the low half is the answer, the high half goes
// to `high`.
unsigned ReadTimeStamp(unsigned * high);

// (?) The processor's level by the two EFLAGS tests alone (0x7C6072): 0
// when the AC flag cannot be flipped (a 386), 1 when the ID flag cannot
// (no CPUID), 2 when both can. Nothing in the executable calls it.
unsigned short Processor_Level();

// The processor's speed in MHz as the game measures it (450 bytes, a
// __cdecl without arguments): 0 without a performance counter
// (QueryPerformanceFrequency); else rounds of 50 then 1,000 counter counts
// against the time stamp counter's low half, at least 3 and at most 20,
// until the last three rounds are within 3 of their average; the ticks a
// microsecond over all the rounds, rounded. Game::SendStatisticsPacket
// (0x6C6F50) reports it for the sending player ("CPS?"). Quirks and the
// divisions by zero (each with its FIX answering 0) are at the
// definition.
int Speed();

} // namespace CPU
