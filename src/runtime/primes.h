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
