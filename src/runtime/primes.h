#pragma once

// (?) The table of primes at 0x82E174 (wave 21b, middle range): the first
// 3,511 primes, 2 to 32,719, as 16-bit numbers in increasing order, and
// the two functions that hand it out (their callers are at 0x632BEC and
// 0x632C44, sizing hash tables). Named by behavior.
namespace Primes {

// The table (0x82E174).
unsigned short const * Table();

// The number of entries in the table: 3,511 (0xDB7).
int Count();

} // namespace Primes

// (?) The residues of a prime candidate by every prime of the table
// (wave 24d): a flag, then a 16-bit residue for each of the 3,511 primes
// (0x1B70 bytes, on the stack of the key generation code around 0x632250,
// not converted, which fills it). Named by behavior.
struct PrimeSieve
{
	// (?) The candidate moved on by `step` (0x632C40, a __thiscall with the
	// step on the stack): each residue has `step` added (16 bits, wrapping)
	// and the prime taken away while it is at least the prime, and Divisible
	// is set when any residue is then 0 (cleared first). Nothing for an
	// empty table. Named by behavior.
	void Advance(unsigned short step);

	bool Divisible;                   // +0x00
	unsigned short Residues[0xDB7];   // +0x02
};
