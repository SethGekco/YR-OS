#include "runtime/randomizer.h"

#include "library/delta3.h"
#include "library/library.h"

namespace {

// Two four-word tables from the executable's data (0x839644 and 0x839694),
// one word per mixing round.
unsigned const RoundXor[4] = {0xBAA96887u, 0x1E17D32Cu, 0x03BCDC3Cu, 0x0F33D1B2u};
unsigned const RoundAdd[4] = {0x4B0F3B58u, 0xE874F0C3u, 0x6955C5A6u, 0x55A7CA46u};

} // namespace

// gamemd 0x65C6D0 Randomizer::Randomizer(unsigned seed)
Randomizer::Randomizer(unsigned seed)
{
	Next1 = 0;
	Next2 = 0x67;
	for (int i = 0; i < 250; ++i) {
		// Four rounds of a Feistel-like mix over (previous, current) where the
		// pair starts as (seed, i).
		unsigned previous = seed;
		unsigned current = static_cast<unsigned>(i);
		for (int round = 0; round < 4; ++round) {
			unsigned x = RoundXor[round] ^ current;
			int high = static_cast<int>(x) >> 16;  // arithmetic shift: sign-extended
			unsigned low = x & 0xFFFFu;
			int square = static_cast<int>(~(static_cast<unsigned>(high * high)) + low * low);
			// Not a true rotate: the right shift is arithmetic, so a negative
			// `square` also fills the upper half with ones.
			unsigned swapped = static_cast<unsigned>(square >> 16) | (static_cast<unsigned>(square) << 16);
			unsigned next = ((swapped ^ RoundAdd[round]) + static_cast<unsigned>(high) * low) ^ previous;
			previous = current;
			current = next;
		}
		Table[i] = current;
	}
	Disabled = false;
}

// gamemd 0x65C780 Randomizer::Random()
int Randomizer::Random()
{
	if (Disabled) {
		return 0;
	}
	Table[Next1] ^= Table[Next2];
	int second = Next2;
	unsigned result = Table[Next1];
	Next1 += 1;
	Next2 = second + 1;
	if (Next1 > 0xF9) {
		Next1 = 0;
	}
	if (Next2 > 0xF9) {
		Next2 = 0;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta3 (Phobos 0.3.0.1): the sync log's notes.
		if (Library::Delta3::Sync_Notes) {
			Library::Delta3::Note_Random(this, __builtin_return_address(0), 0, 0, static_cast<int>(result), false);
		}
	}
	return static_cast<int>(result);
}

// gamemd 0x65C7E0 Randomizer::RandomRanged(int min, int max)
int Randomizer::RandomRanged(int min, int max)
{
	if (min == max) {
		return min;
	}
	if (max < min) {
		int t = min;
		min = max;
		max = t;
	}
	unsigned range = static_cast<unsigned>(max) - static_cast<unsigned>(min);

	// Highest set bit of the range.
	unsigned probe = range & 0x80000000u;
	int bit = 31;
	while (probe == 0 && bit > 0) {
		--bit;
		probe = range & (1u << bit);
	}

	// Draw (bit + 1)-bit values until one fits. The compare is signed and the
	// mask shift is taken modulo 32, so for a range with bit 31 set the mask is
	// zero, the value is always 0 and the signed compare `range < 0` stays
	// true: the original never returns for ranges of 2^31 or more. Kept.
	unsigned mask = ~(0xFFFFFFFFu << ((bit + 1) & 0x1F));
	unsigned value = range + 1;
	if constexpr (Library::Points) {
		// LIBRARY Delta3 (Phobos 0.3.0.1): the draws are the call's own.
		if (Library::Delta3::Sync_Notes) {
			Library::Delta3::Hush_Randoms(true);
		}
	}
	while (static_cast<int>(range) < static_cast<int>(value)) {
		// Random() inlined in the original, including the Disabled short cut.
		value = Disabled ? 0u : static_cast<unsigned>(Random());
		value &= mask;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta3 (Phobos 0.3.0.1): the sync log's notes.
		if (Library::Delta3::Sync_Notes) {
			Library::Delta3::Hush_Randoms(false);
			Library::Delta3::Note_Random(this, __builtin_return_address(0), min, max,
				static_cast<int>(value + static_cast<unsigned>(min)), true);
		}
	}
	return static_cast<int>(value + static_cast<unsigned>(min));
}

// gamemd 0x40D9F0 Randomizer::Global initializer (?)
Randomizer Randomizer::Global{0u};
