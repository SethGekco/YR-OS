#pragma once

// Not a test: what the wave 28d tests share. Check, the failure count,
// and Mutate: 1 when W28D_MUTATE is set in the environment, which each
// test adds to one expected value to show the test catches a mistake.

#include <cstdio>
#include <cstdlib>

namespace W28d {

inline int Failures = 0;
inline int const Mutate = std::getenv("W28D_MUTATE") != nullptr ? 1 : 0;

inline void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++Failures;
	}
}

inline int Result(char const * name)
{
	if (Failures == 0) {
		std::printf("%s: all passed\n", name);
		return 0;
	}
	std::printf("%s: %d failed\n", name, Failures);
	return 1;
}

} // namespace W28d
