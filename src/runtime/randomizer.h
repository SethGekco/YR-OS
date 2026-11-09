#pragma once

// The game's general-purpose random number generator: a 250-word additive
// (xor) lagged generator seeded by a four-round mixing function. Converted
// from gamemd 0x65C6D0 / 0x65C780 / 0x65C7E0. Class and member names from
// YRpp's Randomizer.h; the global instance lives at 0x886B88 in the original.
class Randomizer
{
public:
	// Fills the table from `seed`.
	explicit Randomizer(unsigned seed);

	// Next raw 32-bit value; 0 while Disabled is set.
	int Random();

	// A value in [min, max] (either order). Ranges of 2^31 or more never
	// terminate in the original; see the definition.
	int RandomRanged(int min, int max);

	// The game-wide generator at 0x886B88 (YRpp Randomizer::Global).
	static Randomizer Global;

	// When set, Random() yields 0 and RandomRanged() yields its minimum.
	// Named by behavior; YRpp calls it unknown_00. Cleared by the
	// constructor.
	bool Disabled;        // +0x00
	int Next1;            // +0x04 index of the word being updated
	int Next2;            // +0x08 index of the word xor-ed into it
	unsigned Table[250];  // +0x0C
};
