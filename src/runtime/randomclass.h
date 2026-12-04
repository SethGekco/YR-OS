#pragma once

// (?) The small linear congruential generator of Westwood's older engines
// (the original source's RandomClass): one 32-bit seed, stepped as
// seed * 0x41C64E6D + 0x3039, of which bits 10 to 24 are the 15-bit
// result. The executable keeps its three functions at 0x65C630 to
// 0x65C6CF, between FileClass and Randomizer; nothing calls them (wave
// 25b found no reference). Names after the original source. 4 bytes, no
// vtable.
class RandomClass
{
public:
	// The seed set to `seed`.
	explicit RandomClass(unsigned seed = 0);

	// The next 15-bit value (0..0x7FFF); the seed stepped.
	int operator()();

	// A value from `minval` to `maxval` (either order; equal answers it
	// without a step): the bits up to the highest set one of the range's
	// magnitude (bit 14 at most, bit 0 at least) taken from fresh values
	// until one is not past the magnitude, plus the smaller end. Quirks
	// kept: a magnitude past 0x7FFF picks from its low bits only; a
	// magnitude of 0x7FFFFFFF answers the smaller end plus 0x80000000
	// without a step (the wrapping magnitude + 1 is not above it); a
	// range of 2^31 or more (a negative magnitude) never ends.
	int operator()(int minval, int maxval);

	unsigned Seed; // +0x00
};
