#include "runtime/primes.h"

#include "runtime/bignumber.h"
#include "runtime/xmp.h"

#include <array>

namespace {

constexpr int PrimeCount = 0xDB7;

// The executable's table is data; here it is computed once by a sieve
// (the same 3,511 numbers: every prime below 32,720).
constexpr std::array<unsigned short, PrimeCount> Build()
{
	std::array<unsigned short, PrimeCount> table{};
	int found = 0;
	for (int n = 2; found < PrimeCount; ++n) {
		bool prime = true;
		for (int i = 0; i < found && static_cast<int>(table[i]) * table[i] <= n; ++i) {
			if (n % table[i] == 0) {
				prime = false;
				break;
			}
		}
		if (prime) {
			table[found++] = static_cast<unsigned short>(n);
		}
	}
	return table;
}

constexpr std::array<unsigned short, PrimeCount> PrimeTable = Build(); // 0x82E174

} // namespace

// gamemd 0x5C61D0 Primes::Table() (?)
unsigned short const * Primes::Table()
{
	return PrimeTable.data();
}

// gamemd 0x5C61E0 Primes::Count() (?)
int Primes::Count()
{
	return PrimeCount;
}

// gamemd 0x632C40 PrimeSieve::Advance(unsigned short) (?)
void PrimeSieve::Advance(unsigned short step)
{
	int left = Primes::Count();                    // 0x5C61E0
	unsigned short const * const primes = Primes::Table(); // 0x5C61D0
	Divisible = false;
	for (int i = 0; left > 0; ++i, --left) {
		unsigned short & residue = Residues[i];
		residue = static_cast<unsigned short>(residue + step);
		while (primes[i] <= residue) {
			residue = static_cast<unsigned short>(residue - primes[i]);
		}
		Divisible = Divisible || residue == 0;
	}
}

// gamemd 0x632BE0 PrimeSieve::PrimeSieve(BigNumber const &) (?)
PrimeSieve::PrimeSieve(BigNumber const & candidate)
{
	Divisible = false;
	int left = Primes::Count();                    // 0x5C61E0
	unsigned short const * prime = Primes::Table(); // 0x5C61D0
	for (unsigned short * residue = Residues; left > 0; ++residue, ++prime, --left) {
		*residue = XMP::DivideDigit(XMP::Unused_A8F7F8, candidate.Words, *prime, 0x40); // 0x5C71E0
	}
}
