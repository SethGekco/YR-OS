// The processor level test (platform/cpu.h, wave 25a), from the
// disassembly: the two EFLAGS flips answered through a stand-in processor
// (expected values by hand: 0 for a 386, 1 for a 486 without CPUID, 2 for
// one with it; the ID flag asked only after the AC flag flipped).
// VERIFIES 0x7C6072
#include "platform/cpu.h"

#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

unsigned Flippable = 0;
std::vector<unsigned> Asked;

unsigned Flip(unsigned mask)
{
	Asked.push_back(mask);
	return Flippable & mask;
}

void Cpuid(unsigned, Platform::CpuidRegisters * out)
{
	*out = Platform::CpuidRegisters{};
	++failures; // never asked
}

unsigned long long Stamp()
{
	return 0;
}

unsigned short Level(unsigned flippable)
{
	Flippable = flippable;
	Asked.clear();
	return CPU::Processor_Level();
}

} // namespace

int main()
{
	Platform::ProcessorShim const kept = Platform::Processor;
	Platform::Processor = Platform::ProcessorShim{Flip, Cpuid, Stamp};
	Check("386: 0, the ID flag not asked", Level(0) == 0 && Asked == std::vector<unsigned>{0x40000});
	Check("486 without CPUID: 1", Level(0x40000) == 1 && Asked == (std::vector<unsigned>{0x40000, 0x200000}));
	Check("with CPUID: 2", Level(0x240000) == 2 && Asked == (std::vector<unsigned>{0x40000, 0x200000}));
	Check("the ID flag alone: 0", Level(0x200000) == 0);
	Platform::Processor = kept;
	if (failures == 0) {
		std::printf("w25w_cpulevel: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
