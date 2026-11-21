// Wave 21b (middle range): the table of primes and its count
// (runtime/primes). Expected values by hand from the executable's data at
// 0x82E174 (read with a small Python script: the first 3,511 primes, 2 to
// 32,719).
// VERIFIES 0x5C61D0
// VERIFIES 0x5C61E0
#include "runtime/primes.h"

#include <cstdio>

int main()
{
	int failures = 0;
	unsigned short const * const table = Primes::Table();
	if (Primes::Count() != 3511 || table[0] != 2 || table[1] != 3 || table[4] != 11 || table[3508] != 32713
		|| table[3510] != 32719 || Primes::Table() != table) {
		std::printf("FAIL the table\n");
		++failures;
	}
	// Every entry is prime and they increase.
	for (int i = 1; i < Primes::Count(); ++i) {
		bool prime = table[i] > table[i - 1];
		for (int d = 2; d * d <= table[i] && prime; ++d) {
			prime = table[i] % d != 0;
		}
		if (!prime) {
			std::printf("FAIL entry %d\n", i);
			++failures;
			break;
		}
	}
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
