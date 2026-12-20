// Library Delta 6 (Phobos 0.5): the small fixes' questions in
// delta6fixes.cpp that need no world (No_Threat is checked in
// technothreat_test).
#include "library/delta6.h"
#include "library/library.h"
#include "runtime/fpu.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// gamemd's share: the health's share of the old Strength (the x87's
// chopped divide, GetHealthPercentage) times the new, chopped, truncated.
int Gamemd(int health, int from, int to)
{
	double const ratio = FPU::Chop_Divide(static_cast<double>(health), static_cast<double>(from));
	return FPU::Ftol(FPU::Chop_Multiply(ratio, static_cast<double>(to)));
}

void TestShareHealth()
{
	// 333 of 1,000 is 0.333 chopped down, times 1,000 is 332.99...,
	// truncated 332.
	int const lost = Gamemd(333, 1000, 1000);
	Check("share: gamemd loses a point (the double sum)", lost == 332);
	Check("share, delta5: gamemd's", Library::Delta6::Share_Health(333, 1000, 1000, lost) == 332);
	Library::Select(Library::Id::Delta6);
	Check("share, delta6: the same Strength keeps the health", Library::Delta6::Share_Health(333, 1000, 1000, lost) == 333);
	Check("share, delta6: a bigger Strength", Library::Delta6::Share_Health(333, 1000, 3000, 0) == 999);
	Check("share, delta6: a smaller Strength, truncated", Library::Delta6::Share_Health(333, 1000, 500, 0) == 166);
	Check("share, delta6: at least 1", Library::Delta6::Share_Health(1, 1000, 10, 0) == 1);
	Check("share, delta6: full health", Library::Delta6::Share_Health(1000, 1000, 2500, 0) == 2500);
	Check("share, delta6: no Strength, gamemd's", Library::Delta6::Share_Health(5, 0, 100, 77) == 77);
	Check("share, delta6: big numbers do not overflow",
		Library::Delta6::Share_Health(2000000, 2000000, 2000000, 0) == 2000000);
	Library::Clear();
}

} // namespace

int main()
{
	TestShareHealth();
	return failures == 0 ? 0 : 1;
}
