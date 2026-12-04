#include "runtime/randomclass.h"

namespace {

// One step: seed * 0x41C64E6D + 0x3039 (wrapping), bits 10 to 24.
int Step(unsigned & seed)
{
	seed = seed * 0x41C64E6Du + 0x3039u;
	return static_cast<int>((seed >> 10) & 0x7FFFu);
}

} // namespace

// gamemd 0x65C630 RandomClass::RandomClass(unsigned) (?)
RandomClass::RandomClass(unsigned seed)
{
	Seed = seed; // +0x00
}

// gamemd 0x65C640 RandomClass::operator()() (?)
int RandomClass::operator()()
{
	return Step(Seed);
}

// gamemd 0x65C660 RandomClass::operator()(int, int) (?)
int RandomClass::operator()(int minval, int maxval)
{
	if (minval == maxval) {
		return minval;
	}
	if (minval > maxval) {
		int const swap = minval;
		minval = maxval;
		maxval = swap;
	}
	// The magnitude wraps (sub); compared as a signed int below.
	int const magnitude = static_cast<int>(static_cast<unsigned>(maxval) - static_cast<unsigned>(minval));
	int highbit = 14;
	while ((magnitude & (1 << highbit)) == 0 && highbit > 0) {
		--highbit;
	}
	int const mask = static_cast<int>(~(~0u << (highbit + 1)));
	int pick = static_cast<int>(static_cast<unsigned>(magnitude) + 1u);
	while (pick > magnitude) {
		pick = Step(Seed) & mask;
	}
	return static_cast<int>(static_cast<unsigned>(pick) + static_cast<unsigned>(minval));
}
